
#include <windows.h>
#include <stdio.h>
#include <string.h>

static int dump_region(const char *path, unsigned char *p, SIZE_T n) {
  FILE *f = fopen(path, "wb");
  if (!f) return 0;
  fwrite(p, 1, n, f);
  fclose(f);
  return 1;
}

int main(int argc, char **argv) {
  const char *dll = (argc >= 2) ? argv[1] : "bf1bot.dll";
  const char *outdir = (argc >= 3) ? argv[2] : ".";
  printf("probe pid=%lu\n", GetCurrentProcessId()); fflush(stdout);
  DWORD t0 = GetTickCount();
  HMODULE m = LoadLibraryA(dll);
  DWORD t1 = GetTickCount();
  printf("LoadLibrary -> %p err=%lu elapsed=%lu ms\n", (void*)m, GetLastError(), t1 - t0); fflush(stdout);
  if (!m) return 1;
  unsigned char *base = (unsigned char*)m;
  char path[MAX_PATH];
  sprintf(path, "%s\\probe_text_imm.bin", outdir);
  dump_region(path, base + 0x1000, 0x22625C);
  printf("dumped %s\n", path); fflush(stdout);
  Sleep(3000);
  sprintf(path, "%s\\probe_text_3s.bin", outdir);
  dump_region(path, base + 0x1000, 0x22625C);
  printf("dumped %s\n", path); fflush(stdout);
  printf("marker sub_18011CB90 @+%llx: ", (unsigned long long)((unsigned char*)base + 0x11CB90 - base));
  for (int i = 0; i < 16; i++) printf("%02X ", (unsigned char)(base + 0x11CB90)[i]);
  printf("\n"); fflush(stdout);
  Sleep(5000);
  return 0;
}
