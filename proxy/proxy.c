// dinput8.dll proxy loader + byte patcher for BF1BOT mod (v3.4.2)
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <math.h>
#include <wchar.h>
#include <errno.h>

typedef HRESULT (WINAPI *PFN_DirectInput8Create)(HINSTANCE, DWORD, const IID *, LPVOID *, LPUNKNOWN);
typedef void *(WINAPI *PFN_GetdfDIJoystick)(void);
typedef HRESULT (WINAPI *PFN_DllCanUnloadNow)(void);
typedef HRESULT (WINAPI *PFN_DllGetClassObject)(const IID *, const IID *, LPVOID *);
typedef HRESULT (WINAPI *PFN_DllRegisterServer)(void);
typedef HRESULT (WINAPI *PFN_DllUnregisterServer)(void);
typedef int (WINAPI *PFN_MessageBoxW)(HWND, LPCWSTR, LPCWSTR, UINT);

#define PATH_CAP 32768
static HMODULE g_self = NULL;
static HMODULE g_real = NULL;
static INIT_ONCE g_real_once = INIT_ONCE_STATIC_INIT;
static LONG g_mod_started = 0;
static LONG g_warn_pending = 0;
static HANDLE g_warn_event = NULL;
static LPTOP_LEVEL_EXCEPTION_FILTER g_prev_uef = NULL;

static WCHAR g_selfpath[PATH_CAP];
static WCHAR g_exepath[PATH_CAP];
static WCHAR g_modpath[PATH_CAP];
static WCHAR g_logpath[PATH_CAP];
static WCHAR g_patchpath[PATH_CAP];
static WCHAR g_spotpath[PATH_CAP];
static WCHAR g_tweakpath[PATH_CAP];
static WCHAR g_temp_log[PATH_CAP];
static WCHAR g_warn_msg[1024];

static bool read_exact(const void *addr, void *out, SIZE_T length) {
  SIZE_T got;
  return ReadProcessMemory(GetCurrentProcess(), addr, out, length, &got) && got == length;
}

static bool mapped_pe(HMODULE m, IMAGE_NT_HEADERS64 *nt) {
  IMAGE_DOS_HEADER dos;
  return m && read_exact(m, &dos, sizeof(dos)) && dos.e_magic == IMAGE_DOS_SIGNATURE &&
    dos.e_lfanew >= (LONG)sizeof(dos) && dos.e_lfanew <= 0x10000 &&
    read_exact((const BYTE *)m + dos.e_lfanew, nt, sizeof(*nt)) && nt->Signature == IMAGE_NT_SIGNATURE &&
    nt->FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
    nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC;
}

#define MAXPATCH 512
#define MAXLEN 96

typedef struct {
  unsigned int rva;
  unsigned char expect[MAXLEN];
  unsigned char before[MAXLEN];
  unsigned char mask[MAXLEN];    /* 1 = must match, 0 = wildcard */
  unsigned char repl[MAXLEN];
  unsigned char hasrepl[MAXLEN]; /* 1 = replace with repl, 0 = keep */
  int len;
  char why[160];
  int applied;
} PATCH;

typedef struct {
  BYTE *addr;
  DWORD prior;
} WritablePage;

static PATCH g_patches[MAXPATCH];
static WritablePage g_patch_pages[2 * MAXPATCH];
static int g_npatch = 0;
static SRWLOCK g_logcs = SRWLOCK_INIT;

static bool append_log(const WCHAR *path, const char *buf, DWORD length) {
  HANDLE h = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                         NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if (h == INVALID_HANDLE_VALUE) return false;
  DWORD written = 0;
  bool ok = WriteFile(h, buf, length, &written, NULL) && written == length;
  CloseHandle(h);
  return ok;
}

static void plog(const char *fmt, ...) {
  char buf[1280];
  SYSTEMTIME st;
  GetLocalTime(&st);
  int n = snprintf(buf, sizeof(buf) - 2, "[%02u:%02u:%02u.%03u pid=%lu] ",
                   st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, GetCurrentProcessId());
  if (n < 0) n = 0;
  if ((size_t)n >= sizeof(buf) - 2) n = (int)(sizeof(buf) - 3);

  va_list ap;
  va_start(ap, fmt);
  int m = vsnprintf(buf + n, sizeof(buf) - (size_t)n - 2, fmt, ap);
  va_end(ap);

  size_t total;
  if (m < 0) {
    total = (size_t)n;
  } else if ((size_t)m >= sizeof(buf) - (size_t)n - 2) {
    total = sizeof(buf) - 3;
  } else {
    total = (size_t)n + (size_t)m;
  }
  buf[total++] = '\r';
  buf[total++] = '\n';
  buf[total] = '\0';

  AcquireSRWLockExclusive(&g_logcs);
  DWORD length = (DWORD)total;
  DWORD attr = g_logpath[0] ? GetFileAttributesW(g_logpath) : INVALID_FILE_ATTRIBUTES;
  bool readonly = attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_READONLY);
  if ((!g_logpath[0] || readonly || !append_log(g_logpath, buf, length)) &&
      (!g_temp_log[0] || !append_log(g_temp_log, buf, length))) {
    OutputDebugStringA(buf);
  }
  ReleaseSRWLockExclusive(&g_logcs);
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
  while (n && (s[n - 1] == '\r' || s[n - 1] == '\n' || s[n - 1] == ' ' || s[n - 1] == '\t')) s[--n] = 0;
}

static int load_patches(void) {
  g_npatch = 0;
  FILE *f = _wfopen(g_patchpath, L"r");
  if (!f) {
    plog("patches: cannot read adjacent bf1bot_patches.txt (errno=%d)", errno);
    return 0;
  }
  char line[1024];
  bool first = true;
  while (fgets(line, sizeof(line), f)) {
    if (!strchr(line, '\n') && !feof(f)) goto bad_table;
    if (first && !strncmp(line, "\xef\xbb\xbf", 3)) memmove(line, line + 3, strlen(line + 3) + 1);
    first = false;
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
    char *end = NULL;
    errno = 0;
    unsigned long rva_val = strtoul(line, &end, 16);
    if (end == line || !rva_val || errno == ERANGE || end[strspn(end, " \t")]) goto bad_table;
    p->rva = (unsigned int)rva_val;
    unsigned char w1[MAXLEN], w2[MAXLEN];
    int ne = parse_bytes(bar1 + 1, p->expect, w1, MAXLEN);
    int nr = parse_bytes(bar2 + 1, p->repl, w2, MAXLEN);
    if (ne < 0 || nr < 0 || ne != nr || ne == 0) {
      plog("patches: bad line rva=0x%X ne=%d nr=%d", p->rva, ne, nr);
      goto bad_table;
    }
    for (int i = 0; i < ne; i++) {
      p->mask[i] = w1[i] ? 0 : 1;
      p->hasrepl[i] = w2[i] ? 0 : 1;
    }
    p->len = ne;
    snprintf(p->why, sizeof(p->why), "%s", why);
    g_npatch++;
  }
  if (ferror(f)) goto bad_table;
  fclose(f);
  plog("patches: loaded %d entries from adjacent bf1bot_patches.txt", g_npatch);
  return g_npatch != 0;
bad_table:
  fclose(f);
  plog("invalid patch table near entry %d; nothing applied", g_npatch + 1);
  return 0;
}

/* readiness probe: first 16 bytes of sub_18011CB90 in the unpacked image */
static const unsigned char g_probe[16] = {
  0x4C,0x89,0x44,0x24,0x18,0x89,0x54,0x24,0x10,0x48,0x89,0x4C,0x24,0x08,0x55,0x53
};

static bool module_ready(HMODULE m, DWORD size) {
  unsigned char p[sizeof(g_probe)];
  return size >= 0x11cb90 + sizeof(p) && read_exact((BYTE *)m + 0x11cb90, p, sizeof(p)) &&
         !memcmp(p, g_probe, sizeof(p));
}

static bool patch_preflight(HMODULE m, DWORD size, PATCH *p) {
  unsigned char cur[MAXLEN];
  if ((SIZE_T)p->rva + p->len > size || !read_exact((BYTE *)m + p->rva, cur, p->len)) {
    plog("patch 0x%X: unreadable or outside BF1BOT image", p->rva);
    return false;
  }
  bool match = true, already = true;
  for (int i = 0; i < p->len; ++i) {
    if (p->mask[i] && cur[i] != p->expect[i]) match = false;
    if (p->hasrepl[i] ? cur[i] != p->repl[i] : p->mask[i] && cur[i] != p->expect[i]) already = false;
  }
  if (already) { p->applied = 2; return true; }
  if (!match) {
    char exp[80] = "", got[80] = "";
    for (int i = 0; i < p->len && i < 24; ++i) {
      snprintf(exp + 3 * i, 4, "%02X ", p->expect[i]);
      snprintf(got + 3 * i, 4, "%02X ", cur[i]);
    }
    plog("patch 0x%X: MISMATCH expect=[%s] found=[%s] (%s)", p->rva, exp, got, p->why);
  } else {
    memcpy(p->before, cur, p->len);
  }
  return match;
}

static bool allow_page(WritablePage *list, unsigned *n, BYTE *page, SIZE_T page_size) {
  for (unsigned i = 0; i < *n; ++i) if (list[i].addr == page) return true;
  if (*n >= 2 * MAXPATCH) return false;
  if (!VirtualProtect(page, page_size, PAGE_EXECUTE_READWRITE, &list[*n].prior)) return false;
  list[(*n)++].addr = page;
  return true;
}

static bool restore_pages(WritablePage *pages, unsigned n, SIZE_T page_size) {
  bool ok = true;
  while (n) {
    DWORD discard = 0;
    WritablePage p = pages[--n];
    if (!VirtualProtect(p.addr, page_size, p.prior, &discard)) {
      plog("restore protection failed at %p (win32=%lu)", (void *)p.addr, GetLastError());
      ok = false;
    }
  }
  return ok;
}

static bool patch_commit(HMODULE mod) {
  SYSTEM_INFO si;
  GetSystemInfo(&si);
  SIZE_T page_size = si.dwPageSize;
  unsigned np = 0;
  for (int i = 0; i < g_npatch; ++i) {
    PATCH *p = g_patches + i;
    if (p->applied == 2) continue;
    uintptr_t start = (uintptr_t)mod + p->rva;
    BYTE *first = (BYTE *)(start & ~(page_size - 1));
    BYTE *last = (BYTE *)((start + p->len - 1) & ~(page_size - 1));
    if (!allow_page(g_patch_pages, &np, first, page_size) ||
        !allow_page(g_patch_pages, &np, last, page_size)) {
      plog("patch 0x%X: cannot make pages writable (win32=%lu); nothing written", p->rva, GetLastError());
      restore_pages(g_patch_pages, np, page_size);
      return false;
    }
  }
  bool ok = true;
  for (int i = 0; i < g_npatch; ++i) {
    PATCH *p = g_patches + i;
    if (p->applied == 2) continue;
    BYTE *at = (BYTE *)mod + p->rva, data[MAXLEN];
    SIZE_T wrote = 0;
    for (int k = 0; k < p->len; ++k) data[k] = p->hasrepl[k] ? p->repl[k] : p->before[k];
    p->applied = 1;
    if (!WriteProcessMemory(GetCurrentProcess(), at, data, p->len, &wrote) || wrote != (SIZE_T)p->len ||
        !FlushInstructionCache(GetCurrentProcess(), at, p->len)) {
      plog("patch 0x%X: write failed (win32=%lu); rolling back batch", p->rva, GetLastError());
      for (int j = i; j >= 0; --j) {
        PATCH *row = g_patches + j;
        if (row->applied != 1) continue;
        BYTE *dst = (BYTE *)mod + row->rva;
        if (!WriteProcessMemory(GetCurrentProcess(), dst, row->before, row->len, &wrote) ||
            wrote != (SIZE_T)row->len || !FlushInstructionCache(GetCurrentProcess(), dst, row->len))
          plog("patch 0x%X: rollback failed (win32=%lu)", row->rva, GetLastError());
        row->applied = 0;
      }
      ok = false;
      break;
    }
  }
  bool protections = restore_pages(g_patch_pages, np, page_size);
  if (!ok || !protections) return false;
  for (int i = 0; i < g_npatch; ++i) {
    PATCH *p = g_patches + i;
    plog("patch 0x%X: %s (%s)", p->rva, p->applied == 2 ? "already patched" : "OK", p->why);
  }
  return true;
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
static volatile LONG spot_engine;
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

static unsigned spot_ini_uint(const WCHAR *ini, const WCHAR *key, unsigned fallback,
                              long minimum, long maximum) {
  WCHAR value[64], *end;
  DWORD n = GetPrivateProfileStringW(L"bf1bot", key, L"", value,
                                     (DWORD)(sizeof(value) / sizeof(value[0])), ini);
  if (!n || n == (DWORD)(sizeof(value) / sizeof(value[0])) - 1) return fallback;
  errno = 0;
  long number = wcstol(value, &end, 10);
  if (end == value) return fallback;
  while (*end == L' ' || *end == L'\t') ++end;
  if (*end && *end != L';' && *end != L'#') return fallback;
  if (errno == ERANGE) return number < 0 ? (unsigned)minimum : (unsigned)maximum;
  if (number < minimum) return (unsigned)minimum;
  if (number > maximum) return (unsigned)maximum;
  return (unsigned)number;
}

static void spot_load_config(const WCHAR *ini) {
  spot_enabled = GetPrivateProfileIntW(L"bf1bot", L"enable_auto_spot", 0, ini) == 1;
  spot_ranges[SPOT_INF] = (float)spot_ini_uint(ini, L"spot_infantry_range_m", 175, 30, 350);
  spot_ranges[SPOT_VEH] = (float)spot_ini_uint(ini, L"spot_vehicle_range_m", 425, 50, 800);
  spot_ranges[SPOT_AA] = (float)spot_ini_uint(ini, L"spot_aa_range_m", 500, 50, 1000);
  spot_bot_cooldown_ms = spot_ini_uint(ini, L"spot_bot_cooldown_ms", 6000, 1000, 30000);
  spot_target_cooldown_ms = spot_ini_uint(ini, L"spot_target_cooldown_ms", 7500, 1000, 30000);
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

static bool spot_host_is_bf1offline(void) {
  WCHAR *slash = wcsrchr(g_exepath, L'\\');
  if (!slash) slash = wcsrchr(g_exepath, L'/');
  const WCHAR *name = slash ? slash + 1 : g_exepath;
  return name[0] && _wcsicmp(name, L"BF1OFFLINE.exe") == 0;
}

/* Stage 2 check: runs once in-game after BF1OFFLINE.exe unpacks and initializes static pointers. */
static unsigned spot_bad_signature(void) {
  static const struct { unsigned rva, len; unsigned char bytes[12]; } sites[] = {
    {ACTIVE_SPOT, 5, {0xe9,0xdb,0x4c,0x4b,0x06}},
    {FIND_COMPONENT, 5, {0xe9,0x3b,0x6c,0x63,0x05}},
    {VEHICLE_HP, 5, {0xe9,0x1b,0x32,0x5a,0x05}},
    {0x79f28e0, 10, {0x48,0x89,0x5c,0x24,0x18,0x57,0x48,0x83,0xec,0x20}},
    {0x63b67d0, 12, {0x48,0x8d,0x05,0xb9,0xf3,0xaa,0xfd,0x48,0x39,0xc2,0x75,0x08}},
    {0x62d2980, 9, {0x48,0x8b,0x49,0x78,0x48,0x85,0xc9,0x0f,0x85}}
  };
  for (unsigned i = 0; i < sizeof(sites) / sizeof(*sites); ++i) {
    Addr a = spot_game + sites[i].rva;
    if (!spot_executable(a) || !spot_bytes(a, sites[i].bytes, sites[i].len)) return sites[i].rva;
  }
  Addr ti = spot_ptr(spot_game + SPOT_TYPEINFO);
  return (ti && ti == spot_game + SPOT_TYPEDATA) ? 0 : SPOT_TYPEINFO;
}

static bool spot_check_engine(void) {
  LONG state = __atomic_load_n(&spot_engine, __ATOMIC_ACQUIRE);
  if (state) return state == 1;
  if (!spot_game || spot_ptr(spot_mod + 0xeca360) != spot_game) return false;
  if (!spot_host_is_bf1offline()) {
    __atomic_store_n(&spot_engine, -1, __ATOMIC_RELEASE);
    plog("spot_engine disabled: host process is not BF1OFFLINE.exe");
    return false;
  }
  unsigned bad = spot_bad_signature();
  if (bad) {
    __atomic_store_n(&spot_engine, -1, __ATOMIC_RELEASE);
    plog("spot_engine disabled: signature mismatch at BF1OFFLINE.exe+0x%X", bad);
    return false;
  }
  __atomic_store_n(&spot_engine, 1, __ATOMIC_RELEASE);
  plog("spot_engine ready native_active=0x153DC00");
  return true;
}

static void spot_frame(ULONGLONG now) {
  ULONGLONG tick;
  ULONG generation = spot_int(spot_mod + MOD_GENERATION);
  Addr context = spot_ptr(spot_game + GAME_CONTEXT);
  if (generation != spot_generation || context != spot_context) {
    memset(spot_recent, 0, sizeof(spot_recent));
    memset(spot_bot_until, 0, sizeof(spot_bot_until));
    memset(spot_priority_until, 0, sizeof(spot_priority_until));
    spot_generation = generation;
    spot_context = context;
    spot_sample = ~(ULONGLONG)0;
  }
  if (!spot_summary_at) spot_summary_at = now + 30000;
  if (now >= spot_summary_at) {
    plog("spot_stats total=%u infantry=%u vehicle=%u aa=%u",
         spot_count[0] + spot_count[1] + spot_count[2], spot_count[0], spot_count[1], spot_count[2]);
    memset(spot_count, 0, sizeof(spot_count));
    spot_summary_at = now + 30000;
  }
  if (!spot_read(spot_mod + MOD_TICK, &tick, sizeof(tick)) || tick == spot_sample) return;
  spot_sample = tick;
  spot_players = spot_local_team = 0;
  Addr manager = spot_ptr(context + 104), roster = spot_ptr(manager + 0x2c0);
  unsigned n = spot_int(manager + 16);
  Addr local = spot_ptr(spot_mod + MOD_LOCAL_ID);
  if (!spot_ptr(spot_game + SERVER_WORLD) || !local || n > 255 || !n ||
      !spot_read(roster, spot_player, n * sizeof(*spot_player))) return;
  spot_players = n;
  for (unsigned i = 0; i < n; ++i) {
    Addr p = spot_player[i];
    if (p && spot_ptr(p + 0x38) == local && spot_ptr(p) == spot_game + PLAYER_VT
          && spot_int(p + 0x1d08) == i) {
      unsigned team = spot_int(p + 0x1c34);
      if (team == 1 || team == 2) spot_local_team = team;
      break;
    }
  }
}

static bool spot_player_valid(Addr player, unsigned team, unsigned *slot) {
  unsigned id = spot_int(player + 0x1d08);
  if (id >= spot_players || spot_player[id] != player || spot_ptr(player) != spot_game + PLAYER_VT
      || spot_int(player + 0x1c34) != team) return false;
  *slot = id;
  return true;
}
static bool spot_soldier_alive(Addr soldier) {
  if (spot_ptr(soldier) != spot_game + SOLDIER_VT) return false;
  Addr health = spot_ptr(soldier + 0x210);
  float hp;
  return spot_ptr(health) == spot_game + SOLDIER_HP_VT && spot_read(health + 0x20, &hp, sizeof(hp))
      && isfinite(hp) && hp > 0;
}
static bool spot_bot_valid(Addr player, Addr mount, unsigned *slot) {
  if (!spot_local_team || !spot_player_valid(player, spot_local_team, slot)) return false;
  uint64_t id = spot_ptr(player + 0x38);
  if ((id & UINT64_C(0xffffffffffffff00)) != UINT64_C(0x4246314400000000)) return false;
  return (!mount || spot_ptr(player + 0x1d58) == mount) && spot_soldier_alive(spot_ptr(player + 0x1d18));
}
static int spot_vehicle_kind(Addr target, unsigned team) {
  if (spot_ptr(target) != spot_game + VEHICLE_VT) return -1;
  Addr health = spot_ptr(target + 0x210);
  Addr vt = spot_ptr(health);
  if (vt != spot_game + VEHICLE_HP_VT || spot_ptr(vt + 0xf0) != spot_game + VEHICLE_HP) return -1;
  float hp = ((float (*)(Addr))(spot_game + VEHICLE_HP))(health);
  if (!(isfinite(hp) && hp > 0)) return -1;
  _Alignas(16) unsigned char info[352] = {0};
  if (!((unsigned char (*)(Addr, void *))(spot_mod + MOD_VEHICLE))(target, info)) return -1;
  unsigned owner;
  memcpy(&owner, info + 20, sizeof(owner));
  if (owner != 3 - team) return -1;
  info[sizeof(info) - 1] = 0;
  return ((unsigned (*)(const char *))(spot_mod + MOD_FIXED_KIND))((const char *)info + 0x80) == 1 ? SPOT_AA : SPOT_VEH;
}

static SpotRecent *spot_cooldown(Addr target, unsigned slot, unsigned kind, ULONGLONG now) {
  if (now < spot_bot_until[slot] || now < spot_priority_until[kind]) return NULL;
  SpotRecent *free_slot = NULL;
  for (unsigned i = 0; i < sizeof(spot_recent) / sizeof(*spot_recent); ++i) {
    SpotRecent *p = spot_recent + i;
    if (p->key == target && p->until > now) return NULL;
    if (!free_slot && p->until <= now) free_slot = p;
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
  if (!spot_near(src, dst, kind)) return;
  SpotRecent *recent = spot_cooldown(target, slot, kind, now);
  if (!recent) return;
  Addr list = spot_ptr(target + 0x38), vt = spot_ptr(target);
  if (!list || spot_ptr(vt + 0x118) != spot_game + FIND_COMPONENT) return;
  Addr comp = ((Addr (*)(Addr, Addr))(spot_game + FIND_COMPONENT))(target, spot_game + SPOT_TYPEINFO);
  if (spot_ptr(comp) != spot_game + SPOT_COMPONENT_VT || spot_ptr(comp + 8) != list) return;
  SpotNative before, after;
  float duration;
  Addr data = spot_ptr(comp + 0x10);
  if (!spot_read(data + 0x84, &duration, sizeof(duration)) || !isfinite(duration) || duration <= 0
      || !spot_read(comp + 0x70, &before, sizeof(before)) || !isfinite(before.time)
      || before.type >= 5 || before.type == 2 || before.begin != comp + 0x98
      || before.end < before.begin || before.end > before.begin + 64 || ((before.end - before.begin) & 7)) return;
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
  if (spot_ptr(mount) != spot_game + VEHICLE_VT || !spot_local_team) return 0;
  Addr begin = spot_ptr(mount + 0x1c0), end = spot_ptr(mount + 0x1c8);
  if (!begin || end <= begin || end - begin > 0x200 || ((end - begin) & 7)) return 0;
  for (Addr it = begin; it < end; it += 8) {
    Addr player = spot_ptr(spot_ptr(it) + 0xa8);
    if (player && spot_bot_valid(player, mount, slot) && now >= spot_bot_until[*slot]) return player;
  }
  return 0;
}

static uintptr_t spot_after_scan(Addr player, unsigned idx, const SpotVec *origin, const SpotVec *eye, float heading) {
  typedef uintptr_t (*Scan)(Addr, unsigned, const SpotVec *, const SpotVec *, float);
  uintptr_t result = ((Scan)(spot_mod + MOD_SCAN))(player, idx, origin, eye, heading);
  if (__atomic_load_n(&spot_engine, __ATOMIC_ACQUIRE) < 0 || idx >= 255 ||
      !TryAcquireSRWLockExclusive(&spot_lock)) {
    return result;
  }
  if (spot_check_engine()) {
    ULONGLONG now = GetTickCount64();
    spot_frame(now);
    Addr r = spot_mod + MOD_COMBAT + 504u * idx;
    unsigned gate = spot_int(r + 0x5c), slot, enemy_slot;
    Addr enemy = spot_ptr(r), body = spot_ptr(r + 8);
    SpotVec dst;
    if ((gate & 0xffff) == 1 && spot_ptr(r + 0x50) == spot_sample &&
        spot_bot_valid(player, 0, &slot) && now >= spot_bot_until[slot] &&
        spot_player_valid(enemy, 3 - spot_local_team, &enemy_slot) &&
        spot_ptr(enemy + 0x1d18) == body && spot_soldier_alive(body) &&
        spot_read(r + 384, &dst, sizeof(dst))) {
      Addr mount = spot_ptr(enemy + 0x1d58);
      int kind = mount && mount != body ? spot_vehicle_kind(mount, spot_local_team) : SPOT_INF;
      if (kind >= 0) spot_apply(player, slot, kind == SPOT_INF ? body : mount, (unsigned)kind, *origin, dst, now);
    }
  }
  ReleaseSRWLockExclusive(&spot_lock);
  return result;
}

static bool spot_mounted_enemy_soldier(Addr target) {
  struct { Addr player, body; unsigned char rest[48]; } rows[255];
  unsigned n = spot_int(spot_mod + MOD_SOLDIER_COUNT);
  if (n > 255 || !n || !spot_read(spot_mod + MOD_SOLDIER_ROWS, rows, n * sizeof(*rows))) return false;
  for (unsigned i = 0; i < n; ++i) if (rows[i].body == target) {
    Addr p = rows[i].player;
    unsigned slot;
    return spot_player_valid(p, 3 - spot_local_team, &slot)
      && spot_ptr(p + 0x1d18) == target && spot_soldier_alive(target);
  }
  return false;
}
static void spot_mounted(Addr owner, Addr target, const SpotVec *a, const SpotVec *b) {
  float range = fmaxf(spot_ranges[SPOT_INF], fmaxf(spot_ranges[SPOT_VEH], spot_ranges[SPOT_AA]));
  if (__atomic_load_n(&spot_engine, __ATOMIC_ACQUIRE) < 0 || !spot_within(*a, *b, range) ||
      !TryAcquireSRWLockExclusive(&spot_lock)) {
    return;
  }
  if (spot_check_engine()) {
    ULONGLONG now = GetTickCount64();
    spot_frame(now);
    unsigned slot;
    Addr vt = spot_ptr(target);
    bool inf = vt == spot_game + SOLDIER_VT;
    bool eligible = inf ? now >= spot_priority_until[SPOT_INF] && spot_near(*a, *b, SPOT_INF) :
      vt == spot_game + VEHICLE_VT && (now >= spot_priority_until[SPOT_VEH] || now >= spot_priority_until[SPOT_AA]);
    Addr player = eligible ? spot_mounted_bot(owner, &slot, now) : 0;
    if (player) {
      int kind = inf ? (spot_mounted_enemy_soldier(target) ? SPOT_INF : -1) : spot_vehicle_kind(target, spot_local_team);
      if (kind >= 0) spot_apply(player, slot, target, (unsigned)kind, *a, *b, now);
    }
  }
  ReleaseSRWLockExclusive(&spot_lock);
}

static bool spot_after_ray(const SpotVec *a, const SpotVec *b, Addr owner, Addr target, float tolerance) {
  typedef bool (*Ray)(const SpotVec *, const SpotVec *, Addr, Addr, float);
  bool clear = ((Ray)(spot_mod + MOD_RAY))(a, b, owner, target, tolerance);
  if (clear && __atomic_load_n(&spot_engine, __ATOMIC_ACQUIRE) >= 0 &&
      (spot_int(spot_mod + MOD_SIGHT_DEFERRED) & 255) == 0) {
    spot_mounted(owner, target, a, b);
  }
  return clear;
}
static unsigned char spot_after_cached_ray(Addr cache, const SpotVec *a, const SpotVec *b,
                                           Addr owner, Addr target, Addr sensor, float tolerance) {
  typedef unsigned char (*Ray)(Addr, const SpotVec *, const SpotVec *, Addr, Addr, Addr, float);
  unsigned char clear = ((Ray)(spot_mod + MOD_CACHED_RAY))(cache, a, b, owner, target, sensor, tolerance);
  /* A cached hit is valid for combat smoothing but is not sufficient for a new spot. */
  if (clear && __atomic_load_n(&spot_engine, __ATOMIC_ACQUIRE) >= 0 &&
      (spot_int(spot_mod + MOD_SIGHT_DEFERRED) & 255) == 0 &&
      spot_ptr(cache + 56) == spot_ptr(spot_mod + MOD_TICK)) {
    spot_mounted(owner, target, a, b);
  }
  return clear;
}

typedef struct { unsigned rva; unsigned char expect[5]; Addr dest; unsigned char applied[5]; } SpotHook;
static SpotHook spot_hooks[] = {
  {0x0b9c01, {0xe8,0x5a,0xd2,0xfa,0xff}, (Addr)spot_after_scan, {0}},
  {0x058dac, {0xe8,0xdf,0xe5,0x06,0x00}, (Addr)spot_after_cached_ray, {0}},
  {0x058e43, {0xe8,0x38,0x79,0x02,0x00}, (Addr)spot_after_ray, {0}}
};
#define SPOT_NHOOK (sizeof(spot_hooks) / sizeof(*spot_hooks))

static unsigned char *spot_relay(Addr base) {
  SYSTEM_INFO si;
  GetSystemInfo(&si);
  const Addr gran = si.dwAllocationGranularity;
  Addr scan = (base + gran - 1) & ~(gran - 1);
  Addr end = (base <= UINTPTR_MAX - (Addr)0x70000000u) ? (base + (Addr)0x70000000u) : UINTPTR_MAX;
  MEMORY_BASIC_INFORMATION b;
  while (scan < end && VirtualQuery((void *)scan, &b, sizeof(b))) {
    if (b.State == MEM_FREE && (Addr)b.BaseAddress + b.RegionSize - scan >= si.dwPageSize) {
      unsigned char *p = VirtualAlloc((void *)scan, si.dwPageSize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
      if (p) return p;
    }
    Addr next = ((Addr)b.BaseAddress + b.RegionSize + gran - 1) & ~(gran - 1);
    if (next <= scan) break;
    scan = next;
  }
  return NULL;
}

static bool spot_install_hooks(Addr mod) {
  SYSTEM_INFO si;
  GetSystemInfo(&si);
  for (unsigned i = 0; i < SPOT_NHOOK; i++)
    if (!spot_bytes(mod + spot_hooks[i].rva, spot_hooks[i].expect, 5)) return false;
  unsigned char *relay = spot_relay(mod);
  if (!relay) return false;
  Addr pages[SPOT_NHOOK];
  DWORD prot[SPOT_NHOOK], old;
  unsigned np = 0;
  for (unsigned i = 0; i < SPOT_NHOOK; i++) {
    unsigned char *p = relay + 16 * i;
    intptr_t d = (intptr_t)(Addr)p - (intptr_t)(mod + spot_hooks[i].rva + 5);
    if (d < INT32_MIN || d > INT32_MAX) {
      VirtualFree(relay, 0, MEM_RELEASE);
      return false;
    }
    memcpy(p, "\xff\x25\x00\x00\x00\x00", 6);
    memcpy(p + 6, &spot_hooks[i].dest, sizeof(Addr));
    int32_t disp = (int32_t)d;
    spot_hooks[i].applied[0] = 0xe8;
    memcpy(spot_hooks[i].applied + 1, &disp, sizeof(disp));
  }
  if (!VirtualProtect(relay, si.dwPageSize, PAGE_EXECUTE_READ, &old)) goto rollback;
  FlushInstructionCache(GetCurrentProcess(), relay, si.dwPageSize);
  for (unsigned i = 0; i < SPOT_NHOOK; i++) {
    Addr page = (mod + spot_hooks[i].rva) & ~((Addr)si.dwPageSize - 1);
    unsigned j;
    for (j = 0; j < np && pages[j] != page; j++);
    if (j == np) {
      if (!VirtualProtect((void *)page, si.dwPageSize, PAGE_EXECUTE_READWRITE, prot + np)) goto rollback;
      pages[np++] = page;
    }
  }
  spot_mod = mod;
  for (unsigned i = 0; i < SPOT_NHOOK; i++) {
    unsigned char *addr = (unsigned char *)(mod + spot_hooks[i].rva);
    memcpy(addr, spot_hooks[i].applied, 5);
    FlushInstructionCache(GetCurrentProcess(), addr, 5);
  }
  while (np) { --np; VirtualProtect((void *)pages[np], si.dwPageSize, prot[np], &old); }
  InterlockedExchange(&spot_hooks_on, 1);
  return true;
rollback:
  while (np) { --np; VirtualProtect((void *)pages[np], si.dwPageSize, prot[np], &old); }
  VirtualFree(relay, 0, MEM_RELEASE);
  return false;
}

/* Stage 1 install: check INI flag and BF1BOT's 3 CALL sites only; native EXE checks are deferred until Stage 2. */
static void spot_install(HMODULE mod) {
  spot_load_config(g_spotpath);
  plog("spot_config inf=%u veh=%u aa=%u bot_cd=%u target_cd=%u",
       (unsigned)spot_ranges[SPOT_INF], (unsigned)spot_ranges[SPOT_VEH],
       (unsigned)spot_ranges[SPOT_AA], spot_bot_cooldown_ms, spot_target_cooldown_ms);
  if (!spot_enabled) {
    plog("spot_hooks disabled: enable_auto_spot is off");
    return;
  }
  if (spot_install_hooks((Addr)mod)) plog("spot_hooks installed=%u", (unsigned)SPOT_NHOOK);
  else plog("spot_hooks disabled: BF1BOT EXPECT or relay protection failed");
}

static void spot_watchdog(void) {
  if (!InterlockedCompareExchange(&spot_hooks_on, 0, 0)) return;
  unsigned ok = 0;
  for (unsigned i = 0; i < SPOT_NHOOK; i++)
    ok += spot_bytes(spot_mod + spot_hooks[i].rva, spot_hooks[i].applied, 5);
  plog("spot_hooks watchdog intact=%u total=%u", ok, (unsigned)SPOT_NHOOK);
}

/* The two relays run inside native AutoBoard, after its activity/retreat gates. */
static Addr vehicle_mod;
static bool vehicle_hooks_on, passenger_approach, repair_takeover;
static SRWLOCK vehicle_track_lock = SRWLOCK_INIT;
static struct {
  Addr world, vehicle, driver;
  uint64_t tick;
  SpotVec pos;
  bool slow;
} vehicle_track;

static bool vehicle_slow(Addr world, Addr vehicle, Addr driver, uint64_t tick, SpotVec pos) {
  AcquireSRWLockExclusive(&vehicle_track_lock);
  uint64_t elapsed = tick - vehicle_track.tick;
  if (vehicle_track.world != world || vehicle_track.vehicle != vehicle ||
      vehicle_track.driver != driver || elapsed > 90) {
    vehicle_track.world = world;
    vehicle_track.vehicle = vehicle;
    vehicle_track.driver = driver;
    vehicle_track.tick = tick;
    vehicle_track.pos = pos;
    vehicle_track.slow = false;
  } else if (elapsed >= 12) {
    float x = pos.x - vehicle_track.pos.x, y = pos.y - vehicle_track.pos.y;
    float z = pos.z - vehicle_track.pos.z;
    float travel = 2.5f * (float)elapsed / 60.0f;
    vehicle_track.slow = x*x + y*y + z*z <= travel*travel;
    vehicle_track.pos = pos;
    vehicle_track.tick = tick;
  }
  bool slow = vehicle_track.slow;
  ReleaseSRWLockExclusive(&vehicle_track_lock);
  return slow;
}

typedef struct {
  Addr entity, seats;
  unsigned count, team;
  BYTE transform[0x38];
  SpotVec pos;
  BYTE reserved[0x24];
  char model[0xc0];
} CrewSnapshot;
_Static_assert(offsetof(CrewSnapshot, pos) == 0x50 && offsetof(CrewSnapshot, model) == 0x80,
               "native vehicle snapshot layout");

typedef Addr (*CrewRead)(Addr);
typedef BYTE (*CrewPredicate)(Addr);
typedef unsigned (*CrewClass)(const char *, const char *);

static bool vehicle_passenger_target(Addr driver, const CrewSnapshot *v, const BYTE *frame, bool *in_range) {
  unsigned team;
  memcpy(&team, frame + 0x54, sizeof(team));
  if (!v->entity || !v->seats || v->count < 2 || v->count > 64 ||
      (team != 1 && team != 2) || (v->team && v->team != team) ||
      !v->model[0] || !memchr(v->model, 0, sizeof(v->model))) return false;
  const SpotVec *bot;
  memcpy(&bot, frame + 0x78, sizeof(bot));
  const float dx = bot->x - v->pos.x, dz = bot->z - v->pos.z;
  const float d2 = dx*dx + dz*dz;
  if (!(d2 <= 18.0f * 18.0f && fabsf(bot->y - v->pos.y) < 3.0f)) return false;
  if (spot_ptr(driver + 0x1d38) != v->entity ||
      !((CrewPredicate)(vehicle_mod + 0xde380))(driver) ||
      ((unsigned (*)(Addr))(vehicle_mod + 0x40dd0))(driver + 0x1c34) != team ||
      ((CrewPredicate)(vehicle_mod + 0x730c0))((Addr)v->model) ||
      ((CrewClass)(vehicle_mod + 0x7d6a0))(v->model, NULL) != 2) return false;

  bool vacant = false;
  for (unsigned i = 1; i < v->count && i <= 2; ++i) {
    Addr seat = 0, occupant = 0;
    if (read_exact((const void *)(v->seats + sizeof(Addr)*i), &seat, sizeof(seat)) && seat &&
        read_exact((const void *)(seat + 0xa8), &occupant, sizeof(occupant)) && !occupant) {
      vacant = true;
      break;
    }
  }
  if (!vacant) return false;

  Addr world = spot_ptr(vehicle_mod + 0xbadbe8);
  uint64_t tick = spot_ptr(vehicle_mod + MOD_TICK);
  *in_range = d2 < 25.0f;
  return world && vehicle_slow(world, v->entity, driver, tick, v->pos);
}

static void observe_driver(Addr driver, const CrewSnapshot *v, const BYTE *frame);

static Addr vehicle_candidate(Addr slot, const CrewSnapshot *v, const BYTE *frame) {
  Addr driver = ((CrewRead)(vehicle_mod + 0x413e0))(slot);
  observe_driver(driver,v,frame);
  if (!passenger_approach) return driver;
  bool in_range;
  if (driver && vehicle_passenger_target(driver, v, frame, &in_range) && !in_range) return 0;
  return driver;
}

/* 0 = continue native checks and route; 1 = native cancellation; 2 = hand off to the next stock scan. */
static int vehicle_follow(Addr slot, const CrewSnapshot *v, const BYTE *frame, BYTE *record) {
  Addr driver = ((CrewRead)(vehicle_mod + 0x413e0))(slot);
  if (!driver) return 0;
  if (!passenger_approach) return 1;
  bool in_range;
  if (!vehicle_passenger_target(driver, v, frame, &in_range)) return 1;
  if (!in_range) return 0;

  uint64_t start, tick = spot_ptr(vehicle_mod + MOD_TICK);
  memcpy(&start, record + 0x40, sizeof(start));
  if (tick - start > 1800) return 1;

  unsigned bot;
  const SpotVec *pos;
  Addr input;
  memcpy(&bot, frame + 0x74, sizeof(bot));
  memcpy(&pos, frame + 0x78, sizeof(pos));
  memcpy(&input, (const BYTE *)v - 0x10, sizeof(input));
  if (((BYTE (*)(unsigned, const SpotVec *, Addr))(vehicle_mod + 0xc8700))(bot, pos, input))
    return 1;

  ((void (*)(unsigned, const char *))(vehicle_mod + 0x76b40))(bot, "passenger_handoff");
  /* Only arrival skips the native 180-tick cancellation backoff; next scan still owns entry. */
  memcpy(record + 0x28, &tick, sizeof(tick));
  return 2;
}

static struct {
  unsigned rva, len;
  const char *expect;
  BYTE applied[14];
} vehicle_hooks[] = {
  {0x6cbd1, 5, "\xe8\x0a\x48\xfd\xff", {0}},
  {0x6cf55, 14, "\xe8\x86\x44\xfd\xff\x48\x85\xc0\x0f\x85\x34\x06\x00\x00", {0}},
};
#define VEHICLE_NHOOK (sizeof(vehicle_hooks) / sizeof(*vehicle_hooks))

static void vehicle_rel32(BYTE *at, Addr dest) {
  int32_t disp = (int32_t)(dest - (Addr)(at + 4));
  memcpy(at, &disp, sizeof(disp));
}

static bool vehicle_install_hooks(Addr mod) {
  for (unsigned i = 0; i < VEHICLE_NHOOK; ++i)
    if (!spot_bytes(mod + vehicle_hooks[i].rva, vehicle_hooks[i].expect, vehicle_hooks[i].len))
      return false;

  SYSTEM_INFO si;
  GetSystemInfo(&si);
  BYTE *relay = spot_relay(mod);
  if (!relay) return false;
  /* Scan keeps the original CALL frame. Follow replaces CALL/test/jnz, so its entry RSP is pre-CALL. */
  static const BYTE scan[] =
    "\x48\x8d\x55\xf0" "\x4c\x8d\x44\x24\x08" "\xff\x25\0\0\0\0";
  static const BYTE follow[] =
    "\x48\x8d\x55\xf0" "\x49\x89\xe0" "\x4d\x89\xe9"
    "\xff\x15\x16\0\0\0" "\x83\xf8\x02" "\x0f\x84\0\0\0\0"
    "\x85\xc0" "\x0f\x85\0\0\0\0" "\xe9\0\0\0\0";
  BYTE *p = relay + 32;
  Addr scan_fn = (Addr)vehicle_candidate, follow_fn = (Addr)vehicle_follow;
  memcpy(relay, scan, sizeof(scan)-1);
  memcpy(relay + sizeof(scan)-1, &scan_fn, sizeof(scan_fn));
  memcpy(p, follow, sizeof(follow)-1);
  memcpy(p + sizeof(follow)-1, &follow_fn, sizeof(follow_fn));
  vehicle_rel32(p + 21, mod + 0x6d5a6);
  vehicle_rel32(p + 29, mod + 0x6d597);
  vehicle_rel32(p + 34, mod + 0x6cf63);

  DWORD old;
  if (!VirtualProtect(relay, si.dwPageSize, PAGE_EXECUTE_READ, &old) ||
      !FlushInstructionCache(GetCurrentProcess(), relay, si.dwPageSize)) {
    VirtualFree(relay, 0, MEM_RELEASE);
    return false;
  }
  unsigned pages = 0;
  for (unsigned i = 0; i < VEHICLE_NHOOK; ++i) {
    BYTE *at = (BYTE *)mod + vehicle_hooks[i].rva;
    size_t len = vehicle_hooks[i].len;
    Addr mask = ~((Addr)si.dwPageSize - 1);
    if (!allow_page(g_patch_pages, &pages, (BYTE *)((Addr)at & mask), si.dwPageSize) ||
        !allow_page(g_patch_pages, &pages, (BYTE *)((Addr)(at + len - 1) & mask), si.dwPageSize)) {
      restore_pages(g_patch_pages, pages, si.dwPageSize);
      VirtualFree(relay, 0, MEM_RELEASE);
      return false;
    }
    BYTE *bytes = vehicle_hooks[i].applied;
    memset(bytes, 0x90, len);
    bytes[0] = i ? 0xe9 : 0xe8;
    int32_t d = (int32_t)((Addr)(i ? p : relay) - (Addr)(at + 5));
    memcpy(bytes + 1, &d, sizeof(d));
  }
  vehicle_mod = mod;
  for (unsigned i = 0; i < VEHICLE_NHOOK; ++i) {
    BYTE *at = (BYTE *)mod + vehicle_hooks[i].rva;
    memcpy(at, vehicle_hooks[i].applied, vehicle_hooks[i].len);
    FlushInstructionCache(GetCurrentProcess(), at, vehicle_hooks[i].len);
  }
  restore_pages(g_patch_pages, pages, si.dwPageSize);
  return true;
}

static void vehicle_install(HMODULE mod) {
  passenger_approach=GetPrivateProfileIntW(L"vehicles", L"enable_passenger_approach", 1, g_tweakpath)==1;
  if (!passenger_approach && !repair_takeover) {
    plog("vehicle_hooks disabled: enable_passenger_approach is off");
    return;
  }
  vehicle_hooks_on = vehicle_install_hooks((Addr)mod);
  plog(vehicle_hooks_on ? "vehicle_hooks installed=2" : "vehicle_hooks disabled: EXPECT or relay failed");
}

static void vehicle_watchdog(void) {
  if (!vehicle_hooks_on) return;
  unsigned ok = 0;
  for (unsigned i = 0; i < VEHICLE_NHOOK; ++i)
    ok += spot_bytes(vehicle_mod + vehicle_hooks[i].rva, vehicle_hooks[i].applied, vehicle_hooks[i].len);
  plog("vehicle_hooks watchdog intact=%u total=%u%s", ok, (unsigned)VEHICLE_NHOOK,
       ok == VEHICLE_NHOOK ? "" : " REVERTED detected; live code left untouched");
}

enum { R2_TAKEOVER, R2_PROMOTE, R2_UNSTUCK, R2_SPAWN, R2_REPUSH, R2_NSTATS };
static bool repair_unstuck, repair_ops;
static unsigned repair_delay_ms;
static Addr repair_mod;
static volatile LONG repair_counts[R2_NSTATS];
static void repair_metric(unsigned field) {
  InterlockedIncrement(repair_counts + field);
}

static void repair_summary(void) {
  LONG count[R2_NSTATS];
  for (unsigned i=0; i<R2_NSTATS; ++i) count[i] = InterlockedExchange(repair_counts+i, 0);
  plog("v35_stats takeover=%ld seat_promote=%ld veh_unstuck=%ld ops_spawn_override=%ld ops_repush=%ld",
       count[0],count[1],count[2],count[3],count[4]);
}

static float distance_xz2(SpotVec a, SpotVec b) {
  float x=a.x-b.x, z=a.z-b.z;
  return x*x+z*z;
}

typedef struct { Addr world, vehicle, seats; ULONGLONG seen, human_at, vacant_at, retry_at; } SeatGrace;
static SeatGrace seat_grace[64];

static SeatGrace *seat_state(const CrewSnapshot *v, ULONGLONG now) {
  Addr world = spot_ptr(repair_mod + 0xbadbe8);
  SeatGrace *s = seat_grace + (((v->entity >> 4) ^ (v->entity >> 13)) & 63);
  if (!world || s->world != world || s->vehicle != v->entity || s->seats != v->seats ||
      now - s->seen > 12000)
    *s = (SeatGrace){.world=world,.vehicle=v->entity,.seats=v->seats};
  s->seen = now;
  return s;
}

static bool crew_ground(const CrewSnapshot *v, unsigned team) {
  return v->entity && v->seats && v->count && v->count<=64 && (team==1 || team==2) &&
    (!v->team || v->team==team) && v->model[0] && memchr(v->model,0,sizeof(v->model)) &&
    ((CrewClass)(repair_mod+0x7d6a0))(v->model,NULL)==2 &&
    !((CrewPredicate)(repair_mod+0x730c0))((Addr)v->model);
}

/* A missing seat object is not a free seat. */
static Addr seat_occupant(const CrewSnapshot *v, unsigned seat) {
  Addr at=spot_ptr(v->seats+8*seat), player;
  return at && spot_read(at+0xa8,&player,sizeof(player)) ? player : UINTPTR_MAX;
}

static bool seat_engine_ready(void) {
  static const BYTE expected[] = {0x48,0x8b,0xc4,0x41,0x56,0x48,0x83,0xec,0x70,
                                  0x48,0xc7,0x40,0xa8,0xfe,0xff,0xff,0xff};
  Addr f = spot_game + 0xd461d0;
  return spot_game && spot_ptr(repair_mod+0xeca360)==spot_game &&
         spot_executable(f) && spot_bytes(f,expected,sizeof(expected));
}

static void observe_driver(Addr driver, const CrewSnapshot *v, const BYTE *frame) {
  if (!repair_takeover || !driver || !repair_mod) return;
  unsigned team;
  memcpy(&team,frame+0x54,sizeof(team));
  if (!crew_ground(v,team) || spot_ptr(driver+0x1d38)!=v->entity ||
      !((CrewPredicate)(repair_mod+0xde380))(driver)) return;
  ULONGLONG now=GetTickCount64();
  SeatGrace *s=seat_state(v,now);
  s->human_at=now;
  s->vacant_at=0;
}

/* Let embarked crew have first refusal; stock scans still own route and native entry. */
static BYTE repair_wait_crew(const CrewSnapshot *v, unsigned team) {
  if (!crew_ground(v,team) || seat_occupant(v,0)!=0) return 0;
  ULONGLONG now=GetTickCount64();
  SeatGrace *s=seat_state(v,now);
  if (!s->vacant_at) s->vacant_at=now;
  if (s->human_at && s->vacant_at-s->human_at<12000 &&
      now-s->vacant_at<repair_delay_ms) return 1;
  if (now-s->vacant_at >= repair_delay_ms+1200 || !seat_engine_ready()) return 0;
  const unsigned roster = spot_int(repair_mod+0xbadc18);
  if (roster>255) return 0;
  for (unsigned i=1; i<v->count; ++i) {
    Addr p=seat_occupant(v,i);
    if (!p || p==UINTPTR_MAX) continue;
    for (unsigned j=0; j<roster; ++j)
      if (spot_ptr(repair_mod+0xbb1c00+8*j)==p) return 1;
  }
  return 0;
}

typedef BYTE (*NativeSeatEnter)(Addr,Addr,unsigned);

static BYTE promote_to_driver(const CrewSnapshot *v, Addr player, ULONGLONG now,
                              NativeSeatEnter enter) {
  unsigned seat=spot_int(player+0x1d30), team=spot_int(player+0x1c34);
  if (!seat || seat>=v->count || !crew_ground(v,team) ||
      seat_occupant(v,seat)!=player || spot_ptr(player+0x1d38)!=v->entity) return 0;
  SeatGrace *s=seat_state(v,now);
  if (seat_occupant(v,0)!=0) { s->vacant_at=0; return 0; }
  if (!s->vacant_at) s->vacant_at=now;
  if (now-s->vacant_at < repair_delay_ms || now < s->retry_at || !enter) return 0;
  s->retry_at=now+600;
  BYTE ok=enter(player,v->entity,0);
  if (!ok || spot_int(player+0x1d30)!=0 || spot_ptr(player+0x1d38)!=v->entity ||
      seat_occupant(v,0)!=player) return 0;
  repair_metric(R2_PROMOTE);
  return 1;
}

static BYTE repair_promote(unsigned bot, const CrewSnapshot *v, Addr player) {
  ((void (*)(unsigned,const CrewSnapshot *))(repair_mod+0xeb1f0))(bot,v);
  if (!spot_int(player+0x1d30)) return 0;
  NativeSeatEnter enter=seat_engine_ready() ? (NativeSeatEnter)(spot_game+0xd461d0) : NULL;
  return promote_to_driver(v,player,GetTickCount64(),enter);
}

static void repair_takeover_count(unsigned confirmed, unsigned vehicle_class) {
  if (confirmed && vehicle_class==2) repair_metric(R2_TAKEOVER);
}

typedef struct {
  Addr world,key;
  SpotVec sample, obstruction;
  ULONGLONG sample_at, until, last;
  unsigned attempt;
  float turn;
} VehicleRecovery;
static VehicleRecovery vehicle_recovery[256];

static uint64_t drive_pair(float throttle, float steer) {
  uint64_t data;
  const float pair[]={throttle,steer};
  memcpy(&data,pair,sizeof(data));
  return data;
}

static uint64_t repair_drive(BYTE *r, unsigned bot, float throttle, float steer) {
  if (bot>=256) return drive_pair(throttle,steer);
  Addr world=spot_ptr(repair_mod+0xbadbe8), vehicle=spot_ptr((Addr)r);
  if (!world || !vehicle) return drive_pair(throttle,steer);
  ULONGLONG now=GetTickCount64();
  VehicleRecovery *s=vehicle_recovery+bot;
  if (s->world!=world || s->key!=vehicle)
    *s=(VehicleRecovery){.world=world,.key=vehicle};
  SpotVec pos;
  float speed;
  memcpy(&pos,r+0x30,sizeof(pos));
  memcpy(&speed,r+0xc3c,sizeof(speed));
  int routes;
  memcpy(&routes,r+0xc54,sizeof(routes));
  /* Native combat, arrival, crew delivery and no route are not wall stalls. */
  if (r[0xea2] || r[0xc97] || r[0xdc4] || routes<=0) {
    s->sample_at=s->until=0;
    return drive_pair(throttle,steer);
  }
  if (s->until) {
    if (now<s->until) return drive_pair(-0.9f,s->turn);
    s->until=s->sample_at=0;
    uint64_t retry=spot_ptr(repair_mod+MOD_TICK)+1, zero=0;
    ((void (*)(unsigned))(repair_mod+0x110a80))(bot);
    memcpy(r+0xc54,&zero,8);
    memcpy(r+0xc68,&retry,8);
    r[0xd88]=0;
    return drive_pair(0,0);
  }
  if (!(throttle>=0.1f && speed<0.5f && isfinite(pos.x) && isfinite(pos.z))) {
    s->sample_at=0;
    return drive_pair(throttle,steer);
  }
  if (!s->sample_at || now-s->sample_at>2500 || distance_xz2(pos,s->sample)>0.64f) {
    s->sample_at=now;
    s->sample=pos;
  }
  if (now-s->sample_at<2000) return drive_pair(throttle,steer);
  if (now-s->last>15000 || distance_xz2(pos,s->obstruction)>16.0f) s->attempt=0;
  if (s->attempt>=2) return drive_pair(throttle,steer);
  s->turn=s->attempt ? -s->turn : (steer>=0 ? -0.85f : 0.85f);
  s->obstruction=pos;
  s->last=now;
  s->until=now+1800;
  ++s->attempt;
  repair_metric(R2_UNSTUCK);
  return drive_pair(-0.9f,s->turn);
}

typedef struct {
  uint32_t team;
  BYTE valid, non_base, pad[2];
  float front_distance;
  uint32_t nearby,pending,recent;
} OpsPoint;
_Static_assert(sizeof(OpsPoint)==24,"native spawn row stride");

static bool repair_breakthrough(void) {
  return spot_int(repair_mod+0x7edff8)==2;
}

static float ops_point_score(const OpsPoint *p) {
  return 1.5f*p->front_distance + fminf(0.6f*(float)p->nearby,24.0f) +
         fminf(3.0f*(float)p->pending,30.0f);
}

static int repair_spawn(const OpsPoint *points, const Addr *entities, unsigned n, int selected) {
  if (selected<0 || (unsigned)selected>=n || n>128 || points[selected].team!=1 ||
      !repair_breakthrough()) return selected;
  const OpsPoint *base=points+selected;
  int best=selected;
  float best_score=ops_point_score(base);
  for (unsigned i=0;i<n;++i) {
    const OpsPoint *p=points+i;
    if (!entities[i] || !p->valid || p->team!=base->team || p->non_base!=base->non_base ||
        (p->non_base && p->recent!=base->recent) ||
        !(p->front_distance>=0 && p->front_distance+5.0f<base->front_distance)) continue;
    float score=ops_point_score(p);
    if (score<best_score) { best=(int)i; best_score=score; }
  }
  if (best!=selected) repair_metric(R2_SPAWN);
  return best;
}

static void repair_repush(unsigned bot, unsigned native_try, const SpotVec *pos, unsigned kind) {
  static struct { Addr world, soldier; SpotVec pos; ULONGLONG hit, retry; } stuck[256];
  if (bot<256 && kind==2 && native_try && repair_breakthrough()) {
    Addr world=spot_ptr(repair_mod+0xbadbe8);
    Addr player=spot_ptr(repair_mod+0xbb1c00+8*bot);
    Addr soldier=player ? spot_ptr(player+0x1d18) : 0;
    ULONGLONG now=GetTickCount64();
    if (world && soldier) {
      if (stuck[bot].world==world && stuck[bot].soldier==soldier &&
          now>=stuck[bot].retry && now-stuck[bot].hit<12000 &&
          distance_xz2(*pos,stuck[bot].pos)<9.0f &&
          spot_int(repair_mod+0x6267c0+0x38*bot+8)<48) {
        native_try=0;               /* native path releases the corridor binding */
        stuck[bot].retry=now+12000;
        repair_metric(R2_REPUSH);
      }
      stuck[bot].world=world;
      stuck[bot].soldier=soldier;
      stuck[bot].hit=now;
      stuck[bot].pos=*pos;
    }
  }
  ((void (*)(unsigned,unsigned))(repair_mod+0x110c20))(bot,native_try);
}

#define R2_DECL(s) extern const BYTE r2_##s[], r2_##s##_end[], r2_##s##_slots[]
R2_DECL(promote); R2_DECL(wait_crew); R2_DECL(takeover);
R2_DECL(unstick); R2_DECL(spawn); R2_DECL(repush);
#define R2_VENEER(s) r2_##s,r2_##s##_end,r2_##s##_slots
static struct {
  unsigned rva,len,feature;
  const char *expect;
  const BYTE *code,*end,*slots;
  Addr fn;
  unsigned continuation[3];
  BYTE applied[12];
} repair_hooks[] = {
 {0x85181,5,1,"\xe8\x6a\x60\x06\x00",R2_VENEER(promote),(Addr)repair_promote,{0x85186,0x85548},{0}},
 {0x6cd40,6,1,"\x8b\x15\xd2\x0e\xb4\x00",R2_VENEER(wait_crew),(Addr)repair_wait_crew,{0xbadc18,0x6cd46,0x6cc5b},{0}},
 {0x6d208,5,1,"\xe8\xd3\x85\x05\x00",R2_VENEER(takeover),(Addr)repair_takeover_count,{0xc57e0,0x6d20d},{0}},
 {0x96002,12,2,"\x44\x0f\x2e\xfb\x7a\x06\x0f\x84\xd7\x00\x00\x00",R2_VENEER(unstick),(Addr)repair_drive,{0x9600e,0x960e5},{0}},
 {0x128c52,8,4,"\x85\xf6\x0f\x88\x84\x01\x00\x00",R2_VENEER(spawn),(Addr)repair_spawn,{0x128c5a,0x128dde},{0}},
 {0xe939a,5,4,"\xe8\x81\x78\x02\x00",R2_VENEER(repush),(Addr)repair_repush,{0xe939f},{0}},
};
#define R2_NHOOK (sizeof(repair_hooks)/sizeof(*repair_hooks))
static unsigned repair_mask;

static bool repair_install(Addr mod, unsigned mask) {
  for (unsigned i=0;i<R2_NHOOK;++i) if (repair_hooks[i].feature & mask)
    if (!spot_bytes(mod+repair_hooks[i].rva,repair_hooks[i].expect,repair_hooks[i].len)) {
      plog("v35_hooks EXPECT failed rva=0x%X",repair_hooks[i].rva);
      return false;
    }
  SYSTEM_INFO si;
  GetSystemInfo(&si);
  BYTE *relay=spot_relay(mod);
  if (!relay) return false;
  unsigned pages=0;
  unsigned n=0;
  for (unsigned i=0;i<R2_NHOOK;++i) if (repair_hooks[i].feature & mask) {
    const BYTE *code=repair_hooks[i].code;
    BYTE *dst=relay+256*i;
    size_t size=repair_hooks[i].end-code;
    size_t index=repair_hooks[i].slots-code;
    if (size>256 || index>size || (size-index)%8 || size-index>32) goto failed;
    memcpy(dst,code,size);
    Addr slots[4]={repair_hooks[i].fn};
    for (unsigned j=1;j<(size-index)/8;++j)
      slots[j]=mod+repair_hooks[i].continuation[j-1];
    memcpy(dst+index,slots,size-index);
    BYTE *at=(BYTE *)mod+repair_hooks[i].rva;
    BYTE *patch=repair_hooks[i].applied;
    memset(patch,0x90,repair_hooks[i].len);
    patch[0]=0xe9;
    int32_t disp=(int32_t)((Addr)dst-(Addr)(at+5));
    memcpy(patch+1,&disp,sizeof(disp));
    Addr addr=(Addr)at, page_mask=~((Addr)si.dwPageSize-1);
    if (!allow_page(g_patch_pages,&pages,(BYTE *)(addr&page_mask),si.dwPageSize) ||
        !allow_page(g_patch_pages,&pages,(BYTE *)((addr+repair_hooks[i].len-1)&page_mask),si.dwPageSize))
      goto failed;
    ++n;
  }
  DWORD old;
  if (!VirtualProtect(relay,si.dwPageSize,PAGE_EXECUTE_READ,&old) ||
      !FlushInstructionCache(GetCurrentProcess(),relay,si.dwPageSize)) goto failed;
  repair_mod=mod;
  repair_mask=mask;
  for (unsigned i=0;i<R2_NHOOK;++i) if (repair_hooks[i].feature & mask) {
    BYTE *at=(BYTE *)mod+repair_hooks[i].rva;
    memcpy(at,repair_hooks[i].applied,repair_hooks[i].len);
    FlushInstructionCache(GetCurrentProcess(),at,repair_hooks[i].len);
  }
  restore_pages(g_patch_pages,pages,si.dwPageSize);
  plog("v35_hooks installed=%u mask=%u",n,mask);
  return true;
failed:
  restore_pages(g_patch_pages,pages,si.dwPageSize);
  VirtualFree(relay,0,MEM_RELEASE);
  return false;
}

static void repair_watchdog(void) {
  unsigned n=0,ok=0;
  for (unsigned i=0;i<R2_NHOOK;++i) if (repair_hooks[i].feature & repair_mask) {
    ++n;
    ok+=spot_bytes(repair_mod+repair_hooks[i].rva,repair_hooks[i].applied,repair_hooks[i].len);
  }
  if (n) plog("v35_hooks watchdog intact=%u total=%u%s",ok,n,
              ok==n ? "" : " REVERTED detected; live code left untouched");
}

static DWORD WINAPI watchdog(LPVOID param) {
  HMODULE m = (HMODULE)param;
  for (int round = 0; round < 30; round++) {
    Sleep(500);
    for (int i = 0; i < g_npatch; i++) {
      PATCH *p = &g_patches[i];
      if (p->applied == 1 || p->applied == 2) {
        unsigned char data[MAXLEN];
        int ok = read_exact((BYTE *)m + p->rva, data, p->len);
        for (int k = 0; ok && k < p->len; ++k)
          if (p->hasrepl[k] && data[k] != p->repl[k]) ok = 0;
        if (!ok) {
          plog("patch 0x%X: REVERTED detected; live code left untouched", p->rva);
          p->applied = 0;
        }
      }
    }
  }
  int ok = 0, fail = 0;
  for (int i = 0; i < g_npatch; i++) {
    if (g_patches[i].applied) ok++; else fail++;
  }
  spot_watchdog();
  vehicle_watchdog();
  repair_watchdog();
  plog("watchdog end: applied=%d failed=%d total=%d", ok, fail, g_npatch);
  if (repair_mask) {
    /* The existing worker only reads state and writes counters after the byte watchdog. */
    Sleep(15000);
    for (;;) {
      if (spot_ptr(repair_mod+0xbadbe8)) repair_summary();
      Sleep(30000);
    }
  }
  return 0;
}

static void configure_grenade_timing(void) {
  UINT pct = GetPrivateProfileIntW(L"grenades", L"base_cooldown_pct", 55, g_tweakpath);
  UINT ms = GetPrivateProfileIntW(L"grenades", L"dense_contact_ms", 220, g_tweakpath);
  if (pct < 25 || pct > 200) { plog("grenades: invalid base_cooldown_pct, using 55"); pct = 55; }
  if (ms < 100 || ms > 1500) { plog("grenades: invalid dense_contact_ms, using 220"); ms = 220; }
  DWORD ticks = (450 * pct + 50) / 100;
  float seconds = ms / 1000.0f;
  for (int i = 0; i < g_npatch; i++) {
    PATCH *p = g_patches + i;
    if (p->rva == 0x11d6b3 && p->len == 6 && !memcmp(p->repl, "\x48\x05\xf8\0\0\0", 6))
      memcpy(p->repl + 2, &ticks, sizeof(ticks));
    if (p->rva == 0x227eb0 && p->len == 4 && !memcmp(p->repl, "\xae\x47\x61\x3e", 4))
      memcpy(p->repl, &seconds, sizeof(seconds));
  }
}

static bool apply_patches_and_spot(HMODULE m, DWORD image_size) {
  if (!load_patches()) {
    plog("patch table not applied");
    return false;
  }
  configure_grenade_timing();
  repair_takeover=GetPrivateProfileIntW(L"vehicles",L"enable_driver_takeover",1,g_tweakpath)==1;
  repair_unstuck=GetPrivateProfileIntW(L"vehicles",L"enable_vehicle_unstuck",1,g_tweakpath)==1;
  repair_ops=GetPrivateProfileIntW(L"operations",L"enable_ops_frontline_fix",1,g_tweakpath)==1;
  repair_delay_ms=GetPrivateProfileIntW(L"vehicles",L"driver_takeover_delay_ms",2500,g_tweakpath);
  if (repair_delay_ms<1500 || repair_delay_ms>7000) repair_delay_ms=2500;
  if (!repair_takeover) {
    for (int i=0;i<g_npatch;++i) {
      PATCH *p=g_patches+i;
      if ((p->rva==0x966f0 && p->len==7) || (p->rva==0x96733 && p->len==6))
        memcpy(p->repl,p->expect,p->len);
    }
  }
  for (int i = 0; i < g_npatch; ++i) {
    if (!patch_preflight(m, image_size, g_patches + i)) {
      plog("preflight failed; nothing written");
      return false;
    }
  }
  if (!patch_commit(m)) return false;
  plog("patch summary: ok=%d fail=0 skipped=0", g_npatch);
  spot_install(m);
  vehicle_install(m);
  unsigned features=(repair_takeover ? 1u : 0u) | (repair_unstuck ? 2u : 0u) | (repair_ops ? 4u : 0u);
  if (features && !repair_install((Addr)m,features)) plog("v35_hooks disabled: EXPECT or relay failed");
  return true;
}

static DWORD WINAPI deferred_patch_worker(LPVOID param) {
  HMODULE m = (HMODULE)param;
  IMAGE_NT_HEADERS64 nt;
  if (!mapped_pe(m, &nt)) {
    plog("patch table not applied: invalid loaded BF1BOT image");
    return 0;
  }
  bool ready = false;
  for (int i = 0; i < 400; ++i) {
    if (module_ready(m, nt.OptionalHeader.SizeOfImage)) {
      ready = true;
      break;
    }
    Sleep(25);
  }
  plog("module=%p unpack_ready=%d", (void *)m, ready ? 1 : 0);
  if (!ready) {
    plog("patch table not applied");
    return 0;
  }
  if (!apply_patches_and_spot(m, nt.OptionalHeader.SizeOfImage)) return 0;
  return watchdog(m);
}

static void do_patch_work(HMODULE m) {
  if (!m) return;
  IMAGE_NT_HEADERS64 nt;
  if (!mapped_pe(m, &nt)) {
    plog("patch table not applied: invalid loaded BF1BOT image");
    return;
  }
  if (module_ready(m, nt.OptionalHeader.SizeOfImage)) {
    plog("module=%p unpack_ready=1", (void *)m);
    if (!apply_patches_and_spot(m, nt.OptionalHeader.SizeOfImage)) return;
    HANDLE t = CreateThread(NULL, 0, watchdog, m, 0, NULL);
    if (t) CloseHandle(t);
    else plog("watchdog start failed (win32=%lu)", GetLastError());
  } else {
    plog("module=%p unpack_ready=0; waiting asynchronously", (void *)m);
    HANDLE t = CreateThread(NULL, 0, deferred_patch_worker, m, 0, NULL);
    if (t) CloseHandle(t);
    else plog("deferred patch worker start failed (win32=%lu)", GetLastError());
  }
}

static bool init_paths(void) {
  DWORD n = GetModuleFileNameW(g_self, g_selfpath, PATH_CAP);
  WCHAR *slash = n && n < PATH_CAP ? wcsrchr(g_selfpath, L'\\') : NULL;
  if (!slash) return false;
  size_t len = (size_t)(slash - g_selfpath) + 1;
  if (len + sizeof(L"bf1bot_patches.txt") / sizeof(WCHAR) > PATH_CAP) return false;
  memcpy(g_modpath, g_selfpath, len * sizeof(WCHAR));
  memcpy(g_patchpath, g_selfpath, len * sizeof(WCHAR));
  memcpy(g_spotpath, g_selfpath, len * sizeof(WCHAR));
  memcpy(g_logpath, g_selfpath, len * sizeof(WCHAR));
  wcscpy(g_modpath + len, L"bf1bot.dll");
  wcscpy(g_patchpath + len, L"bf1bot_patches.txt");
  wcscpy(g_spotpath + len, L"bf1bot_spot.ini");
  memcpy(g_tweakpath, g_selfpath, len * sizeof(WCHAR));
  wcscpy(g_tweakpath + len, L"bf1bot_tweaks.ini");
  wcscpy(g_logpath + len, L"bf1bot_patch.log");

  DWORD exe_n = GetModuleFileNameW(NULL, g_exepath, PATH_CAP);
  if (!exe_n || exe_n >= PATH_CAP) g_exepath[0] = 0;

  DWORD t = GetTempPathW(PATH_CAP, g_temp_log);
  if (t && t < PATH_CAP - 48) {
    if (g_temp_log[t - 1] != L'\\') {
      g_temp_log[t++] = L'\\';
      g_temp_log[t] = 0;
    }
    swprintf(g_temp_log + t, 48, L"BF1BOT-%lu-patch.log", GetCurrentProcessId());
  } else {
    g_temp_log[0] = 0;
  }
  return true;
}

static bool file_read_at(HANDLE f, LONG offset, void *out, DWORD length) {
  DWORD got = 0;
  return SetFilePointer(f, offset, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER &&
    ReadFile(f, out, length, &got, NULL) && got == length;
}

static bool same_file(HANDLE modfile) {
  HANDLE self = CreateFileW(g_selfpath, FILE_READ_ATTRIBUTES,
                            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                            NULL, OPEN_EXISTING, 0, NULL);
  if (self == INVALID_HANDLE_VALUE) return false;
  BY_HANDLE_FILE_INFORMATION a, b;
  bool same = GetFileInformationByHandle(self, &a) && GetFileInformationByHandle(modfile, &b)
    && a.dwVolumeSerialNumber == b.dwVolumeSerialNumber
    && a.nFileIndexHigh == b.nFileIndexHigh
    && a.nFileIndexLow == b.nFileIndexLow;
  CloseHandle(self);
  return same;
}

static bool plausible_mod(HANDLE f) {
  IMAGE_DOS_HEADER dos;
  IMAGE_NT_HEADERS64 nt;
  return file_read_at(f, 0, &dos, sizeof(dos)) && dos.e_magic == IMAGE_DOS_SIGNATURE &&
    dos.e_lfanew >= (LONG)sizeof(dos) && dos.e_lfanew <= 0x10000 &&
    file_read_at(f, dos.e_lfanew, &nt, sizeof(nt)) &&
    nt.Signature == IMAGE_NT_SIGNATURE && nt.FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
    (nt.FileHeader.Characteristics & IMAGE_FILE_DLL) &&
    nt.OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
    nt.OptionalHeader.SizeOfImage > 0xeca368;
}

static LONG WINAPI warn_unhandled_filter(EXCEPTION_POINTERS *ep) {
  if (InterlockedCompareExchange(&g_warn_pending, 0, 0)) {
    DWORD code = ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionCode : 0;
    PVOID addr = ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionAddress : NULL;
    plog("fatal host exception 0x%08lX at %p while warning dialog active; holding exit until dismissed",
         (unsigned long)code, addr);
    if (g_warn_event) WaitForSingleObject(g_warn_event, 60000);
    ExitProcess(1);
  }
  if (g_prev_uef) return g_prev_uef(ep);
  return EXCEPTION_CONTINUE_SEARCH;
}

static DWORD WINAPI show_warning(LPVOID param) {
  (void)param;
  HMODULE u32 = GetModuleHandleW(L"user32.dll");
  if (!u32) u32 = LoadLibraryW(L"user32.dll");
  if (u32) {
    PFN_MessageBoxW mb = (PFN_MessageBoxW)GetProcAddress(u32, "MessageBoxW");
    if (mb) {
      mb(NULL, g_warn_msg, L"BF1BOT", MB_OK | MB_ICONWARNING | MB_SETFOREGROUND | MB_TOPMOST);
    } else {
      plog("warning dialog unavailable: MessageBoxW missing (win32=%lu)", GetLastError());
    }
  } else {
    plog("warning dialog unavailable: user32.dll load failed (win32=%lu)", GetLastError());
  }
  InterlockedExchange(&g_warn_pending, 0);
  if (g_warn_event) SetEvent(g_warn_event);
  return 0;
}

static void warn_user(const WCHAR *message) {
  size_t cap = sizeof(g_warn_msg) / sizeof(g_warn_msg[0]);
  wcsncpy(g_warn_msg, message, cap - 1);
  g_warn_msg[cap - 1] = 0;

  if (!g_warn_event) g_warn_event = CreateEventW(NULL, TRUE, FALSE, NULL);
  else ResetEvent(g_warn_event);

  InterlockedExchange(&g_warn_pending, 1);
  g_prev_uef = SetUnhandledExceptionFilter(warn_unhandled_filter);

  HANDLE t = CreateThread(NULL, 0, show_warning, NULL, 0, NULL);
  if (t) {
    CloseHandle(t);
  } else {
    plog("warning dialog unavailable (win32=%lu)", GetLastError());
    InterlockedExchange(&g_warn_pending, 0);
    if (g_warn_event) SetEvent(g_warn_event);
    SetUnhandledExceptionFilter(g_prev_uef);
  }
}

static void init_mod(void) {
  if (InterlockedCompareExchange(&g_mod_started, 1, 0)) return;
  if (!init_paths()) {
    OutputDebugStringW(L"BF1BOT: proxy path unavailable; System32 passthrough");
    return;
  }
  plog("=== dinput8 proxy attach (v3.4.2) ===");

  HMODULE pinned = NULL;
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                          (const WCHAR *)g_self, &pinned)) {
    plog("cannot pin proxy; System32 passthrough (win32=%lu)", GetLastError());
    return;
  }

  HANDLE f = CreateFileW(g_modpath, GENERIC_READ,
                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  if (f == INVALID_HANDLE_VALUE) {
    DWORD err = GetLastError();
    if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) {
      plog("bf1bot.dll missing beside dinput8.dll; System32 passthrough (win32=%lu)", err);
      warn_user(L"未找到原版 bf1bot.dll。请先将原版约 7.5 MB 的 dinput8.dll 改名为 bf1bot.dll 后再启动。\n本次已使用系统 DirectInput。");
    } else {
      plog("bf1bot.dll cannot be opened; System32 passthrough (win32=%lu)", err);
      warn_user(L"无法读取游戏目录中的 bf1bot.dll。请检查文件权限或安全软件拦截。\n本次已使用系统 DirectInput。");
    }
    return;
  }

  bool same = same_file(f);
  bool plausible = !same && plausible_mod(f);
  CloseHandle(f);

  if (!plausible) {
    plog("bf1bot.dll rejected before loading: %s; System32 passthrough",
         same ? "same file as dinput8.dll (self-reference)"
              : "not a BF1BOT x64 image (possible renamed proxy)");
    warn_user(L"bf1bot.dll 不是原版模组，可能误放了补丁代理。请用原版约 7.5 MB 的 DLL 替换 bf1bot.dll。\n本次已使用系统 DirectInput。");
    return;
  }

  HMODULE m = LoadLibraryW(g_modpath);
  DWORD err = m ? 0 : GetLastError();
  plog("LoadLibraryW(adjacent bf1bot.dll) -> %p win32=%lu", (void *)m, err);
  if (!m || m == g_self) {
    plog("offline mod unavailable; System32 passthrough");
    return;
  }

  spot_game = (Addr)GetModuleHandleW(NULL);
  do_patch_work(m);
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved) {
  (void)reserved;
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(hinst);
    g_self = (HMODULE)hinst;
    init_mod();
  }
  return TRUE;
}

static BOOL CALLBACK init_real(PINIT_ONCE once, PVOID arg, PVOID *context) {
  (void)once; (void)arg; (void)context;
  WCHAR path[MAX_PATH];
  UINT n = GetSystemDirectoryW(path, MAX_PATH);
  if (!n || n + sizeof(L"\\dinput8.dll") / sizeof(WCHAR) > MAX_PATH) return FALSE;
  if (path[n - 1] == L'\\') --n;
  wcscpy(path + n, L"\\dinput8.dll");
  g_real = LoadLibraryW(path);
  if (g_real == g_self) g_real = NULL;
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
  PFN_DllCanUnloadNow f = (PFN_DllCanUnloadNow)GetProcAddress(r, "DllCanUnloadNow");
  return f ? f() : S_FALSE;
}
HRESULT WINAPI DllGetClassObject(const IID *rclsid, const IID *riid, LPVOID *ppv) {
  HMODULE r = real_dinput8();
  if (!r) return E_FAIL;
  PFN_DllGetClassObject f = (PFN_DllGetClassObject)GetProcAddress(r, "DllGetClassObject");
  return f ? f(rclsid, riid, ppv) : E_FAIL;
}
HRESULT WINAPI DllRegisterServer(void) {
  HMODULE r = real_dinput8();
  if (!r) return E_FAIL;
  PFN_DllRegisterServer f = (PFN_DllRegisterServer)GetProcAddress(r, "DllRegisterServer");
  return f ? f() : E_FAIL;
}
HRESULT WINAPI DllUnregisterServer(void) {
  HMODULE r = real_dinput8();
  if (!r) return E_FAIL;
  PFN_DllUnregisterServer f = (PFN_DllUnregisterServer)GetProcAddress(r, "DllUnregisterServer");
  return f ? f() : E_FAIL;
}
