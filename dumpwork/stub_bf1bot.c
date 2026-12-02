/* Host-only synthetic BF1BOT image, never shipped or loaded by the game. */
#include <windows.h>
#include <string.h>
#include "stub_bf1bot_sites.h"

/* Inflates SizeOfImage past plausible_mod's 0xECA368 threshold and gives every
   patch/hook RVA a committed, writable landing pad inside our own image. */
static volatile unsigned char bf1_pad[0xF00000];

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
  (void)reserved;
  if (reason == DLL_PROCESS_ATTACH) {
    BYTE *base = (BYTE *)self;
    bf1_pad[0] = 1;
    bf1_pad[sizeof(bf1_pad) - 1] = 1;
    for (unsigned i = 0; i < kSiteCount; ++i) {
      BYTE *at = base + kSites[i].rva;
      DWORD old = 0;
      if (!VirtualProtect(at, kSites[i].len, PAGE_EXECUTE_READWRITE, &old)) continue;
      memcpy(at, kSites[i].bytes, kSites[i].len);
      VirtualProtect(at, kSites[i].len, old, &old);
    }
  }
  return TRUE;
}
