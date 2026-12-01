
#include <windows.h>
#include <stdio.h>
int main(int argc, char **argv) {
  if (argc < 3) { printf("usage: host3 <dinput8.dll> <outdir>\n"); return 2; }
  HMODULE m = LoadLibraryA(argv[1]);
  printf("proxy=%p err=%lu\n", (void*)m, GetLastError()); fflush(stdout);
  HMODULE bot = GetModuleHandleA("bf1bot.dll");
  printf("bf1bot=%p\n", (void*)bot); fflush(stdout);
  Sleep(2000);
  if (!bot) { printf("no mod dll\n"); return 1; }
  char p[MAX_PATH];
  sprintf(p, "%s\\text.bin", argv[2]);
  FILE *f = fopen(p, "wb");
  fwrite((char*)bot + 0x1000, 1, 0x22625C, f); fclose(f);
  sprintf(p, "%s\\scratch.bin", argv[2]);
  f = fopen(p, "wb");
  fwrite((char*)bot + 0x71CC000, 1, 64, f); fclose(f);
  printf("dumped to %s\n", argv[2]); fflush(stdout);
  Sleep(16000); /* let the 30 x 500 ms watchdog finish */
  return 0;
}
