/* Rules are read once; only the native bot loadout builder uses them. */
static unsigned banned_classes, loadout_mask, weapon_count;
static char banned_weapons[16][64];
typedef struct { Addr player; unsigned team,generation,failed; uint64_t retry; } KitRetry;
static KitRetry kit_retries[256];

static bool parse_weapon_ids(const WCHAR *text) {
  weapon_count=0;
  while (*text==' ' || *text=='\t') ++text;
  if (!*text) return true;
  for (;;) {
    unsigned len=0;
    if (weapon_count==16) break;
    while ((*text>='A' && *text<='Z') || (*text>='a' && *text<='z') ||
           (*text>='0' && *text<='9') || *text=='_' || *text=='-') {
      if (len==63) goto invalid;
      banned_weapons[weapon_count][len++]=(char)*text++;
    }
    if (!len) break;
    banned_weapons[weapon_count++][len]=0;
    while (*text==' ' || *text=='\t') ++text;
    if (!*text) return true;
    if (*text++!=',') break;
    while (*text==' ' || *text=='\t') ++text;
  }
invalid:
  weapon_count=0;
  return false;
}

static unsigned loadout_rules_config(void) {
  static const WCHAR *const keys[]={L"ban_assault",L"ban_medic",L"ban_support",L"ban_scout"};
  banned_classes=0;
  for (unsigned i=0;i<4;i++)
    if (GetPrivateProfileIntW(L"rules",keys[i],0,g_tweakpath)==1) banned_classes|=1u<<i;
  if (banned_classes==15) {
    plog("bot_loadout: all four infantry classes banned; using native classes");
    banned_classes=0;
  }
  WCHAR ids[1025];
  DWORD n=GetPrivateProfileStringW(L"rules",L"banned_weapons",L"",ids,1025,g_tweakpath);
  weapon_count=0;
  if (n>=1024 || !parse_weapon_ids(ids)) plog("bot_loadout: invalid banned_weapons list; ignoring weapon rule");
  return (banned_classes?1u:0u) | (weapon_count?2u:0u);
}

static bool weapon_is_banned(const char *path) {
  const char *leaf=strrchr(path,'/');
  if (!leaf || leaf==path || !leaf[1]) return false;
  const char *model=leaf;
  while (model>path && model[-1]!='/') --model;
  size_t n=(size_t)(leaf-model);
  for (unsigned i=0;i<weapon_count;i++) {
    const char *id=banned_weapons[i];
    if (!_stricmp(leaf+1,id) || (strlen(id)==n && !_strnicmp(model,id,n))) return true;
  }
  return false;
}

static unsigned bot_infantry_class(Addr player,unsigned bot,Addr kits,unsigned preferred) {
  typedef unsigned (*PlanClass)(Addr,unsigned,Addr,unsigned);
  unsigned planned=((PlanClass)(repair_mod+0x7c710))(player,bot,kits,preferred);
  if (planned>=4 || bot>=256) {
    if (elite_attempt && elite_attempt->fallback) elite_attempt->passthrough=true;
    return planned;
  }
  unsigned skip=banned_classes;
  if (weapon_count) {
    KitRetry *s=kit_retries+bot;
    unsigned team=spot_int(player+0x1c34),generation=spot_int(repair_mod+MOD_GENERATION);
    uint64_t now=*(const uint64_t *)(repair_mod+MOD_TICK);
    if (s->player!=player || s->team!=team || s->generation!=generation || (s->retry && now>=s->retry))
      *s=(KitRetry){.player=player,.team=team,.generation=generation};
    if (s->retry) return UINT32_MAX;
    skip|=s->failed;
  }
  if (!(skip & (1u<<planned))) return elite_choose(player,bot,kits,planned,skip);
  Addr rows=spot_ptr(kits+0x28);
  unsigned count=rows ? spot_int(rows-4) : 0;
  /* Use only classes present for this faction. The native builder treats an
     out-of-range class as an unavailable loadout before indexing its table. */
  for (unsigned i=0;i<4 && count<=32;i++) {
    unsigned cls=((bot>>1)+i)&3;
    if (!(skip & (1u<<cls)) && cls<count && spot_ptr(rows+8*cls)) return elite_choose(player,bot,kits,cls,skip);
  }
  if (weapon_count) kit_retries[bot].retry=*(const uint64_t *)(repair_mod+MOD_TICK)+150;
  return UINT32_MAX;
}

/* A stock "slot unavailable" leaves the previous/default weapon on the server.
   Read back the committed weapons before allowing the native spawn to proceed. */
static bool allowed_equipped_weapon(Addr row, unsigned slot) {
  Addr asset;
  if (!spot_read(row+8,&asset,sizeof(asset))) return false;
  if (!asset) return slot==1;
  Addr name=spot_ptr(asset+0x10);
  char path[192];
  for (size_t pos=0;pos<sizeof(path);) {
    size_t block=4096-((name+pos)&4095);
    if (block>sizeof(path)-pos) block=sizeof(path)-pos;
    if (!spot_read(name+pos,path+pos,block)) return false;
    if (memchr(path+pos,0,block)) return !weapon_is_banned(path);
    pos+=block;
  }
  return false;
}

static BYTE verify_infantry_weapons(Addr rows,Addr end,unsigned bot,unsigned cls) {
  if (cls>=4 || bot>=256) return 1;
  bool valid=rows && end>=rows && end-rows>=0x60 && allowed_equipped_weapon(rows,0);
  if (valid && end-rows>=2*0x60) valid=allowed_equipped_weapon(rows+0x60,1);
  if (valid) kit_retries[bot].failed=0;
  else kit_retries[bot].failed|=1u<<cls;
  return valid;
}
