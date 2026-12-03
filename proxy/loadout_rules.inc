/* Rules are read once; only the native bot loadout builder uses them. */
#define LOADOUT_MAX_WEAPONS 256
#define LOADOUT_MAX_GADGETS 128
static unsigned banned_classes, loadout_mask, weapon_count, gadget_count;
static bool plan_is_bot;
static char banned_weapons[LOADOUT_MAX_WEAPONS][64];
static char banned_gadgets[LOADOUT_MAX_GADGETS][64];
static WCHAR banned_text[LOADOUT_MAX_WEAPONS * 64];
static WCHAR gadget_text[LOADOUT_MAX_GADGETS * 64];
typedef struct { Addr player; unsigned team,generation,failed; uint64_t retry; } KitRetry;
static KitRetry kit_retries[256];

static bool parse_id_list(const WCHAR *text, char (*list)[64], unsigned max, unsigned *count) {
  *count=0;
  while (*text==' ' || *text=='\t') ++text;
  if (!*text) return true;
  for (;;) {
    unsigned len=0;
    if (*count==max) break;
    while ((*text>='A' && *text<='Z') || (*text>='a' && *text<='z') ||
           (*text>='0' && *text<='9') || *text=='_' || *text=='-') {
      if (len==63) goto invalid;
      list[*count][len++]=(char)*text++;
    }
    if (!len) break;
    list[(*count)++][len]=0;
    while (*text==' ' || *text=='\t') ++text;
    if (!*text) return true;
    if (*text++!=',') break;
    while (*text==' ' || *text=='\t') ++text;
  }
invalid:
  *count=0;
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
  DWORD n=GetPrivateProfileStringW(L"rules",L"banned_weapons",L"",banned_text,
                                  LOADOUT_MAX_WEAPONS*64,g_tweakpath);
  weapon_count=0;
  if (n>=LOADOUT_MAX_WEAPONS*64-1 ||
      !parse_id_list(banned_text,banned_weapons,LOADOUT_MAX_WEAPONS,&weapon_count))
    plog("bot_loadout: invalid banned_weapons list; ignoring weapon rule");
  n=GetPrivateProfileStringW(L"rules",L"banned_gadgets",L"",gadget_text,
                             LOADOUT_MAX_GADGETS*64,g_tweakpath);
  gadget_count=0;
  if (n>=LOADOUT_MAX_GADGETS*64-1 ||
      !parse_id_list(gadget_text,banned_gadgets,LOADOUT_MAX_GADGETS,&gadget_count))
    plog("bot_loadout: invalid banned_gadgets list; ignoring gadget rule");
  if (weapon_count || gadget_count || banned_classes)
    plog("bot_loadout: classes=%u banned_weapons=%u banned_gadgets=%u",
         banned_classes,weapon_count,gadget_count);
  return (banned_classes?1u:0u) | (weapon_count?2u:0u) | (gadget_count?8u:0u);
}

/* The loadout builder only ever equips AI soldiers, but a human identity must
   never be rewritten. This runs once per loadout build inside the spawn burst,
   so it uses guarded memory reads only (ReadProcessMemory): local_identity()
   reaches into a native predicate, which is far too heavy for this path. */
static Addr loadout_person_seen;
static bool loadout_person_is_bot;
static bool loadout_person_bot(Addr person) {
  if (person!=loadout_person_seen) {
    loadout_person_seen=person;
    Addr id=person?spot_ptr(person+0x38):0;
    loadout_person_is_bot=id && (id>>8)==(UINT64_C(0x4246314400000000)>>8);
  }
  return loadout_person_is_bot;
}

/* Match either the variant asset name (U_Mortar_HE) or its model folder (Mortar). */
static bool path_in_list(const char *path, const char (*list)[64], unsigned count) {
  const char *leaf=strrchr(path,'/');
  if (!leaf || leaf==path || !leaf[1]) return false;
  const char *model=leaf;
  while (model>path && model[-1]!='/') --model;
  size_t n=(size_t)(leaf-model);
  for (unsigned i=0;i<count;i++) {
    const char *id=list[i];
    if (!_stricmp(leaf+1,id) || (strlen(id)==n && !_strnicmp(model,id,n))) return true;
  }
  return false;
}

static bool weapon_is_banned(const char *path) {
  return path_in_list(path,banned_weapons,weapon_count);
}

static bool gadget_is_banned(const char *path) {
  return path_in_list(path,banned_gadgets,gadget_count);
}

/* Native candidate veto: TRUE rejects the candidate and the builder tries the
   next one. Slots 0/1 use the primary/sidearm list; every later slot carries
   grenades, gadgets, bandages or melee and uses the per-item gadget list. */
static bool bot_weapon_blocked(const char *path, unsigned slot, unsigned cls) {
  if (slot<2) return cls<4 && weapon_is_banned(path);
  return plan_is_bot && gadget_is_banned(path);
}

static unsigned bot_infantry_class(Addr player,unsigned bot,Addr kits,unsigned preferred) {
  typedef unsigned (*PlanClass)(Addr,unsigned,Addr,unsigned);
  /* The class hook always runs once per loadout build, before the weapon slots,
     so this is the safe place to decide whether the soldier is an AI one. */
  plan_is_bot=loadout_person_bot(player);
  unsigned planned=((PlanClass)(repair_mod+0x7c710))(player,bot,kits,preferred);
  if (planned>=4 || bot>=256) return planned;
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
