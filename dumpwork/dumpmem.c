
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *g_markers[] = {
  "native_vehicle_census",
  "bots_equipment_unavailable",
  "infantry_accuracy_motion",
  "adapter_ready",
  "offline3779779",
  "jsc_evaluate",
  NULL
};

static unsigned char *read_all(HANDLE h, unsigned long long base, SIZE_T size, SIZE_T *got) {
  unsigned char *buf = (unsigned char*)malloc(size);
  if (!buf) { *got = 0; return NULL; }
  SIZE_T done = 0;
  while (done < size) {
    SIZE_T chunk = size - done;
    if (chunk > 0x1000000) chunk = 0x1000000;
    SIZE_T rd = 0;
    if (!ReadProcessMemory(h, (LPCVOID)(base + done), buf + done, chunk, &rd)) {
      if (rd == 0) break;
    }
    done += rd;
    if (rd < chunk) break;
  }
  *got = done;
  return buf;
}

static int contains_marker(const unsigned char *buf, SIZE_T len, const char *marker, long *where, int *utf16) {
  size_t ml = strlen(marker);
  if (len < ml + 2) return 0;
  if (utf16) *utf16 = 0;
  for (SIZE_T i = 0; i + ml <= len; i++) {
    if (buf[i] == (unsigned char)marker[0] && memcmp(buf + i, marker, ml) == 0) {
      *where = (long)i; if (utf16) *utf16 = 0; return 1;
    }
  }
  for (SIZE_T i = 0; i + ml * 2 <= len; i += 1) {
    if (buf[i] == (unsigned char)marker[0] && buf[i+1] == 0) {
      size_t k;
      for (k = 1; k < ml; k++) { if (buf[i + k*2] != (unsigned char)marker[k] || buf[i + k*2 + 1] != 0) break; }
      if (k == ml) { *where = (long)i; if (utf16) *utf16 = 1; return 1; }
    }
  }
  return 0;
}

static void dump_bytes(const char *dir, const char *tag, unsigned long long base, const unsigned char *data, SIZE_T len) {
  char path[MAX_PATH * 2];
  sprintf(path, "%s\\%s_%016llX.bin", dir, tag, base);
  FILE *f = fopen(path, "wb");
  if (!f) { printf("  !! cannot write %s\n", path); return; }
  fwrite(data, 1, len, f);
  fclose(f);
  printf("  dumped %s (%llu bytes)\n", path, (unsigned long long)len);
}

int list_modules(DWORD pid, unsigned long long *bases, unsigned long long *sizes, char names[][260], int max) {
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
  int n = 0;
  if (snap == INVALID_HANDLE_VALUE) return 0;
  MODULEENTRY32 me; me.dwSize = sizeof(me);
  if (Module32First(snap, &me)) {
    do {
      if (n < max) {
        bases[n] = (unsigned long long)me.modBaseAddr;
        sizes[n] = (unsigned long long)me.modBaseSize;
        strncpy(names[n], me.szModule, 259); names[n][259] = 0;
        n++;
      }
    } while (Module32Next(snap, &me));
  }
  CloseHandle(snap);
  return n;
}

int main(int argc, char **argv) {
  if (argc < 2) { printf("usage: dumpmem <pid> [outdir]\n"); return 1; }
  DWORD pid = (DWORD)atoi(argv[1]);
  const char *dir = (argc >= 3) ? argv[2] : ".";
  HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
  if (!h) { printf("OpenProcess failed: %lu\n", GetLastError()); return 2; }

  static unsigned long long mb[512], ms[512];
  static char mn[512][260];
  int nm = list_modules(pid, mb, ms, mn, 512);
  printf("modules=%d\n", nm);
  for (int i = 0; i < nm; i++) printf("  MOD %-40s base=%016llX size=%llX\n", mn[i], mb[i], ms[i]);

  /* dump interesting modules fully (unpacked image in memory) */
  for (int i = 0; i < nm; i++) {
    if (_stricmp(mn[i], "dinput8.dll") == 0 || _stricmp(mn[i], "2042LSX.dll") == 0 || _stricmp(mn[i], "preloader_l.dll") == 0) {
      SIZE_T got = 0;
      unsigned char *b = read_all(h, mb[i], (SIZE_T)ms[i], &got);
      if (b && got) { dump_bytes(dir, mn[i], mb[i], b, got); }
      if (b) free(b);
    }
  }

  unsigned long long addr = 0;
  MEMORY_BASIC_INFORMATION mbi;
  int dumped = 0;
  unsigned long long scanned = 0;
  while (VirtualQueryEx(h, (LPCVOID)addr, &mbi, sizeof(mbi)) == sizeof(mbi)) {
    unsigned long long next = (unsigned long long)mbi.BaseAddress + mbi.RegionSize;
    if (mbi.State == MEM_COMMIT && mbi.RegionSize > 0 &&
        mbi.Protect != PAGE_NOACCESS && mbi.Protect != PAGE_GUARD &&
        !(mbi.Protect & PAGE_GUARD)) {
      SIZE_T got = 0;
      unsigned char *b = read_all(h, (unsigned long long)mbi.BaseAddress, mbi.RegionSize, &got);
      if (b && got > 64) {
        scanned += got;
        for (int m = 0; g_markers[m]; m++) {
          long where = 0; int u16 = 0;
          if (contains_marker(b, got, g_markers[m], &where, &u16)) {
            printf("HIT marker=%s pid=%lu region=%016llX+%llX off=%ld utf16=%d protect=%lX type=%lX\n",
                   g_markers[m], pid, (unsigned long long)mbi.BaseAddress, (unsigned long long)got, where, u16, mbi.Protect, mbi.Type);
            char tag[128];
            sprintf(tag, "%s_p%lu_r%llX", g_markers[m], (unsigned long)pid, (unsigned long long)mbi.BaseAddress);
            SIZE_T limit = got > (32u << 20) ? (SIZE_T)(32u << 20) : got;
            dump_bytes(dir, tag, (unsigned long long)mbi.BaseAddress, b, limit);
            dumped++;
            break;
          }
        }
      }
      if (b) free(b);
    }
    if (next <= addr) break;
    addr = next;
    if (addr > 0x7FFFFFFF0000ULL) break;
  }
  printf("scanned=%lluMB dumps=%d\n", scanned >> 20, dumped);
  CloseHandle(h);
  return 0;
}
