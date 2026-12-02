/* Standalone Win64 tests for topology decisions and native core enumeration. */
#include "../proxy/proxy.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void base(TopoInput *in, unsigned long long mask) {
  memset(in, 0, sizeof(*in));
  in->group_count = 1;
  in->sys_mask = mask;
  in->proc_mask = mask;
}

/* 1) dual-CCD X3D: 96 MB + 32 MB -> pick the 96 MB group. */
static void case_x3d(void) {
  TopoInput in; base(&in, 0xFFFFFFFFull);
  in.l3_count = 2;
  in.l3[0].size_kb = 96 * 1024; in.l3[0].mask = 0xFFull;
  in.l3[1].size_kb = 32 * 1024; in.l3[1].mask = 0xFF00ull;
  in.core_count = 16;
  for (unsigned i = 0; i < 8; ++i) { in.cores[i].eff = 0; in.cores[i].mask = 1ull << i; }
  for (unsigned i = 0; i < 8; ++i) { in.cores[8+i].eff = 0; in.cores[8+i].mask = 1ull << (8 + i); }
  TopoDecision d = topo_decide(&in);
  printf("dbg x3d applied=%d mode=%s mask=0x%llX phys=%u lps=%u reason=%s\n",
         d.applied, d.mode, (unsigned long long)d.mask, d.phys, d.lps, d.reason);
  assert(d.applied == 1 && !strcmp(d.mode, "l3"));
  assert(d.mask == 0xFFull && d.phys == 8 && d.lps == 8);
  printf("PASS 1/6 x3d mode=%s pick=0x%llX phys=%u lps=%u\n", d.mode, (unsigned long long)d.mask, d.phys, d.lps);
}

/* 2) symmetric dual CCD (32+32 MB, uniform cores) -> do not touch. */
static void case_symmetric(void) {
  TopoInput in; base(&in, 0xFFFFFFFFull);
  in.l3_count = 2;
  in.l3[0].size_kb = 32 * 1024; in.l3[0].mask = 0xFFFFull;
  in.l3[1].size_kb = 32 * 1024; in.l3[1].mask = 0xFFFF0000ull;
  in.core_count = 16;
  for (unsigned i = 0; i < 16; ++i) { in.cores[i].eff = 0; in.cores[i].mask = 1ull << i; }
  TopoDecision d = topo_decide(&in);
  assert(d.applied == 0 && !strcmp(d.reason, "symmetric_l3"));
  printf("PASS 2/6 symmetric reason=%s applied=%d\n", d.reason, d.applied);
}

/* 3) Intel 8P+16E: auto leaves all 24 available. Force selects the P-cores. */
static void case_intel_hybrid(void) {
  TopoInput in; base(&in, 0xFFFFFFull);
  in.l3_count = 1;
  in.l3[0].size_kb = 36 * 1024; in.l3[0].mask = 0xFFFFFFull;
  in.core_count = 24;
  for (unsigned i = 0; i < 8; ++i) { in.cores[i].eff = 2; in.cores[i].mask = 1ull << i; }
  for (unsigned i = 0; i < 16; ++i) { in.cores[8+i].eff = 1; in.cores[8+i].mask = 1ull << (8 + i); }
  TopoDecision d = topo_decide(&in);
  assert(!d.applied && d.eff_tiers == 2 && !strcmp(d.reason, "hybrid_scheduler"));
  in.mode=TOPO_FORCE;
  d=topo_decide(&in);
  assert(d.applied == 1 && !strcmp(d.mode, "eff"));
  assert(d.mask == 0xFFull && d.phys == 8 && d.lps == 8 && d.eff_tiers == 2);
  printf("PASS 3/6 hybrid mode=%s pick=0x%llX phys=%u lps=%u tiers=%u\n",
         d.mode, (unsigned long long)d.mask, d.phys, d.lps, d.eff_tiers);
}

/* 4) 2P+8E thin laptop: fewer than 4 physical cores -> give up. */
static void case_too_few(void) {
  TopoInput in; base(&in, 0xFFFull);
  in.mode=TOPO_FORCE;
  in.l3_count = 1;
  in.l3[0].size_kb = 12 * 1024; in.l3[0].mask = 0xFFFull;
  in.core_count = 10;
  for (unsigned i = 0; i < 2; ++i) { in.cores[i].eff = 1; in.cores[i].mask = 1ull << i; }
  for (unsigned i = 0; i < 8; ++i) { in.cores[2+i].eff = 0; in.cores[2+i].mask = 1ull << (2 + i); }
  TopoDecision d = topo_decide(&in);
  assert(d.applied == 0 && !strcmp(d.reason, "too_few_cores"));
  printf("PASS 4/6 thin-laptop reason=%s phys=%u lps=%u applied=%d\n", d.reason, d.phys, d.lps, d.applied);
}

/* 5) affinity already restricted by the player/tool -> never override. */
static void case_restricted(void) {
  TopoInput in; base(&in, 0xFFFFFFFFull);
  in.proc_mask = 0xFull;
  in.l3_count = 2;
  in.l3[0].size_kb = 96 * 1024; in.l3[0].mask = 0xFFFFull;
  in.l3[1].size_kb = 32 * 1024; in.l3[1].mask = 0xFFFF0000ull;
  in.core_count = 16;
  for (unsigned i = 0; i < 16; ++i) { in.cores[i].eff = 0; in.cores[i].mask = 1ull << i; }
  TopoDecision d = topo_decide(&in);
  assert(d.applied == 0 && !strcmp(d.reason, "already_restricted"));
  assert(topology_mode(L"FoRcE")==TOPO_FORCE && topology_mode(L"false")==TOPO_OFF &&
         topology_mode(L"off")==TOPO_OFF && topology_mode(L"auto")==TOPO_AUTO);
  in.mode=TOPO_FORCE;
  in.proc_mask=0x100ff;
  d=topo_decide(&in); assert(d.applied && d.mask==0xff);
  in.proc_mask=0x10000;
  d=topo_decide(&in); assert(!d.applied && !strcmp(d.reason,"empty_mask"));
  in.proc_mask=0x10007;
  d=topo_decide(&in); assert(!d.applied && !strcmp(d.reason,"too_few_cores"));
  printf("PASS 5/6 restricted reason=%s applied=%d\n", d.reason, d.applied);
}

static void case_all(void) {
  TopoInput in;
  base(&in,0xffffff);
  in.proc_mask=0x403c03;
  in.mode=topology_mode(L"ALL");
  assert(in.mode==TOPO_ALL);
  TopoDecision d=topo_decide(&in);
  assert(d.applied && d.mask==0xffffff && d.lps==24 && !strcmp(d.mode,"all"));
  in.proc_mask=in.sys_mask;
  d=topo_decide(&in);
  assert(!d.applied && !strcmp(d.reason,"no_change"));
  in.group_count=2;
  d=topo_decide(&in);
  assert(!d.applied && !strcmp(d.reason,"multigroup"));
  TopoInput live;
  if (topo_collect(&live) && live.group_count==1 && live.core_count) {
    ULONGLONG covered=0;
    for (unsigned i=0;i<live.core_count;++i) covered|=live.cores[i].mask;
    assert((covered & live.sys_mask)==live.sys_mask);
    printf("PASS Windows core records cover all %u active logical CPUs\n",topo_popcount(live.sys_mask));
  }
  puts("PASS 6/6 all mode: restricted 7/24 to 24/24, already full, and multiple groups");
}

static void case_mortar(void) {
  WCHAR dir[MAX_PATH];
  GetTempPathW(MAX_PATH,dir);
  assert(GetTempFileNameW(dir,L"p8m",0,g_tweakpath));
  const unsigned rvas[]={0x11dc02,0x11e25a,0x11e262,0x8e715};
  const BYTE bytes[][5]={{0xb9,4},{0xbb,4},{0x83,0xf8,4},{0x48,0x83,0xc0,82}};
  g_npatch=4;
  for (int pass=0;pass<3;++pass) {
    for (int i=0;i<4;++i) {
      g_patches[i].rva=rvas[i]; g_patches[i].len=i<2 ? 5 : i==2 ? 3 : 4;
      memcpy(g_patches[i].repl,bytes[i],5);
    }
    if (pass) {
      WritePrivateProfileStringW(L"mortar",L"enabled",pass==1 ? L"0" : L"1",g_tweakpath);
      WritePrivateProfileStringW(L"mortar",L"post_shot_ticks",pass==1 ? L"128" : L"59",g_tweakpath);
    }
    configure_runtime_tuning();
    unsigned cap=pass==1 ? 0 : 4;
    assert(g_patches[0].repl[1]==cap && g_patches[1].repl[1]==cap && g_patches[2].repl[2]==cap);
    assert(g_patches[3].repl[3]==(pass==0 ? 82 : pass==1 ? 127 : 60));
  }
  DeleteFileW(g_tweakpath);
  puts("PASS mortar inherit, disable, restore, 60..127");
}

int main(void) {
  assert(topology_mode(L" All ; player choice")==TOPO_ALL);
  assert(topology_mode(L"force # prior preference")==TOPO_FORCE);
  assert(topology_mode(L"alligator")==TOPO_AUTO);
  case_mortar();
  setvbuf(stdout, NULL, _IONBF, 0);
  case_x3d();
  case_symmetric();
  case_intel_hybrid();
  case_too_few();
  case_restricted();
  case_all();
  puts("TOPOLOGY UNIT OK (6/6)");
  return 0;
}
