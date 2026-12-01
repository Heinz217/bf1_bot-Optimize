
#include <windows.h>
#include <stdio.h>
int main(int argc, char **argv) {
  const char *dll = (argc >= 2) ? argv[1] : "dinput8.dll";
  printf("host pid=%lu loading %s\n", GetCurrentProcessId(), dll); fflush(stdout);
  HMODULE m = LoadLibraryA(dll);
  printf("LoadLibrary -> %p err=%lu\n", (void*)m, GetLastError()); fflush(stdout);
  Sleep(120000);
  return 0;
}
