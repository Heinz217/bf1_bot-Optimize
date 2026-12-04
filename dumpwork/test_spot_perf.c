/* Host-only stress harness: 10,000 spot triggers over 100 bots. Includes proxy.c. */
#include <windows.h>
static unsigned long long rpm_calls;
static BOOL WINAPI counted_read(HANDLE process,LPCVOID address,LPVOID data,SIZE_T size,SIZE_T *got) {
  ++rpm_calls;
  return ReadProcessMemory(process,address,data,size,got);
}
#define ReadProcessMemory counted_read
#include "../proxy/proxy.c"
#include <assert.h>
#include <stdio.h>

#define NBOTS 100
#define NACT (1 + NBOTS + NBOTS)
#define NITERS 10000

static unsigned char *actors, *soldiers, *hpv;
static unsigned char context_blk[0x80], manager_blk[0x300];
static unsigned char comp[0x130], data_blk[0xd0], collection[24];
static Addr roster[NACT];
static SpotVec origin = {0, 0, 0}, dest = {24, 0, 0};
static int native_ok = 1;
static unsigned mock_native_calls = 0;
static unsigned scan_age, scan_gate=1;
static DWORD WINAPI count_relays(LPVOID arg) {
  enum PerfKind kind=(enum PerfKind)(uintptr_t)arg;
  for (unsigned i=0;i<50000;++i) perf_exit(spot_enter(),kind);
  return 0;
}

static void test_concurrent_counters(void) {
  HANDLE threads[6];
  HookPerf all={0};
  perf_drain();
  for (unsigned i=0;i<6;++i) {
    threads[i]=CreateThread(NULL,0,count_relays,(LPVOID)(uintptr_t)(i%PERF_KINDS),0,NULL);
    assert(threads[i]);
  }
  DWORD state;
  do {
    state=WaitForMultipleObjects(6,threads,TRUE,1);
    assert(state==WAIT_TIMEOUT || state==WAIT_OBJECT_0);
    HookPerf part=perf_drain();
    for (unsigned k=0;k<PERF_KINDS;++k) {
      all.calls[k]+=part.calls[k]; all.ticks[k]+=part.ticks[k];
    }
  } while (state==WAIT_TIMEOUT);
  for (unsigned i=0;i<6;++i) CloseHandle(threads[i]);
  for (unsigned k=0;k<PERF_KINDS;++k) assert(all.calls[k]==100000 && all.ticks[k]>0);
}
static Addr comp_target;

static void *region(size_t n) { void *p = VirtualAlloc(NULL, n, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); assert(p); return p; }
static void wptr(Addr a, Addr v) { memcpy((void *)a, &v, sizeof(v)); }
static void wint(Addr a, unsigned v) { memcpy((void *)a, &v, sizeof(v)); }
static void wfloat(Addr a, float v) { memcpy((void *)a, &v, sizeof(v)); }
static void jumpto(Addr a, Addr p) {
  memcpy((void *)a, "\xff\x25\x00\x00\x00\x00", 6);
  wptr(a + 6, p);
  FlushInstructionCache(GetCurrentProcess(), (void *)a, 14);
}
static Addr AP(unsigned i) { return (Addr)actors + (Addr)i * 0x1d80; }
static Addr SP(unsigned i) { return (Addr)soldiers + (Addr)i * 0x240; }
static Addr HPB(unsigned i) { return (Addr)hpv + (Addr)i * 0x38; }

static Addr mock_find(Addr target, Addr type) { return (type == spot_game + SPOT_TYPEINFO && target == comp_target) ? (Addr)comp : 0; }
static void mock_spot(Addr c, Addr player) {
  (void)player;
  ++mock_native_calls;
  if (!native_ok) return;                 /* silent native rejection */
  wfloat(c + 0x70, 6.0f);
  wint(c + 0x74, 1);
}
static uintptr_t mock_scan(Addr p, unsigned idx, const SpotVec *a, const SpotVec *b, float head) {
  (void)p; (void)a; (void)b; (void)head;
  Addr r = spot_mod + MOD_COMBAT + 504u * idx;
  wptr(r, AP(1 + NBOTS + (idx - 1) % NBOTS));      /* enemy player for this bot */
  wptr(r + 8, SP(NBOTS + (idx - 1) % NBOTS));      /* enemy body */
  wptr(r + 0x50, spot_ptr(spot_mod + MOD_TICK)-scan_age);
  wint(r + 0x5c, scan_gate);
  memcpy((void *)(r + 384), &dest, sizeof(dest));
  return 0x1122334455667788ull;
}
static bool mock_ray(const SpotVec *a, const SpotVec *b, Addr self, Addr target, float tol) {
  (void)a; (void)b; (void)self; (void)target; (void)tol;
  return true;
}
static unsigned char mock_cached(Addr s, const SpotVec *a, const SpotVec *b, Addr self, Addr target, Addr arg, float tol) {
  (void)s; (void)arg;
  return mock_ray(a, b, self, target, tol);
}

static void init_comp(Addr body) {
  comp_target = body;
  memset(comp, 0, sizeof(comp));
  wptr((Addr)comp, spot_game + SPOT_COMPONENT_VT);
  wptr((Addr)comp + 8, (Addr)collection);
  wptr((Addr)comp + 0x10, (Addr)data_blk);
  wptr((Addr)comp + 0x78, (Addr)comp + 0x98);
  wptr((Addr)comp + 0x80, (Addr)comp + 0x98);
}
static void reset_state(void) {
  memset(spot_bot_until, 0, sizeof(spot_bot_until));
  memset(spot_recent, 0, sizeof(spot_recent));
  memset(spot_priority_until, 0, sizeof(spot_priority_until));
  memset(spot_idx_until, 0, sizeof(spot_idx_until));
  spot_last_native = 0; spot_rate_sec = 0; spot_rate_count = 0; spot_mount_at = 0;
}
static void reset_counters(void) {
  perf_drain();
  InterlockedExchange(&spot_native, 0);
  InterlockedExchange(&spot_fail_cd, 0);
  mock_native_calls = 0;
}
static LONG64 now_qpc(void) { LARGE_INTEGER c; QueryPerformanceCounter(&c); return c.QuadPart; }
static double us_since(LONG64 t0) {
  LARGE_INTEGER f; QueryPerformanceFrequency(&f);
  return (double)(now_qpc() - t0) * 1000000.0 / (double)f.QuadPart;
}

static uintptr_t empty_scan(Addr player,unsigned idx,const SpotVec *a,const SpotVec *b,float head) {
  (void)player; (void)idx; (void)a; (void)b; (void)head;
  return 77;
}
static Addr read_fixture_ptr(Addr p) { return *(Addr *)p; }
static int compare_us(const void *a,const void *b) {
  double first=*(const double *)a, second=*(const double *)b;
  return (first>second)-(first<second);
}
static void crowd_times(const char *name,double *times,size_t count) {
  qsort(times,count,sizeof(*times),compare_us);
  printf("100 agents %s: intervals=%zu median_us=%.2f p99_us=%.2f rpm_per_interval=%.2f\n",
         name,count,times[count/2],times[count*99/100],(double)rpm_calls/count);
}
static void run_crowd(const char *rva_image) {
  enum { SAMPLES=1000 };
  double times[SAMPLES];
  p1_mod=spot_mod;
  /* All benchmark players are live fixture allocations. With the unpacked
     image supplied, use the same range-checked reader as the game. */
  if (rva_image) {
    FILE *image=fopen(rva_image,"rb");
    assert(image && !fseek(image,0x413e0,SEEK_SET));
    assert(fread((void *)(p1_mod+0x413e0),1,0x75,image)==0x75);
    fclose(image);
    assert(FlushInstructionCache(GetCurrentProcess(),(void *)(p1_mod+0x413e0),0x75));
  } else {
    jumpto(p1_mod+0x413e0,(Addr)read_fixture_ptr);
  }
  jumpto(spot_mod+MOD_SCAN,(Addr)empty_scan);
  uintptr_t (*volatile observe)(Addr,unsigned,const SpotVec *,const SpotVec *,float)=spot_after_scan;
  int (*volatile candidate)(Addr,unsigned,Addr)=supply_candidate;
  rpm_calls=0;
  for(unsigned frame=0;frame<SAMPLES;frame++) {
    wptr(spot_mod+MOD_TICK,frame+1);
    LONG64 start=now_qpc();
    for(unsigned i=1;i<=NBOTS;i++) assert(observe(AP(i),i,&origin,&origin,0)==77);
    times[frame]=us_since(start);
  }
  crowd_times("stock scan with no visible target",times,SAMPLES);
  assert(!mock_native_calls);
  BYTE task[0x478]={0};
  wptr((Addr)task+8,AP(0)); wptr((Addr)task+0x10,SP(0)); wint((Addr)task+0x18,2);
  wptr((Addr)task+0x30,100); wptr(spot_mod+MOD_TICK,101);
  supply_assignment[0]=(Addr)task;
  rpm_calls=0;
  for(unsigned frame=0;frame<SAMPLES;frame++) {
    LONG64 start=now_qpc();
    for(unsigned i=1;i<NBOTS;i++) assert(candidate(AP(i),2,SP(i))==0);
    assert(candidate(AP(0),2,SP(0))==-1);
    times[frame]=us_since(start);
  }
  crowd_times("eligible close-range supply candidates",times,SAMPLES);
  supply_assignment[0]=0;
}

int main(int argc, char **argv) {
  test_concurrent_counters();
  wcscpy(g_logpath, L"spot-perf.log");
  spot_game = (Addr)region(0x4000000);
  spot_mod = (Addr)region(0xf00000);
  assert(spot_game && spot_mod);
  actors = (unsigned char *)region((size_t)NACT * 0x1d80);
  soldiers = (unsigned char *)region((size_t)2 * NBOTS * 0x240);
  hpv = (unsigned char *)region((size_t)2 * NBOTS * 0x38);
  assert(actors && soldiers && hpv);

  spot_engine = 1;
  spot_enabled = 1;
  wptr(spot_game + GAME_CONTEXT, (Addr)context_blk);
  wptr(spot_game + SERVER_WORLD, 0x10000);
  wptr((Addr)context_blk + 104, (Addr)manager_blk);
  wint((Addr)manager_blk + 16, NACT);
  wptr((Addr)manager_blk + 0x2c0, (Addr)roster);
  wptr(spot_mod + MOD_LOCAL_ID, 0xcdef);
  wfloat((Addr)data_blk + 0x84, 6.0f);
  wptr(spot_game + SOLDIER_VT + 0x118, spot_game + FIND_COMPONENT);
  wptr(spot_mod + MOD_TICK, 500);

  for (unsigned i = 0; i < NACT; ++i) {
    roster[i] = AP(i);
    wptr(AP(i) + 0, spot_game + PLAYER_VT);
    wint(AP(i) + 0x1d08, i);
    wint(AP(i) + 0x1c34, i <= NBOTS ? 1 : 2);
  }
  wptr(AP(0) + 0x38, 0xcdef);
  for (unsigned i = 1; i <= NBOTS; ++i) {
    wptr(AP(i) + 0x38, UINT64_C(0x4246314400000000) + i);
    wptr(AP(i) + 0x1d18, SP(i - 1));
    wptr(AP(i) + 0x1d58, SP(i - 1));
  }
  for (unsigned i = 0; i < 2 * NBOTS; ++i) {
    wptr(SP(i), spot_game + SOLDIER_VT);
    wptr(SP(i) + 0x210, HPB(i));
    wptr(HPB(i), spot_game + SOLDIER_HP_VT);
    wfloat(HPB(i) + 0x20, 100.0f);
    wptr(SP(i) + 0x38, (Addr)collection);
  }
  for (unsigned j = 0; j < NBOTS; ++j) wptr(AP(1 + NBOTS + j) + 0x1d18, SP(NBOTS + j));

  jumpto(spot_mod + MOD_SCAN, (Addr)mock_scan);
  jumpto(spot_mod + MOD_RAY, (Addr)mock_ray);
  jumpto(spot_mod + MOD_CACHED_RAY, (Addr)mock_cached);
  jumpto(spot_game + FIND_COMPONENT, (Addr)mock_find);
  jumpto(spot_game + ACTIVE_SPOT, (Addr)mock_spot);
  if (argc>1 && !strcmp(argv[1],"--crowd")) { run_crowd(argc>2 ? argv[2] : NULL); return 0; }

  double tA, tB, tC, tD, tE;
  LONG nA, nB, nC, nD, nE, fD, thB, thE;

  /* A: full pipeline, every limiter off, one bot/target pair per call. */
  spot_max_per_sec = 0; spot_min_interval_ms = 0; spot_fail_cooldown_ms = 0; spot_mounted_interval_ms = 0;
  native_ok = 1; reset_counters();
  LONG64 q = now_qpc();
  for (unsigned i = 0; i < NITERS; ++i) {
    unsigned idx = 1 + i % NBOTS;
    reset_state();
    init_comp(SP(NBOTS + (idx - 1) % NBOTS));
    spot_after_scan(AP(idx), idx, &origin, &origin, 0.5f);
  }
  tA = us_since(q); nA = spot_native; LONG mockA = (LONG)mock_native_calls;
  LONG callsA=perf_drain().calls[PERF_SPOT];

  /* B: shipped defaults, 100-bot burst of 10,000 hook calls. */
  spot_max_per_sec = 6; spot_min_interval_ms = 150; spot_fail_cooldown_ms = 2500; spot_mounted_interval_ms = 250;
  reset_state(); reset_counters();
  q = now_qpc();
  for (unsigned i = 0; i < NITERS; ++i) {
    unsigned idx = 1 + i % NBOTS;
    init_comp(SP(NBOTS + (idx - 1) % NBOTS));
    spot_after_scan(AP(idx), idx, &origin, &origin, 0.5f);
  }
  tB = us_since(q); nB = spot_native; thB = perf_drain().throttled;

  /* C: failure storm with the historical behaviour (no fail cooldown, no budget). */
  spot_max_per_sec = 0; spot_min_interval_ms = 0; spot_fail_cooldown_ms = 0; spot_mounted_interval_ms = 0;
  native_ok = 0; reset_state(); reset_counters();
  q = now_qpc();
  for (unsigned i = 0; i < NITERS; ++i) {
    unsigned idx = 1 + i % NBOTS;
    init_comp(SP(NBOTS + (idx - 1) % NBOTS));
    spot_after_scan(AP(idx), idx, &origin, &origin, 0.5f);
  }
  tC = us_since(q); nC = spot_native;

  /* D: same failure storm with spot_fail_cooldown_ms=2500. */
  spot_fail_cooldown_ms = 2500; reset_state(); reset_counters();
  q = now_qpc();
  for (unsigned i = 0; i < NITERS; ++i) {
    unsigned idx = 1 + i % NBOTS;
    init_comp(SP(NBOTS + (idx - 1) % NBOTS));
    spot_after_scan(AP(idx), idx, &origin, &origin, 0.5f);
  }
  tD = us_since(q); nD = spot_native; fD = spot_fail_cd;

  /* E: mounted ray burst with spot_mounted_interval_ms=250. */
  spot_max_per_sec = 6; spot_min_interval_ms = 150; spot_fail_cooldown_ms = 2500; spot_mounted_interval_ms = 250;
  native_ok = 1; reset_state(); reset_counters();
  q = now_qpc();
  for (unsigned i = 0; i < NITERS; ++i) {
    dest.x = 24;
    spot_after_ray(&origin, &dest, (Addr)AP(1), SP(0), 2.5f);
  }
  tE = us_since(q); nE = spot_native; HookPerf phaseE=perf_drain(); thE = phaseE.throttled;

  printf("phase A full pipeline, limiters off: native=%ld calls=%ld us=%.0f (%.2f us/call)\n", nA, callsA, tA, tA / NITERS);
  printf("phase B shipped defaults, 100 bots:   native=%ld throttled=%ld us=%.0f (%.2f us/call)\n", nB, thB, tB, tB / NITERS);
  printf("phase C failure storm, old behaviour: native=%ld us=%.0f (%.2f us/call)\n", nC, tC, tC / NITERS);
  printf("phase D failure storm, fail_cd=2500:  native=%ld fail_cd=%ld us=%.0f (%.2f us/call)\n", nD, fD, tD, tD / NITERS);
  printf("phase E ray burst, mount_ms=250:      native=%ld throttled=%ld us=%.0f (%.2f us/call)\n", nE, thE, tE, tE / NITERS);
  printf("mock native calls=%u  spot_calls=%ld  spot_native=%ld\n", mock_native_calls, phaseE.calls[PERF_SPOT], spot_native);

  assert(nA == NITERS && mockA == NITERS);
  assert(nB <= 6 && thB >= NITERS - 6);
  assert(nC == NITERS);
  assert(nD == NBOTS && fD == NBOTS);
  assert(tB < tA && tD < tC);
  assert(nE == 0 && thE >= NITERS - 4);

  /* The engine player slot is independent from the mod's zero-based bot
     index. Exercise a current, negative, and stale native combat row. */
  native_ok=1; reset_state(); reset_counters();
  init_comp(SP(NBOTS));
  scan_age=1;
  assert(spot_after_scan(AP(2),1,&origin,&origin,0)==UINT64_C(0x1122334455667788));
  scan_age=0; scan_gate=0;
  spot_after_scan(AP(2),1,&origin,&origin,0);
  assert(!mock_native_calls);
  scan_gate=1;
  spot_after_scan(AP(2),1,&origin,&origin,0);
  assert(mock_native_calls==1 && spot_bot_until[2] && spot_idx_until[1] && !spot_idx_until[2]);
  unsigned slot, bot_index;
  assert(spot_bot_valid(AP(2),SP(1),&slot,&bot_index) && slot==2 && bot_index==1);

  /* seat_engine_ready cache: needs a real MEM_IMAGE module for spot_executable(). */
  HMODULE stub = argc > 1 ? LoadLibraryA(argv[1]) : NULL;
  if (stub) {
    static const BYTE expected[] = {0x48,0x8b,0xc4,0x41,0x56,0x48,0x83,0xec,0x70,
                                    0x48,0xc7,0x40,0xa8,0xfe,0xff,0xff,0xff};
    spot_game = (Addr)stub;
    repair_mod = spot_mod;
    wptr(spot_mod + 0xeca360, spot_game);
    Addr probe = spot_game + 0xd461d0;
    DWORD old = 0;
    assert(VirtualProtect((void *)probe, 0x1000, PAGE_EXECUTE_READWRITE, &old));
    memcpy((void *)probe, expected, sizeof(expected));
    assert(seat_engine_ready());
    memset((void *)probe, 0xCC, sizeof(expected));   /* a re-probe would now fail */
    assert(seat_engine_ready());
    puts("seat_engine_ready cache OK (signature corrupted after first probe, still ready)");
  } else {
    puts("seat_engine_ready cache SKIPPED (no stub image)");
  }
  /* perf_stats must reach bf1bot_patch.log in the requested one-line format. */
  spot_flush();
  FILE *lf = _wfopen(g_logpath, L"rb");
  assert(lf);
  char lbuf[1024] = {0};
  size_t got = fread(lbuf, 1, sizeof(lbuf) - 1, lf);
  fclose(lf);
  assert(got > 0 && strstr(lbuf, "perf_stats spot_calls=") && strstr(lbuf, "spot_native=") &&
         strstr(lbuf, "spot_fail_cd=") && strstr(lbuf, "spot_throttled=") && strstr(lbuf, "spot_us="));
  printf("log line: %.160s\n", strstr(lbuf, "perf_stats"));
  puts("STRESS OK");
  return 0;
}
