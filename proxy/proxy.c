// dinput8.dll proxy loader + byte patcher for BF1BOT mod
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    strncpy(p->why, why, sizeof(p->why) - 1);
    g_npatch++;
  }
  fclose(f);
  plog("patches: loaded %d entries from %s", g_npatch, g_patchpath);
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
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(hinst);
    InitializeCriticalSection(&g_logcs);
    init_paths((HMODULE)hinst);
    plog("=== dinput8 proxy attach (build 2) ===");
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
  PFN_DirectInput8Create f = (PFN_DirectInput8Create)GetProcAddress(r, "DirectInput8Create");
  if (!f) return E_FAIL;
  return f(hinst, dwVersion, riidltf, ppvOut, punkOuter);
}
void *WINAPI GetdfDIJoystick(void) {
  HMODULE r = real_dinput8();
  if (!r) return NULL;
  PFN_GetdfDIJoystick f = (PFN_GetdfDIJoystick)GetProcAddress(r, "GetdfDIJoystick");
  return f ? f() : NULL;
}
HRESULT WINAPI DllCanUnloadNow(void) {
  HMODULE r = real_dinput8();
  if (!r) return S_FALSE;
  HRESULT (WINAPI *f)(void) = (HRESULT (WINAPI *)(void))GetProcAddress(r, "DllCanUnloadNow");
  return f ? f() : S_FALSE;
}
HRESULT WINAPI DllGetClassObject(const IID *rclsid, const IID *riid, LPVOID *ppv) {
  HMODULE r = real_dinput8();
  if (!r) return E_FAIL;
  HRESULT (WINAPI *f)(const IID *, const IID *, LPVOID *) =
      (HRESULT (WINAPI *)(const IID *, const IID *, LPVOID *))GetProcAddress(r, "DllGetClassObject");
  return f ? f(rclsid, riid, ppv) : E_FAIL;
}
HRESULT WINAPI DllRegisterServer(void) {
  HMODULE r = real_dinput8();
  if (!r) return E_FAIL;
  HRESULT (WINAPI *f)(void) = (HRESULT (WINAPI *)(void))GetProcAddress(r, "DllRegisterServer");
  return f ? f() : E_FAIL;
}
HRESULT WINAPI DllUnregisterServer(void) {
  HMODULE r = real_dinput8();
  if (!r) return E_FAIL;
  HRESULT (WINAPI *f)(void) = (HRESULT (WINAPI *)(void))GetProcAddress(r, "DllUnregisterServer");
  return f ? f() : E_FAIL;
}
