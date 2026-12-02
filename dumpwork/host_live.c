/* Host-only loader probe: loads the proxy and waits for the 15 s byte watchdog. */
#include <windows.h>
#include <stdio.h>
int main(int argc, char **argv) {
  if (argc < 2) { printf("usage: host_live <dinput8.dll>\n"); return 2; }
  HMODULE m = LoadLibraryA(argv[1]);
  printf("proxy=%p err=%lu\n", (void *)m, GetLastError());
  fflush(stdout);
  if (!m) return 1;
  Sleep(18000);
  return 0;
}
