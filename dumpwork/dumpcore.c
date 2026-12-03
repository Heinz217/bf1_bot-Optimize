/* dump a running BF1OFFLINE.exe image plus the local-server assembly. */
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { unsigned long long base, size; } Mod;

static int find_module(DWORD pid, const char *want, Mod *out) {
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
  if (snap == INVALID_HANDLE_VALUE) return 0;
  MODULEENTRY32 me; me.dwSize = sizeof(me);
  int found = 0;
  if (Module32First(snap, &me)) do {
    if (_stricmp(me.szModule, want) == 0) {
      out->base = (unsigned long long)me.modBaseAddr;
      out->size = (unsigned long long)me.modBaseSize;
      found = 1;
      break;
    }
  } while (Module32Next(snap, &me));
  CloseHandle(snap);
  return found;
}

static int dump_region(HANDLE h, const char *dir, const char *tag,
                       unsigned long long base, unsigned long long size) {
  char path[MAX_PATH * 2];
  sprintf(path, "%s\\%s.bin", dir, tag);
  FILE *f = fopen(path, "wb");
  if (!f) { printf("cannot open %s\n", path); return 0; }
  unsigned char *buf = (unsigned char *)malloc(0x1000000);
  if (!buf) { fclose(f); return 0; }
  unsigned long long done = 0;
  while (done < size) {
    SIZE_T chunk = (SIZE_T)((size - done) > 0x1000000 ? 0x1000000 : (size - done));
    SIZE_T rd = 0;
    if (!ReadProcessMemory(h, (LPCVOID)(base + done), buf, chunk, &rd)) {
      memset(buf, 0, chunk);
      rd = chunk;
    }
    fwrite(buf, 1, rd, f);
    done += rd;
  }
  free(buf);
  fclose(f);
  printf("dumped %-24s base=%016llX size=%llu -> %s\n", tag, base, size, path);
  return 1;
}

int main(int argc, char **argv) {
  if (argc < 3) { printf("usage: dumpcore <pid> <outdir>\n"); return 1; }
  DWORD pid = (DWORD)atoi(argv[1]);
  const char *dir = argv[2];
  HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
  if (!h) { printf("OpenProcess failed: %lu\n", GetLastError()); return 2; }
  Mod m;
  if (find_module(pid, "BF1OFFLINE.exe", &m))
    dump_region(h, dir, "BF1OFFLINE", m.base, m.size);
  else
    printf("BF1OFFLINE.exe not found in pid %lu\n", (unsigned long)pid);
  if (find_module(pid, "2042LSX.dll", &m))
    dump_region(h, dir, "LSX2042", m.base, m.size);
  CloseHandle(h);
  return 0;
}
