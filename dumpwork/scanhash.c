/* scan the live process for EBX property hashes and dump context. */
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static const unsigned g_hashes[] = {
  0xcf04cd4b, /* SpawnDelay */
  0x8587f8d5, /* InitialSpawnDelay */
  0x28ca501c, /* RespawnDelay */
  0x72b51622, /* AltDeployTime */
  0x87a73ddb, /* DeployTime */
  0x0
};

int main(int argc, char **argv) {
  if (argc < 2) { printf("usage: scanhash <pid>\n"); return 1; }
  DWORD pid = (DWORD)atoi(argv[1]);
  HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
  if (!h) { printf("OpenProcess failed: %lu\n", GetLastError()); return 2; }
  unsigned long long addr = 0;
  MEMORY_BASIC_INFORMATION mbi;
  unsigned char *buf = (unsigned char *)malloc(0x1000000);
  unsigned long long total = 0, hits = 0;
  while (VirtualQueryEx(h, (LPCVOID)addr, &mbi, sizeof(mbi)) == sizeof(mbi)) {
    unsigned long long next = (unsigned long long)mbi.BaseAddress + mbi.RegionSize;
    if (mbi.State == MEM_COMMIT && (mbi.Protect & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE)) &&
        !(mbi.Protect & PAGE_GUARD) && mbi.Type == MEM_PRIVATE) {
      unsigned long long pos = 0;
      while (pos < mbi.RegionSize) {
        SIZE_T chunk = (SIZE_T)((mbi.RegionSize - pos) > 0x1000000 ? 0x1000000 : (mbi.RegionSize - pos));
        SIZE_T rd = 0;
        if (ReadProcessMemory(h, (LPCVOID)((unsigned long long)mbi.BaseAddress + pos), buf, chunk, &rd) && rd) {
          total += rd;
          for (SIZE_T i = 0; i + 4 <= rd; i += 4) {
            unsigned v = *(unsigned *)(buf + i);
            for (int k = 0; g_hashes[k]; k++) {
              if (v == g_hashes[k]) {
                unsigned long long at = (unsigned long long)mbi.BaseAddress + pos + i;
                printf("HASH %08X at %016llX :", g_hashes[k], at);
                SIZE_T from = i >= 32 ? i - 32 : 0;
                SIZE_T to = (i + 64 < rd) ? i + 64 : rd;
                for (SIZE_T j = from; j < to; j += 4) {
                  unsigned w = *(unsigned *)(buf + j);
                  float f; memcpy(&f, &w, 4);
                  printf(" %s%08X(%.3f)", j == i ? "*" : "", w, (f == f && f > -1000 && f < 10000) ? f : 0.0f);
                }
                printf("\n");
                hits++;
              }
            }
          }
          pos += rd;
        } else break;
      }
    }
    if (next <= addr) break;
    addr = next;
    if (addr > 0x7FFFFFFF0000ULL) break;
  }
  printf("scanned %.1f MB, hits=%llu\n", total / 1048576.0, hits);
  CloseHandle(h);
  return 0;
}
