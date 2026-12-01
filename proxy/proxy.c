// dinput8.dll proxy loader + byte patcher for BF1BOT mod
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <errno.h>

typedef HRESULT (WINAPI *PFN_DirectInput8Create)(HINSTANCE, DWORD, const IID *, LPVOID *, LPUNKNOWN);
typedef void *(*PFN_GetdfDIJoystick)(void);

static HMODULE g_real = NULL;
static INIT_ONCE g_real_once = INIT_ONCE_STATIC_INIT;
static char g_dir[MAX_PATH];
static char g_logpath[MAX_PATH + sizeof("\\bf1bot_patch.log")];
static char g_patchpath[MAX_PATH + sizeof("\\bf1bot_patches.txt")];

#define MAXPATCH 512
#define MAXLEN 96

typedef struct {
  unsigned int rva;
  unsigned char expect[MAXLEN];
  unsigned char mask[MAXLEN];   /* 1 = must match, 0 = wildcard */
  unsigned char repl[MAXLEN];   /* 0xFF in have-repl? use mask2 */
  unsigned char hasrepl[MAXLEN];/* 1 = replace with repl, 0 = keep */
  int len;
  char why[160];
  int applied;
} PATCH;

static PATCH g_patches[MAXPATCH];
static int g_npatch = 0;
static CRITICAL_SECTION g_logcs;

static void plog(const char *fmt, ...) {
  char buf[1024];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf) - 2, fmt, ap);
  va_end(ap);
  strcat(buf, "\r\n");
  EnterCriticalSection(&g_logcs);
  HANDLE h = CreateFileA(g_logpath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                         OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if (h != INVALID_HANDLE_VALUE) {
    DWORD wr = 0;
    char head[128];
    SYSTEMTIME st; GetLocalTime(&st);
    int n = _snprintf(head, sizeof(head) - 1, "[%02d:%02d:%02d.%03d pid=%lu] ",
                      st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, GetCurrentProcessId());
    WriteFile(h, head, (DWORD)n, &wr, NULL);
    WriteFile(h, buf, (DWORD)strlen(buf), &wr, NULL);
    CloseHandle(h);
  }
  LeaveCriticalSection(&g_logcs);
}

static int hexval(int c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

/* parse hex byte list, "??" -> wildcard, returns count or -1 */
static int parse_bytes(const char *s, unsigned char *out, unsigned char *wild, int maxlen) {
  int n = 0;
  const char *p = s;
  while (*p && n < maxlen) {
    while (*p == ' ' || *p == '\t' || *p == ',') p++;
    if (!*p) break;
    if (p[0] == '?' && p[1] == '?') { out[n] = 0; wild[n] = 1; p += 2; n++; continue; }
    int hi = hexval(p[0]);
    int lo = hi >= 0 ? hexval(p[1]) : -1;
    if (hi < 0 || lo < 0) return -1;
    out[n] = (unsigned char)((hi << 4) | lo);
    wild[n] = 0;
    p += 2;
    n++;
  }
  while (*p == ' ' || *p == '\t' || *p == ',') p++;
  return *p ? -1 : n;
}

static void trim(char *s) {
  size_t n = strlen(s);
  while (n && (s[n-1] == '\r' || s[n-1] == '\n' || s[n-1] == ' ' || s[n-1] == '\t')) s[--n] = 0;
}

static int load_patches(void) {
  FILE *f = fopen(g_patchpath, "r");
  if (!f) { plog("patches: file not found: %s", g_patchpath); return 0; }
  char line[1024];
  while (fgets(line, sizeof(line), f)) {
    trim(line);
    if (!line[0] || line[0] == '#' || line[0] == ';') continue;
    char *bar1 = strchr(line, '|');
    if (!bar1) goto bad_table;
    *bar1 = 0;
    char *bar2 = strchr(bar1 + 1, '|');
    if (!bar2) goto bad_table;
    *bar2 = 0;
    char *bar3 = strchr(bar2 + 1, '|');
    char *why = "";
    if (bar3) { *bar3 = 0; why = bar3 + 1; }
    if (g_npatch >= MAXPATCH) goto bad_table;
    PATCH *p = &g_patches[g_npatch];
    memset(p, 0, sizeof(*p));
    p->rva = (unsigned int)strtoul(line, NULL, 16);
    unsigned char w1[MAXLEN], w2[MAXLEN];
    int ne = parse_bytes(bar1 + 1, p->expect, w1, MAXLEN);
    int nr = parse_bytes(bar2 + 1, p->repl, w2, MAXLEN);
    if (ne < 0 || nr < 0 || ne != nr || ne == 0) { plog("patches: bad line rva=0x%X ne=%d nr=%d", p->rva, ne, nr); goto bad_table; }
    for (int i = 0; i < ne; i++) { p->mask[i] = w1[i] ? 0 : 1; p->hasrepl[i] = w2[i] ? 0 : 1; }
    p->len = ne;
    snprintf(p->why, sizeof(p->why), "%.*s", (int)sizeof(p->why) - 1, why);
    g_npatch++;
  }
  fclose(f);
  plog("patches: loaded %d entries from %s", g_npatch, g_patchpath);
  return 1;
bad_table:
  fclose(f);
  plog("invalid patch table near entry %d; nothing applied", g_npatch + 1);
  return 0;
}

/* readiness probe: first 16 bytes of sub_18011CB90 in the unpacked image */
static const unsigned char g_probe[16] = {
  0x4C,0x89,0x44,0x24,0x18,0x89,0x54,0x24,0x10,0x48,0x89,0x4C,0x24,0x08,0x55,0x53
};

static int region_ok(const void *addr, SIZE_T len) {
  MEMORY_BASIC_INFORMATION mbi;
  unsigned char *p = (unsigned char *)addr;
  unsigned char *end = p + len;
  while (p < end) {
    if (!VirtualQuery(p, &mbi, sizeof(mbi))) return 0;
    if (mbi.State != MEM_COMMIT) return 0;
    if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return 0;
    p = (unsigned char *)mbi.BaseAddress + mbi.RegionSize;
  }
  return 1;
}

static int module_ready(HMODULE m) {
  unsigned char *p = (unsigned char *)m + 0x11CB90;
  if (!region_ok(p, sizeof(g_probe))) return 0;
  return memcmp(p, g_probe, sizeof(g_probe)) == 0;
}

static int apply_one(HMODULE m, PATCH *p, int write) {
  unsigned char *base = (unsigned char *)m;
  IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
  if ((SIZE_T)p->rva + p->len > nt->OptionalHeader.SizeOfImage) {
    plog("patch 0x%X: outside BF1BOT image", p->rva);
    return -2;
  }
  unsigned char *addr = base + p->rva;
  unsigned char cur[MAXLEN];
  DWORD old = 0;
  if (!region_ok(addr, p->len)) {
    plog("patch 0x%X: region not readable", p->rva);
    return -2;
  }
  memcpy(cur, addr, p->len);
  int match = 1, already = 1;
  for (int i = 0; i < p->len; i++) {
    if (p->mask[i] && cur[i] != p->expect[i]) match = 0;
    unsigned char want = p->hasrepl[i] ? p->repl[i] : cur[i];
    if (cur[i] != want || (!p->hasrepl[i] && p->mask[i] && cur[i] != p->expect[i])) already = 0;
  }
  if (already) { p->applied = 2; if (write) plog("patch 0x%X: already patched (%s)", p->rva, p->why); return 1; }
  if (!match) {
    char exp[256] = "", got[256] = "";
    for (int i = 0; i < p->len && i < 24; i++) {
      char t[8]; sprintf(t, "%02X ", p->expect[i]); strcat(exp, t);
      sprintf(t, "%02X ", cur[i]); strcat(got, t);
    }
    plog("patch 0x%X: MISMATCH expect=[%s] found=[%s] (%s)", p->rva, exp, got, p->why);
    return 0;
  }
  if (!write) return 1;
  if (!VirtualProtect(addr, p->len, PAGE_EXECUTE_READWRITE, &old)) {
    plog("patch 0x%X: VirtualProtect failed %lu", p->rva, GetLastError());
    return -1;
  }
  for (int i = 0; i < p->len; i++) if (p->hasrepl[i]) addr[i] = p->repl[i];
  FlushInstructionCache(GetCurrentProcess(), addr, p->len);
  if (!VirtualProtect(addr, p->len, old, &old)) {
    plog("patch 0x%X: restore protection failed %lu", p->rva, GetLastError());
    return -1;
  }
  p->applied = 1;
  {
    char got[256] = "";
    for (int i = 0; i < p->len && i < 32; i++) { char t[8]; sprintf(t, "%02X ", addr[i]); strcat(got, t); }
    plog("patch 0x%X: OK -> [%s] (%s)", p->rva, got, p->why);
  }
  return 1;
}

/* Native spotting is optional and runs only inside the mod's game-thread LOS calls. */
typedef uintptr_t Addr;
typedef struct { float x, y, z; } SpotVec;
typedef struct { float time; uint32_t type; Addr begin, end; } SpotNative;
typedef struct { Addr key; ULONGLONG until; } SpotRecent;
enum { SPOT_INF, SPOT_VEH, SPOT_AA, SPOT_TYPES };
enum {
  GAME_CONTEXT=0x39c92e0, SERVER_WORLD=0x39c92e8, PLAYER_VT=0x2b4c5c0, SOLDIER_VT=0x2c6f538,
  VEHICLE_VT=0x2b49d30, SOLDIER_HP_VT=0x2cc9230, VEHICLE_HP_VT=0x2cda528,
  VEHICLE_HP=0xd2f760, FIND_COMPONENT=0xd7fb90, SPOT_TYPEINFO=0x3ea5830,
  SPOT_TYPEDATA=0x3ea57c0, SPOT_COMPONENT_VT=0x2cbcae8, ACTIVE_SPOT=0x153dc00,
  MOD_COMBAT=0x629f50, MOD_TICK=0xcb08f8, MOD_GENERATION=0xcb0908,
  MOD_SOLDIER_COUNT=0xb7f8a8, MOD_SOLDIER_ROWS=0xb80ca0,
  MOD_LOCAL_ID=0xe7a308, MOD_SCAN=0x66e60, MOD_RAY=0x80780, MOD_CACHED_RAY=0xc7390,
  MOD_VEHICLE=0x104060, MOD_FIXED_KIND=0xaaf40, MOD_SIGHT_DEFERRED=0x7edfb6
};
static Addr spot_game, spot_mod;
static SRWLOCK spot_lock = SRWLOCK_INIT;
static LONG spot_hooks_on;
static int spot_engine;
static ULONG spot_generation;
static ULONGLONG spot_sample = ~(ULONGLONG)0, spot_summary_at;
static ULONGLONG spot_bot_until[256], spot_priority_until[SPOT_TYPES];
static unsigned spot_count[SPOT_TYPES];
static SpotRecent spot_recent[128];
static Addr spot_player[255], spot_context;
static unsigned spot_players, spot_local_team;
static int spot_enabled;
static float spot_ranges[SPOT_TYPES] = {175.0f,425.0f,500.0f};
static unsigned spot_bot_cooldown_ms = 6000, spot_target_cooldown_ms = 7500;

static unsigned spot_ini_uint(const char *ini, const char *key, unsigned fallback,
                              long minimum, long maximum) {
  char value[64], *end;
  DWORD n = GetPrivateProfileStringA("bf1bot",key,"",value,sizeof(value),ini);
  if (!n || n == sizeof(value)-1) return fallback;
  errno = 0;
  long number = strtol(value,&end,10);
  if (end == value) return fallback;
  while (*end == ' ' || *end == '\t') ++end;
  if (*end && *end != ';' && *end != '#') return fallback;
  if (errno == ERANGE) return number < 0 ? (unsigned)minimum : (unsigned)maximum;
  if (number < minimum) return (unsigned)minimum;
  if (number > maximum) return (unsigned)maximum;
  return (unsigned)number;
}

static void spot_load_config(const char *ini) {
  /* Preserve the Win32 profile lookup for the legacy enable switch. */
  spot_enabled = GetPrivateProfileIntA("bf1bot","enable_auto_spot",0,ini)==1;
  spot_ranges[SPOT_INF] = (float)spot_ini_uint(ini,"spot_infantry_range_m",175,30,350);
  spot_ranges[SPOT_VEH] = (float)spot_ini_uint(ini,"spot_vehicle_range_m",425,50,800);
  spot_ranges[SPOT_AA] = (float)spot_ini_uint(ini,"spot_aa_range_m",500,50,1000);
  spot_bot_cooldown_ms = spot_ini_uint(ini,"spot_bot_cooldown_ms",6000,1000,30000);
  spot_target_cooldown_ms = spot_ini_uint(ini,"spot_target_cooldown_ms",7500,1000,30000);
}

static bool spot_read(Addr a, void *out, SIZE_T length) {
  SIZE_T got;
  return a >= 0x10000 && ReadProcessMemory(GetCurrentProcess(), (const void *)a, out, length, &got)
         && got == length;
}
static Addr spot_ptr(Addr a) {
  Addr v = 0;
  return spot_read(a, &v, sizeof(v)) ? v : 0;
}
static uint32_t spot_int(Addr a) {
  uint32_t v;
  return spot_read(a, &v, sizeof(v)) ? v : UINT32_MAX;
}
static bool spot_bytes(Addr a, const void *expected, size_t n) {
  unsigned char b[32];
  return n <= sizeof(b) && spot_read(a, b, n) && !memcmp(b, expected, n);
}
static bool spot_executable(Addr address) {
  MEMORY_BASIC_INFORMATION b;
  return VirtualQuery((void *)address, &b, sizeof(b)) && b.State == MEM_COMMIT
    && (Addr)b.AllocationBase == spot_game && b.Type == MEM_IMAGE
    && !(b.Protect & PAGE_GUARD) && (b.Protect & (PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY));
}

static bool spot_check_engine(void) {
  static const unsigned char apply[] = {0xe9,0xdb,0x4c,0x4b,0x06};
  static const unsigned char find[] = {0xe9,0x3b,0x6c,0x63,0x05};
  if (!spot_engine && spot_ptr(spot_mod+0xeca360) == spot_game) {
    spot_engine = spot_bytes(spot_game+ACTIVE_SPOT, apply, sizeof(apply))
      && spot_bytes(spot_game+FIND_COMPONENT, find, sizeof(find))
      && spot_bytes(spot_game+0x79f28e0, "\x48\x89\x5c\x24\x18\x57\x48\x83\xec\x20", 10)
      && spot_executable(spot_game+ACTIVE_SPOT) && spot_executable(spot_game+FIND_COMPONENT)
      && spot_executable(spot_game+VEHICLE_HP)
      && spot_ptr(spot_game+SPOT_TYPEINFO) == spot_game+SPOT_TYPEDATA ? 1 : -1;
    plog("spot_engine %s", spot_engine == 1 ? "ready native_active=0x153DC00" : "disabled: unsupported native signature");
  }
  return spot_engine == 1;
}

static void spot_frame(ULONGLONG now) {
  ULONGLONG tick;
  ULONG generation = spot_int(spot_mod+MOD_GENERATION);
  Addr context = spot_ptr(spot_game+GAME_CONTEXT);
  if (generation != spot_generation || context != spot_context) {
    memset(spot_recent, 0, sizeof(spot_recent));
    memset(spot_bot_until, 0, sizeof(spot_bot_until));
    memset(spot_priority_until, 0, sizeof(spot_priority_until));
    spot_generation = generation;
    spot_context = context;
    spot_sample = ~(ULONGLONG)0;
  }
  if (!spot_summary_at) spot_summary_at = now+30000;
  if (now >= spot_summary_at) {
    plog("spot_stats total=%u infantry=%u vehicle=%u aa=%u",
         spot_count[0]+spot_count[1]+spot_count[2], spot_count[0], spot_count[1], spot_count[2]);
    memset(spot_count, 0, sizeof(spot_count));
    spot_summary_at = now+30000;
  }
  if (!spot_read(spot_mod+MOD_TICK, &tick, sizeof(tick)) || tick == spot_sample) return;
  spot_sample = tick;
  spot_players = spot_local_team = 0;
  Addr manager = spot_ptr(context+104), roster = spot_ptr(manager+0x2c0);
  unsigned n = spot_int(manager+16);
  Addr local = spot_ptr(spot_mod+MOD_LOCAL_ID);
  if (!spot_ptr(spot_game+SERVER_WORLD) || !local || n > 255 || !n || !spot_read(roster,spot_player,n*sizeof(*spot_player))) return;
  spot_players = n;
  for (unsigned i=0; i<n; ++i) {
    Addr p = spot_player[i];
    if (p && spot_ptr(p+0x38) == local && spot_ptr(p) == spot_game+PLAYER_VT
          && spot_int(p+0x1d08) == i) {
      unsigned team = spot_int(p+0x1c34);
      if (team == 1 || team == 2) spot_local_team = team;
      break;
    }
  }
}

static bool spot_player_valid(Addr player, unsigned team, unsigned *slot) {
  unsigned id = spot_int(player+0x1d08);
  if (id >= spot_players || spot_player[id] != player || spot_ptr(player) != spot_game+PLAYER_VT
      || spot_int(player+0x1c34) != team) return false;
  *slot = id;
  return true;
}
static bool spot_soldier_alive(Addr soldier) {
  if (spot_ptr(soldier) != spot_game+SOLDIER_VT) return false;
  Addr health = spot_ptr(soldier+0x210);
  float hp;
  return spot_ptr(health) == spot_game+SOLDIER_HP_VT && spot_read(health+0x20,&hp,sizeof(hp))
      && isfinite(hp) && hp > 0;
}
static bool spot_bot_valid(Addr player, Addr mount, unsigned *slot) {
  if (!spot_local_team || !spot_player_valid(player,spot_local_team,slot)) return false;
  uint64_t id = spot_ptr(player+0x38);
  if ((id & UINT64_C(0xffffffffffffff00)) != UINT64_C(0x4246314400000000)) return false;
  return (!mount || spot_ptr(player+0x1d58)==mount) && spot_soldier_alive(spot_ptr(player+0x1d18));
}
static int spot_vehicle_kind(Addr target, unsigned team) {
  if (spot_ptr(target) != spot_game+VEHICLE_VT) return -1;
  Addr health = spot_ptr(target+0x210);
  Addr vt = spot_ptr(health);
  if (vt != spot_game+VEHICLE_HP_VT || spot_ptr(vt+0xf0) != spot_game+VEHICLE_HP) return -1;
  float hp = ((float (*)(Addr))(spot_game+VEHICLE_HP))(health);
  if (!(isfinite(hp) && hp > 0)) return -1;
  _Alignas(16) unsigned char info[352] = {0};
  if (!((unsigned char (*)(Addr,void *))(spot_mod+MOD_VEHICLE))(target,info)) return -1;
  unsigned owner;
  memcpy(&owner,info+20,sizeof(owner));
  if (owner != 3-team) return -1;
  info[sizeof(info)-1] = 0;
  return ((unsigned (*)(const char *))(spot_mod+MOD_FIXED_KIND))((const char *)info+0x80)==1 ? SPOT_AA : SPOT_VEH;
}

static SpotRecent *spot_cooldown(Addr target, unsigned slot, unsigned kind, ULONGLONG now) {
  if (now < spot_bot_until[slot] || now < spot_priority_until[kind]) return NULL;
  SpotRecent *free_slot = NULL;
  for (unsigned i=0; i<sizeof(spot_recent)/sizeof(*spot_recent); ++i) {
    SpotRecent *p = spot_recent+i;
    if (p->key==target && p->until>now) return NULL;
    if (!free_slot && p->until<=now) free_slot=p;
  }
  return free_slot;
}
static bool spot_within(SpotVec a, SpotVec b, float range) {
  float x=a.x-b.x, y=a.y-b.y, z=a.z-b.z;
  return x*x+y*y+z*z <= range*range;
}

static bool spot_near(SpotVec a, SpotVec b, unsigned kind) {
  return spot_within(a,b,spot_ranges[kind]);
}

static void spot_apply(Addr player, unsigned slot, Addr target, unsigned kind,
                       SpotVec src, SpotVec dst, ULONGLONG now) {
  if (!spot_near(src,dst,kind)) return;
  SpotRecent *recent = spot_cooldown(target,slot,kind,now);
  if (!recent) return;
  Addr list = spot_ptr(target+0x38), vt = spot_ptr(target);
  if (!list || spot_ptr(vt+0x118) != spot_game+FIND_COMPONENT) return;
  Addr comp = ((Addr (*)(Addr,Addr))(spot_game+FIND_COMPONENT))(target,spot_game+SPOT_TYPEINFO);
  if (spot_ptr(comp)!=spot_game+SPOT_COMPONENT_VT || spot_ptr(comp+8)!=list) return;
  SpotNative before,after;
  float duration;
  Addr data=spot_ptr(comp+0x10);
  if (!spot_read(data+0x84,&duration,sizeof(duration)) || !isfinite(duration) || duration<=0
      || !spot_read(comp+0x70,&before,sizeof(before)) || !isfinite(before.time)
      || before.type>=5 || before.type==2 || before.begin!=comp+0x98
      || before.end<before.begin || before.end>before.begin+64 || ((before.end-before.begin)&7)) return;
  /* The native setter owns weak references, the Active timer and the replicated dirty state. */
  ((void (*)(Addr,Addr))(spot_game+ACTIVE_SPOT))(comp,player);
  if (!spot_read(comp+0x70,&after,sizeof(after)) || after.type!=1 || !(after.time>before.time)) return;
  *recent = (SpotRecent){target,now+spot_target_cooldown_ms};
  spot_bot_until[slot]=now+spot_bot_cooldown_ms;
  spot_priority_until[kind]=now+(kind==SPOT_INF ? 500 : 250);
  if (kind==SPOT_AA) {
    spot_priority_until[SPOT_INF]=now+1000;
    spot_priority_until[SPOT_VEH]=now+500;
  }
  ++spot_count[kind];
}

static Addr spot_mounted_bot(Addr mount, unsigned *slot, ULONGLONG now) {
  if (spot_ptr(mount)!=spot_game+VEHICLE_VT || !spot_local_team) return 0;
  Addr begin=spot_ptr(mount+0x1c0), end=spot_ptr(mount+0x1c8);
  if (!begin || end<=begin || end-begin>0x200 || ((end-begin)&7)) return 0;
  for (Addr it=begin; it<end; it+=8) {
    Addr player=spot_ptr(spot_ptr(it)+0xa8);
    if (player && spot_bot_valid(player,mount,slot) && now>=spot_bot_until[*slot]) return player;
  }
  return 0;
}

static uintptr_t spot_after_scan(Addr player, unsigned idx, const SpotVec *origin, const SpotVec *eye, float heading) {
  typedef uintptr_t (*Scan)(Addr,unsigned,const SpotVec *,const SpotVec *,float);
  uintptr_t result=((Scan)(spot_mod+MOD_SCAN))(player,idx,origin,eye,heading);
  if (idx>=255 || !TryAcquireSRWLockExclusive(&spot_lock)) return result;
  if (spot_check_engine()) {
    ULONGLONG now=GetTickCount64();
    spot_frame(now);
    Addr r=spot_mod+MOD_COMBAT+504u*idx;
    unsigned gate=spot_int(r+0x5c), slot, enemy_slot;
    Addr enemy=spot_ptr(r), body=spot_ptr(r+8);
    SpotVec dst;
    if ((gate&0xffff)==1 && spot_ptr(r+0x50)==spot_sample &&
        spot_bot_valid(player,0,&slot) && now>=spot_bot_until[slot] &&
        spot_player_valid(enemy,3-spot_local_team,&enemy_slot) &&
        spot_ptr(enemy+0x1d18)==body && spot_soldier_alive(body) &&
        spot_read(r+384,&dst,sizeof(dst))) {
      Addr mount=spot_ptr(enemy+0x1d58);
      int kind=mount && mount!=body ? spot_vehicle_kind(mount,spot_local_team) : SPOT_INF;
      if (kind>=0) spot_apply(player,slot,kind==SPOT_INF?body:mount,(unsigned)kind,*origin,dst,now);
    }
  }
  ReleaseSRWLockExclusive(&spot_lock);
  return result;
}

static bool spot_mounted_enemy_soldier(Addr target) {
  struct { Addr player, body; unsigned char rest[48]; } rows[255];
  unsigned n=spot_int(spot_mod+MOD_SOLDIER_COUNT);
  if (n>255 || !n || !spot_read(spot_mod+MOD_SOLDIER_ROWS,rows,n*sizeof(*rows))) return false;
  for (unsigned i=0;i<n;++i) if (rows[i].body==target) {
    Addr p=rows[i].player;
    unsigned slot;
    return spot_player_valid(p,3-spot_local_team,&slot)
      && spot_ptr(p+0x1d18)==target && spot_soldier_alive(target);
  }
  return false;
}
static void spot_mounted(Addr owner, Addr target, const SpotVec *a, const SpotVec *b) {
  float range = fmaxf(spot_ranges[SPOT_INF],fmaxf(spot_ranges[SPOT_VEH],spot_ranges[SPOT_AA]));
  if (!spot_within(*a,*b,range) || !TryAcquireSRWLockExclusive(&spot_lock)) return;
  if (spot_check_engine()) {
    ULONGLONG now=GetTickCount64();
    spot_frame(now);
    unsigned slot;
    Addr vt=spot_ptr(target);
    bool inf=vt==spot_game+SOLDIER_VT;
    bool eligible=inf ? now>=spot_priority_until[SPOT_INF] && spot_near(*a,*b,SPOT_INF) :
      vt==spot_game+VEHICLE_VT && (now>=spot_priority_until[SPOT_VEH] || now>=spot_priority_until[SPOT_AA]);
    Addr player=eligible ? spot_mounted_bot(owner,&slot,now) : 0;
    if (player) {
      int kind=inf ? (spot_mounted_enemy_soldier(target) ? SPOT_INF : -1) : spot_vehicle_kind(target,spot_local_team);
      if (kind>=0) spot_apply(player,slot,target,(unsigned)kind,*a,*b,now);
    }
  }
  ReleaseSRWLockExclusive(&spot_lock);
}

static bool spot_after_ray(const SpotVec *a, const SpotVec *b, Addr owner, Addr target, float tolerance) {
  typedef bool (*Ray)(const SpotVec *,const SpotVec *,Addr,Addr,float);
  bool clear=((Ray)(spot_mod+MOD_RAY))(a,b,owner,target,tolerance);
  if (clear && (spot_int(spot_mod+MOD_SIGHT_DEFERRED)&255)==0) spot_mounted(owner,target,a,b);
  return clear;
}
static unsigned char spot_after_cached_ray(Addr cache, const SpotVec *a, const SpotVec *b,
                                           Addr owner, Addr target, Addr sensor, float tolerance) {
  typedef unsigned char (*Ray)(Addr,const SpotVec *,const SpotVec *,Addr,Addr,Addr,float);
  unsigned char clear=((Ray)(spot_mod+MOD_CACHED_RAY))(cache,a,b,owner,target,sensor,tolerance);
  /* A cached hit is valid for combat smoothing but is not sufficient for a new spot. */
  if (clear && (spot_int(spot_mod+MOD_SIGHT_DEFERRED)&255)==0 && spot_ptr(cache+56)==spot_ptr(spot_mod+MOD_TICK)) spot_mounted(owner,target,a,b);
  return clear;
}

typedef struct { unsigned rva; unsigned char expect[5]; Addr dest; unsigned char applied[5]; } SpotHook;
static SpotHook spot_hooks[] = {
  {0x0b9c01,{0xe8,0x5a,0xd2,0xfa,0xff},(Addr)spot_after_scan,{0}},
  {0x058dac,{0xe8,0xdf,0xe5,0x06,0x00},(Addr)spot_after_cached_ray,{0}},
  {0x058e43,{0xe8,0x38,0x79,0x02,0x00},(Addr)spot_after_ray,{0}}
};
#define SPOT_NHOOK (sizeof(spot_hooks)/sizeof(*spot_hooks))

static unsigned char *spot_relay(Addr base) {
  SYSTEM_INFO si;
  GetSystemInfo(&si);
  const Addr gran=si.dwAllocationGranularity;
  Addr scan=(base+gran-1)&~(gran-1), end=base+0x70000000;
  MEMORY_BASIC_INFORMATION b;
  while (scan<end && VirtualQuery((void *)scan,&b,sizeof(b))) {
    if (b.State==MEM_FREE && (Addr)b.BaseAddress+b.RegionSize-scan>=si.dwPageSize) {
      unsigned char *p=VirtualAlloc((void *)scan,si.dwPageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
      if (p) return p;
    }
    scan=((Addr)b.BaseAddress+b.RegionSize+gran-1)&~(gran-1);
  }
  return NULL;
}
static bool spot_install_hooks(Addr mod) {
  SYSTEM_INFO si;
  GetSystemInfo(&si);
  for (unsigned i=0;i<SPOT_NHOOK;i++)
    if (!spot_bytes(mod+spot_hooks[i].rva,spot_hooks[i].expect,5)) return false;
  unsigned char *relay=spot_relay(mod);
  if (!relay) return false;
  Addr pages[SPOT_NHOOK];
  DWORD prot[SPOT_NHOOK], old;
  unsigned np=0;
  for (unsigned i=0;i<SPOT_NHOOK;i++) {
    unsigned char *p=relay+16*i;
    memcpy(p,"\xff\x25\x00\x00\x00\x00",6);
    memcpy(p+6,&spot_hooks[i].dest,sizeof(Addr));
    intptr_t d=(Addr)p-(mod+spot_hooks[i].rva+5);
    int32_t disp=(int32_t)d;
    spot_hooks[i].applied[0]=0xe8;
    memcpy(spot_hooks[i].applied+1,&disp,sizeof(disp));
  }
  if (!VirtualProtect(relay,si.dwPageSize,PAGE_EXECUTE_READ,&old)) goto rollback;
  FlushInstructionCache(GetCurrentProcess(),relay,si.dwPageSize);
  for (unsigned i=0;i<SPOT_NHOOK;i++) {
    Addr page=(mod+spot_hooks[i].rva)&~((Addr)si.dwPageSize-1);
    unsigned j;
    for (j=0;j<np && pages[j]!=page;j++);
    if (j==np) {
      if (!VirtualProtect((void *)page,si.dwPageSize,PAGE_EXECUTE_READWRITE,prot+np)) goto rollback;
      pages[np++]=page;
    }
  }
  spot_mod=mod;
  for (unsigned i=0;i<SPOT_NHOOK;i++) {
    unsigned char *addr=(void *)(mod+spot_hooks[i].rva);
    memcpy(addr,spot_hooks[i].applied,5);
    FlushInstructionCache(GetCurrentProcess(),addr,5);
  }
  while (np) { --np; VirtualProtect((void *)pages[np],si.dwPageSize,prot[np],&old); }
  InterlockedExchange(&spot_hooks_on,1);
  return true;
rollback:
  while (np) { --np; VirtualProtect((void *)pages[np],si.dwPageSize,prot[np],&old); }
  VirtualFree(relay,0,MEM_RELEASE);
  return false;
}

static void spot_install(HMODULE mod) {
  char ini[MAX_PATH+sizeof("\\bf1bot_spot.ini")], exe[MAX_PATH];
  snprintf(ini,sizeof(ini),"%s\\bf1bot_spot.ini",g_dir);
  spot_load_config(ini);
  plog("spot_config inf=%u veh=%u aa=%u bot_cd=%u target_cd=%u",
       (unsigned)spot_ranges[SPOT_INF],(unsigned)spot_ranges[SPOT_VEH],
       (unsigned)spot_ranges[SPOT_AA],spot_bot_cooldown_ms,spot_target_cooldown_ms);
  if (!spot_enabled) return;
  DWORD n=GetModuleFileNameA(NULL,exe,MAX_PATH);
  char *name=n && n<MAX_PATH ? strrchr(exe,'\\') : NULL;
  if (!name || _stricmp(name+1,"BF1OFFLINE.exe")) {
    plog("spot_hooks disabled: not BF1OFFLINE.exe");
    return;
  }
  spot_game=(Addr)GetModuleHandleA(NULL);
  if (spot_install_hooks((Addr)mod)) plog("spot_hooks installed=%u",(unsigned)SPOT_NHOOK);
  else plog("spot_hooks disabled: EXPECT or relay protection failed");
}

static void spot_watchdog(void) {
  if (!InterlockedCompareExchange(&spot_hooks_on,0,0)) return;
  unsigned ok=0;
  for (unsigned i=0;i<SPOT_NHOOK;i++)
    ok+=spot_bytes(spot_mod+spot_hooks[i].rva,spot_hooks[i].applied,5);
  plog("spot_hooks watchdog intact=%u total=%u",ok,(unsigned)SPOT_NHOOK);
}


static DWORD WINAPI watchdog(LPVOID param) {
  HMODULE m = (HMODULE)param;
  for (int round = 0; round < 30; round++) {
    Sleep(500);
    for (int i = 0; i < g_npatch; i++) {
      PATCH *p = &g_patches[i];
      if (p->applied == 1 || p->applied == 2) {
        unsigned char *addr = (unsigned char *)m + p->rva;
        int ok = 1;
        for (int k = 0; k < p->len; k++) {
          if (p->hasrepl[k] && addr[k] != p->repl[k]) { ok = 0; break; }
        }
        if (!ok) { plog("patch 0x%X: REVERTED detected; live code left untouched", p->rva); p->applied = 0; }
      }
    }
  }
  int ok = 0, fail = 0;
  for (int i = 0; i < g_npatch; i++) { if (g_patches[i].applied) ok++; else fail++; }
  spot_watchdog();
  plog("watchdog end: applied=%d failed=%d total=%d", ok, fail, g_npatch);
  return 0;
}

static void do_patch_work(HMODULE m) {
  if (!m) return;
  int ready = 0;
  for (int i = 0; i < 400; i++) { if (module_ready(m)) { ready = 1; break; } Sleep(25); }
  plog("module=%p unpack_ready=%d", (void *)m, ready);
  if (!ready || !load_patches()) { plog("patch table not applied"); return; }
  for (int i = 0; i < g_npatch; i++) {
    if (apply_one(m, &g_patches[i], 0) != 1) {
      plog("preflight failed; nothing written");
      return;
    }
  }
  int ok = 0, fail = 0, skip = 0;
  for (int i = 0; i < g_npatch; i++) {
    int r = apply_one(m, &g_patches[i], 1);
    if (r != 1) { fail++; skip = g_npatch - i - 1; break; }
    ok++;
  }
  plog("patch summary: ok=%d fail=%d skipped=%d", ok, fail, skip);
  if (fail) return;
  spot_install(m);
  HANDLE t = CreateThread(NULL, 0, watchdog, m, 0, NULL);
  if (t) CloseHandle(t); else plog("watchdog start failed %lu", GetLastError());
}

static void init_paths(HMODULE self) {
  GetModuleFileNameA(self, g_dir, MAX_PATH);
  g_dir[MAX_PATH - 1] = 0;
  char *slash = strrchr(g_dir, '\\');
  if (slash) *slash = 0;
  sprintf(g_logpath, "%s\\bf1bot_patch.log", g_dir);
  sprintf(g_patchpath, "%s\\bf1bot_patches.txt", g_dir);
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved) {
  (void)reserved;
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(hinst);
    InitializeCriticalSection(&g_logcs);
    init_paths((HMODULE)hinst);
    plog("=== dinput8 proxy attach (build 3 / v3.3) ===");
    char modpath[MAX_PATH + sizeof("\\bf1bot.dll")];
    sprintf(modpath, "%s\\bf1bot.dll", g_dir);
    HMODULE m = LoadLibraryA(modpath);
    plog("LoadLibrary(%s) -> %p err=%lu", modpath, (void *)m, GetLastError());
    if (m) {
      do_patch_work(m);
    } else {
      plog("FATAL: mod dll not loaded; game continues unpatched");
    }
  }
  return TRUE;
}

static BOOL CALLBACK init_real(PINIT_ONCE once, PVOID arg, PVOID *context) {
  (void)once; (void)arg; (void)context;
  char sys[MAX_PATH];
  GetSystemDirectoryA(sys, MAX_PATH);
  strcat(sys, "\\dinput8.dll");
  g_real = LoadLibraryA(sys);
  return g_real != NULL;
}

static HMODULE real_dinput8(void) {
  return InitOnceExecuteOnce(&g_real_once, init_real, NULL, NULL) ? g_real : NULL;
}

extern HRESULT WINAPI DirectInput8Create(HINSTANCE hinst, DWORD dwVersion, const IID *riidltf, LPVOID *ppvOut, LPUNKNOWN punkOuter);
extern void *WINAPI GetdfDIJoystick(void);
extern HRESULT WINAPI DllCanUnloadNow(void);
extern HRESULT WINAPI DllGetClassObject(const IID *rclsid, const IID *riid, LPVOID *ppv);
extern HRESULT WINAPI DllRegisterServer(void);
extern HRESULT WINAPI DllUnregisterServer(void);

HRESULT WINAPI DirectInput8Create(HINSTANCE hinst, DWORD dwVersion, const IID *riidltf, LPVOID *ppvOut, LPUNKNOWN punkOuter) {
  HMODULE r = real_dinput8();
  if (!r) return E_FAIL;
  PFN_DirectInput8Create f = (PFN_DirectInput8Create)(void (*)(void))GetProcAddress(r, "DirectInput8Create");
  if (!f) return E_FAIL;
  return f(hinst, dwVersion, riidltf, ppvOut, punkOuter);
}
void *WINAPI GetdfDIJoystick(void) {
  HMODULE r = real_dinput8();
  if (!r) return NULL;
  PFN_GetdfDIJoystick f = (PFN_GetdfDIJoystick)(void (*)(void))GetProcAddress(r, "GetdfDIJoystick");
  return f ? f() : NULL;
}
HRESULT WINAPI DllCanUnloadNow(void) {
  HMODULE r = real_dinput8();
  if (!r) return S_FALSE;
  HRESULT (WINAPI *f)(void) = (HRESULT (WINAPI *)(void))(void (*)(void))GetProcAddress(r, "DllCanUnloadNow");
  return f ? f() : S_FALSE;
}
HRESULT WINAPI DllGetClassObject(const IID *rclsid, const IID *riid, LPVOID *ppv) {
  HMODULE r = real_dinput8();
  if (!r) return E_FAIL;
  HRESULT (WINAPI *f)(const IID *, const IID *, LPVOID *) =
      (HRESULT (WINAPI *)(const IID *, const IID *, LPVOID *))(void (*)(void))GetProcAddress(r, "DllGetClassObject");
  return f ? f(rclsid, riid, ppv) : E_FAIL;
}
HRESULT WINAPI DllRegisterServer(void) {
  HMODULE r = real_dinput8();
  if (!r) return E_FAIL;
  HRESULT (WINAPI *f)(void) = (HRESULT (WINAPI *)(void))(void (*)(void))GetProcAddress(r, "DllRegisterServer");
  return f ? f() : E_FAIL;
}
HRESULT WINAPI DllUnregisterServer(void) {
  HMODULE r = real_dinput8();
  if (!r) return E_FAIL;
  HRESULT (WINAPI *f)(void) = (HRESULT (WINAPI *)(void))(void (*)(void))GetProcAddress(r, "DllUnregisterServer");
  return f ? f() : E_FAIL;
}
