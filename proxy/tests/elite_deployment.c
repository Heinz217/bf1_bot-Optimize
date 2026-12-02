/* gcc -O2 -Iproxy proxy/tests/elite_deployment.c proxy/repair.S -o elite.exe
   elite.exe path/to/unpacked-rva-image.bin
   Native f63c0 parses the faction graph, runs both candidate passes, submits
   the kit and weapon messages and verifies the server rows. Only external
   engine services, the class planner and ancillary services are substituted. */
#include "proxy.c"
#include <assert.h>

#define AT(T, p, n) (*(T *)((BYTE *)(p) + (n)))

typedef struct {
  unsigned pad, count;
  Addr items[16];
} TestList;

static BYTE person[0x5000], context[0x48], kit[2][0x70], nodes[32][0x50], assets[4][0x20];
static TestList classes = {.count = 9}, visuals[2], appearances[2], slots[2], candidates[2];
static Addr current_kit, appearance, server[12];
static bool refuse_all, recurse;
static Addr ordinary_seed;
static unsigned builds, submits, blocked_checks, selector_calls;

static enum { ACCEPT, BLOCK, IGNORE_SUBMISSION, WRONG_APPEARANCE } behavior;

/* Enter the original caller at CALL f63c0. The two bounded exits are reached
   only after its cached-ready store and branch on AL. */
Addr deploy_frame_entry;
BYTE deploy_ready;
extern BYTE run_deploy_frame(Addr, unsigned, Addr), deploy_success(void), deploy_failure(void);
__asm__(".text\n"
        "run_deploy_frame: pushq %r14\n subq $32,%rsp\n leaq deploy_ready(%rip),%r14\n jmp "
        "*deploy_frame_entry(%rip)\n"
        "deploy_success: movl $1,%eax\n jmp 1f\n deploy_failure: xorl %eax,%eax\n"
        "1: addq $32,%rsp\n popq %r14\n ret\n");

static void replace(Addr at, void *fn) {
  assert(VirtualAlloc((void *)(at & ~(Addr)4095), 4096, MEM_COMMIT, PAGE_EXECUTE_READWRITE));
  memcpy((void *)at, "\xff\x25\0\0\0\0", 6);
  memcpy((void *)(at + 6), &fn, 8);
}

static Addr readptr(Addr a) {
  return *(Addr *)a;
}

static unsigned read32(Addr a) {
  return *(unsigned *)a;
}

static BYTE read8(Addr a) {
  return *(BYTE *)a;
}

static unsigned zero(void) {
  return 0;
}

static Addr empty_specializations(Addr out) {
  memset((void *)out, 0, 48);
  return out;
}

static unsigned plan(void) {
  ++selector_calls;
  return 0;
}

static BYTE disallowed(Addr ctx, Addr player, Addr asset, unsigned slot) {
  (void)ctx;
  assert(player == (Addr)person && !slot);
  ++blocked_checks;
  return refuse_all || (behavior == BLOCK && asset == (Addr)assets[1]);
}

static void dispatch(Addr player, Addr message) {
  assert(player == (Addr)person);
  unsigned hash = AT(unsigned, message, 0xc);
  if (hash == 0xf7531939) {
    ++builds;
    current_kit = AT(Addr, message, 0x48);
    bool elite = current_kit == (Addr)kit[1];
    assert(elite || current_kit == (Addr)kit[0]);
    appearance = appearances[elite && behavior != WRONG_APPEARANCE].items[0];
    server[1] = elite ? 0 : ordinary_seed;
    if (recurse) {
      recurse = false;
      assert(!elite_build(player, 0, (Addr)context));
    }
    return;
  }
  assert(hash == 0x0d246688 && !AT(unsigned, message, 0x48));
  ++submits;
  if (current_kit != (Addr)kit[1] || behavior != IGNORE_SUBMISSION)
    server[1] = AT(Addr, message, 0x50);
}

static void setup_graph(void) {
  AT(Addr, context, 0x30) = (Addr)nodes[0];
  AT(Addr, nodes[0], 0x20) = (Addr)nodes[1];
  AT(Addr, nodes[1], 8) = (Addr)nodes[2];
  AT(Addr, nodes[2], 0x18) = (Addr)nodes[3];
  AT(Addr, nodes[3], 0x18) = (Addr)nodes[4];
  AT(Addr, nodes[3], 0x28) = (Addr)classes.items;
  classes.items[0] = (Addr)kit[0];
  classes.items[8] = (Addr)kit[1];
  for (unsigned i = 0; i < 2; i++) {
    unsigned n = 5 + i * 5;
    AT(Addr, kit[i], 0x30) = (Addr)nodes[n];
    AT(Addr, nodes[n], 0x10) = (Addr)visuals[i].items;
    visuals[i].count = 1;
    visuals[i].items[0] = (Addr)nodes[n + 1];
    AT(Addr, nodes[n + 1], 0x20) = (Addr)appearances[i].items;
    appearances[i].count = 1;
    appearances[i].items[0] = (Addr)assets[2 + i];
    AT(Addr, kit[i], 0x50) = (Addr)nodes[n + 2];
    AT(Addr, nodes[n + 2], 0x10) = (Addr)slots[i].items;
    slots[i].count = 1;
    slots[i].items[0] = (Addr)nodes[n + 3];
    AT(Addr, nodes[n + 3], 0x20) = (Addr)candidates[i].items;
    candidates[i].count = 1;
    candidates[i].items[0] = (Addr)assets[i];
  }
  AT(Addr, kit[1], 0x10) = (Addr) "Gameplay/Kits/GERSentry";
  AT(Addr, assets[0], 0x10) = (Addr) "Gameplay/Weapons/Standard/U_Ordinary";
  AT(Addr, assets[1], 0x10) = (Addr) "Gameplay/Weapons/FieldKits/ArmoredLMG/U_MaximMG0815";
  AT(Addr, person, 0) = spot_game + PLAYER_VT;
  AT(Addr, person, 0x38) = UINT64_C(0x4246314400000001);
  AT(unsigned, person, 0x1c34) = 1;
  AT(Addr, person, 0x2008) = (Addr)&appearance;
  AT(Addr, person, 0x2010) = (Addr)(&appearance + 1);
  AT(Addr, person, 0x2740) = (Addr)server;
  AT(Addr, person, 0x2748) = (Addr)(server + 12);
  AT(Addr, repair_mod, 0xbadbe8) = (Addr)context;
  AT(Addr, repair_mod, 0xbb1c00) = (Addr)person;
}

static void setup_module(const char *file) {
  repair_mod = p1_mod =
      (Addr)VirtualAlloc(NULL, 0xf00000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
  spot_game = (Addr)VirtualAlloc(NULL, 0x7000000, MEM_RESERVE, PAGE_NOACCESS);
  assert(repair_mod && spot_game);
  FILE *f = fopen(file, "rb");
  assert(f && fread((void *)repair_mod, 1, 0x300000, f) == 0x300000);
  fclose(f);
  AT(Addr, repair_mod, 0xeca360) = spot_game;
  unsigned offsets[] = {0x3497f10, 0x34a7998, 0x34aa138};
  for (unsigned i = 0; i < 3; i++) {
    Addr a = spot_game + offsets[i];
    assert(VirtualAlloc((void *)(a & ~(Addr)4095), 4096, MEM_COMMIT, PAGE_READWRITE));
    *(unsigned *)a = 0x2000;
  }
#define STUB(r, fn) replace(repair_mod + (r), (void *)(fn))
  deploy_frame_entry = repair_mod + 0x136014;
  STUB(0x1fe000, deploy_failure);
  STUB(0x1fe020, deploy_success);
  AT(BYTE, repair_mod, 0x136027) = 0xe9;
  AT(int, repair_mod, 0x136028) = 0x1fe000 - 0x13602c;
  AT(BYTE, repair_mod, 0x136033) = 0xe9;
  AT(int, repair_mod, 0x136034) = 0x1fe020 - 0x136038;
  STUB(0x413e0, readptr);
  STUB(0x40dd0, read32);
  STUB(0x40bd0, read8);
  STUB(0x40c50, read8);
  STUB(0x7c710, plan);
  STUB(0xb5eb0, zero);
  STUB(0xe3750, zero);
  STUB(0x7bd60, empty_specializations);
  STUB(0x148420, zero);
  STUB(0xf8cb0, zero);
  STUB(0x148770, zero);
  STUB(0xb5b30, zero);
  STUB(0xc57e0, zero);
  STUB(0x21ec00, memset);
  STUB(0x21e560, memcpy);
  STUB(0x19c068, strstr);
  replace(spot_game + 0x6364cf0, zero);
  replace(spot_game + 0x635c8b0, dispatch);
  replace(spot_game + 0x157ee00, disallowed);
  AT(BYTE, repair_mod, 0x151160) = 0xc3; /* __security_check_cookie preserves return value. */
  assert(gameplay_install(repair_mod, 4, loadout_hooks, LOADOUT_NHOOK, "frame_elite"));
}

static void test_elite_config(void) {
  WCHAR dir[MAX_PATH];
  assert(GetTempPathW(MAX_PATH, dir));
  assert(GetTempFileNameW(dir, L"elk", 0, g_tweakpath));
  assert(WritePrivateProfileStringW(L"elite_kits", L"enabled", L"1", g_tweakpath));
  assert(
      WritePrivateProfileStringW(L"elite_kits", L"classes", L"AntiTank, Runner ; Sentry", g_tweakpath));
  assert(elite_config() == 4 && elite_limit == 1 && elite_mask == 20 && elite_cooldown == 120000);
  assert(WritePrivateProfileStringW(L"elite_kits", L"classes", L"Flamethrower # Runner", g_tweakpath));
  assert(elite_config() == 4 && elite_mask == 2);
  assert(WritePrivateProfileStringW(L"elite_kits", L"enabled", L"0", g_tweakpath));
  assert(!elite_config() && !elite_mask);
  assert(DeleteFileW(g_tweakpath));
}

static HANDLE race_start;

static DWORD WINAPI contend(void *arg) {
  EliteAttempt *a = (EliteAttempt *)arg;
  elite_attempt = a;
  assert(WaitForSingleObject(race_start, 5000) == WAIT_OBJECT_0);
  unsigned cls = elite_choose(a->player, a->bot, (Addr)nodes[3], 0, 0);
  elite_attempt = NULL;
  return cls;
}

static void test_elite_teams(void) {
  static BYTE second[0x5000];
  memcpy(second, person, sizeof second);
  AT(Addr, second, 0x38) = UINT64_C(0x4246314400000002);
  AT(Addr, repair_mod, 0xbb1c08) = (Addr)second;
  ++AT(unsigned, repair_mod, MOD_GENERATION);
  EliteAttempt a[2] = {{.player = (Addr)person, .bot = 0}, {.player = (Addr)second, .bot = 1}};
  HANDLE h[2];
  race_start = CreateEventW(NULL, TRUE, FALSE, NULL);
  assert(race_start);
  for (unsigned i = 0; i < 2; i++) {
    h[i] = CreateThread(NULL, 0, contend, a + i, 0, NULL);
    assert(h[i]);
  }
  assert(SetEvent(race_start));
  assert(WaitForMultipleObjects(2, h, TRUE, 5000) == WAIT_OBJECT_0);
  unsigned winners = 0, loser = 0;
  for (unsigned i = 0; i < 2; i++) {
    DWORD result;
    assert(GetExitCodeThread(h[i], &result));
    if (result == 8)
      winners++;
    else {
      assert(!result);
      loser = i;
    }
    CloseHandle(h[i]);
  }
  CloseHandle(race_start);
  assert(winners == 1);
  AT(unsigned, a[loser].player, 0x1c34) = 2;
  elite_attempt = a + loser;
  assert(elite_choose(a[loser].player, a[loser].bot, (Addr)nodes[3], 0, 0) == 8);
  assert(elite_seats[0][0].player && elite_seats[1][0].player);
  unsigned winner = 1 - loser;
  AT(unsigned, a[winner].player, 0x1c34) = 2;
  a[winner].seat = NULL;
  elite_attempt = a + winner;
  assert(elite_choose(a[winner].player, a[winner].bot, (Addr)nodes[3], 0, 0) == 0);
  assert(!elite_seats[0][0].player && elite_seats[1][0].player == a[loser].player);
  AT(Addr, repair_mod, 0xbadbe8) = (Addr)second;
  assert(elite_choose(a[winner].player, a[winner].bot, (Addr)nodes[3], 0, 0) == 8);
  assert(!elite_seats[0][0].player && elite_seats[1][0].player == a[winner].player);
  elite_attempt = NULL;
}

int main(int argc, char **argv) {
  assert(argc == 2);
  setup_module(argv[1]);
  setup_graph();
  test_elite_config();
  elite_mask = 1;
  elite_limit = 1;
  elite_cooldown = 120000;
  for (unsigned test = 0; test < 4; test++) {
    ++AT(unsigned, repair_mod, MOD_GENERATION);
    builds = submits = blocked_checks = selector_calls = 0;
    behavior = test;
    recurse = true;
    assert(run_deploy_frame((Addr)person, 0, (Addr)context) && deploy_ready == 1);
    assert(builds == (test ? 2u : 1u) && selector_calls == builds);
    assert(server[1] == (Addr)assets[test ? 0 : 1] && appearance == appearances[test ? 0 : 1].items[0]);
    assert(!!elite_seats[0][0].player == (test == 0));
    assert(run_deploy_frame((Addr)person, 0, (Addr)context) && current_kit == (Addr)kit[0]);
  }
  ++AT(unsigned, repair_mod, MOD_GENERATION);
  refuse_all = true;
  assert(!run_deploy_frame((Addr)person, 0, (Addr)context) && !deploy_ready);
  /* The ordinary fallback must never accept a leftover elite primary. */
  ++AT(unsigned, repair_mod, MOD_GENERATION);
  ordinary_seed = (Addr)assets[1];
  assert(!run_deploy_frame((Addr)person, 0, (Addr)context));
  assert(elite_recovery[0].failed == 1);
  /* A second ordinary class is available. Its existing default is valid even
     when its weapon message is not resent. */
  classes.items[1] = (Addr)kit[0];
  ordinary_seed = (Addr)assets[0];
  assert(run_deploy_frame((Addr)person, 0, (Addr)context) && !elite_recovery[0].player);
  refuse_all = false;
  ordinary_seed = 0;
  test_elite_teams();
  AT(unsigned, person, 0x1c34) = 1;
  ++AT(unsigned, repair_mod, MOD_GENERATION);
  AT(Addr, person, 0x38) = 123;
  assert(run_deploy_frame((Addr)person, 0, (Addr)context) && current_kit == (Addr)kit[0]);
  puts("PASS native direct loadout: verified primary and appearance, refusal, rejected commit, wrong "
       "visual, automatic ordinary fallback, cooldown and human");
}
