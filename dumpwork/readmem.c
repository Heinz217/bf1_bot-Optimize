#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv) {
  if (argc < 4) { printf("usage: readmem <pid> <addr-hex> <size-hex>\n"); return 1; }
  DWORD pid = (DWORD)atoi(argv[1]);
  unsigned long long a = _strtoui64(argv[2], NULL, 16);
  SIZE_T n = (SIZE_T)_strtoui64(argv[3], NULL, 16);
  HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
  if (!h) { printf("open failed %lu\n", GetLastError()); return 2; }
  unsigned char *b = (unsigned char *)malloc(n);
  SIZE_T rd = 0;
  if (!ReadProcessMemory(h, (LPCVOID)a, b, n, &rd) || !rd) { printf("read failed %lu\n", GetLastError()); return 3; }
  /* print printable runs */
  SIZE_T i = 0;
  while (i < rd) {
    SIZE_T j = i; char s[512]; SIZE_T k = 0;
    while (j < rd && b[j] >= 32 && b[j] < 127) { if (k < 511) s[k++] = (char)b[j]; j++; }
    if (k >= 4) { s[k] = 0; printf("%016llX  %s\n", a + (unsigned long long)i, s); }
    i = (j == i) ? i + 1 : j;
  }
  CloseHandle(h);
  free(b);
  return 0;
}
