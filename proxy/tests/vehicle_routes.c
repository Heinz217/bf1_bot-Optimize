/* gcc -O2 -Iproxy proxy/tests/vehicle_routes.c proxy/repair.S -o vehicle_routes.exe */
#include "proxy.c"
#include <assert.h>

/* Runtime 9104, driver 115. Seven empty A* replies for goals 10 and 11
   stranded the same hull near (36,-282). */
static const SpotVec start={36.523f,129.953f,-281.719f};
static const SpotVec front={-152.753f,113.955f,-193.423f};
static const unsigned driver=115;
static SpotVec probe;
static BYTE supported;
static unsigned calls;
static CrewSnapshot hull;

static BYTE local_leg(unsigned bot,const CrewSnapshot *vehicle,const SpotVec *from,const SpotVec *goal) {
  assert(bot==driver && vehicle==&hull && from==&start);
  ++calls;
  probe=*goal;
  if (supported) {
    BYTE *record=(BYTE *)(repair_mod+0x522d10+bot*0xf30);
    *(int *)(record+0xc54)=1;
    *(int *)(record+0xc58)=0;
    *(uint64_t *)(record+0xdd0)=0;
  }
  return supported;
}

static void test_hook_toggle(Addr mod) {
  GameplayHook *hook=NULL;
  for (size_t i=0;i<R2_NHOOK;i++) if (repair_hooks[i].rva==0x933cb) hook=&repair_hooks[i];
  assert(hook && hook->feature==2);
  BYTE *call=(BYTE *)(mod+hook->rva);
  memcpy(call,hook->expect,hook->len);
  assert(gameplay_install(mod,1|4,hook,1,"test route off"));
  assert(!memcmp(call,hook->expect,hook->len));
  assert(gameplay_install(mod,2,hook,1,"test route on"));
  assert(call[0]==0xe9 && !memcmp(call,hook->applied,hook->len));
}

int main(void) {
  Addr mod=(Addr)VirtualAlloc(NULL,0xcd0000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE);
  assert(mod);
  repair_mod=mod;
  BYTE *entry=(BYTE *)(mod+0x13e340);
  Addr target=(Addr)local_leg;
  memcpy(entry,"\xff\x25\0\0\0\0",6);
  memcpy(entry+6,&target,sizeof(target));
  assert(FlushInstructionCache(GetCurrentProcess(),entry,14));
  BYTE *record=(BYTE *)(mod+0x522d10+driver*0xf30);
  uint64_t *now=(uint64_t *)(mod+MOD_TICK), *retry=(uint64_t *)(record+0xdd0);
  int *objective=(int *)(record+0xc50), *count=(int *)(record+0xc54);
  *(Addr *)record=hull.entity=0x17631ab9a0ULL;
  unsigned *generation=(unsigned *)(mod+MOD_GENERATION);
  *(unsigned *)(record+8)=*generation=7;
  *(unsigned *)(record+0xdc0)=4;
  *(float *)((BYTE *)&hull+0x64)=-1.0f;
  *objective=11; *now=1030; *retry=1180;

  repair_route_reply_calc(record,driver,1000,-1);
  assert(!repair_local_route(driver,&hull,&start,&front));
  assert(!memcmp(&probe,&front,sizeof(front)) && *retry==1180);
  repair_route_reply_calc(record,driver,1000,0);
  assert(!repair_local_route(driver,&hull,&start,&front)); /* terrain probe rejected the leg */
  assert(*count==0 && *objective==11 && *retry==1180);
  float length=sqrtf(distance_xz2(start,front)), scale=44.0f/length;
  assert(fabsf(sqrtf(distance_xz2(start,probe))-44.0f)<0.001f);
  assert(fabsf(probe.x-(start.x+scale*(front.x-start.x)))<0.001f);
  assert(fabsf(probe.z-(start.z+scale*(front.z-start.z)))<0.001f);
  assert(fabsf(probe.y-(start.y-1+scale*(front.y-start.y+1)))<0.001f);
  SpotVec nearby={start.x+120,start.y,start.z};
  assert(!repair_local_route(driver,&hull,&start,&nearby) && !memcmp(&probe,&nearby,sizeof(nearby)));
  assert(calls==3);

  /* A changed goal may retry the full route as soon as one stock poll has
     elapsed. Same-goal backoff and other players' or generations' timers stay intact. */
  *objective=10; *now=1029;
  assert(!repair_local_route(driver,&hull,&start,&front) && *retry==1180);
  *now=1030; hull.entity++;
  assert(!repair_local_route(driver,&hull,&start,&front) && *retry==1180 && probe.x==front.x);
  hull.entity--; ++record[8];
  assert(!repair_local_route(driver,&hull,&start,&front) && *retry==1180 && probe.x==front.x);
  --record[8]; *retry=1181;
  assert(!repair_local_route(driver,&hull,&start,&front) && *retry==1181 && probe.x==front.x);
  *retry=1180; *count=2;
  assert(!repair_local_route(driver,&hull,&start,&front) && *retry==1180 && probe.x==front.x);
  *count=0;
  const unsigned protected[]={0xc97,0xdc4,0xea2,0xf11};
  for (unsigned i=0;i<sizeof(protected)/sizeof(*protected);i++) {
    record[protected[i]]=1;
    assert(!repair_local_route(driver,&hull,&start,&front) && *retry==1180 && probe.x==front.x);
    record[protected[i]]=0;
  }
  *(uint64_t *)(record+0xc68)=1030;
  assert(!repair_local_route(driver,&hull,&start,&front) && *retry==0 && probe.x!=front.x);
  assert(*objective==10 && *count==0 && *(uint64_t *)(record+0xc68)==1030);
  assert(!repair_local_route(driver,&hull,&start,&front) && probe.x==front.x);
  *retry=2680; *now=2501; supported=1;
  repair_route_reply_calc(record,driver,2500,0);
  assert(repair_local_route(driver,&hull,&start,&front) && *count==1 && !*retry);
  assert(route_exit_stamp_calc(record,101,*now,900)==*now);
  assert(route_exit_stamp_calc(record,101,*now,1800)==*now);
  /* Wrong rows, pre-reset replies and out-of-order callbacks cannot replace
     this delivery or transfer its grace to a different slot occupant. */
  repair_route_reply_calc(record+1,driver,2502,0);
  repair_route_reply_calc(record,driver+1,2502,0);
  repair_route_reply_calc(record,driver,2499,0);
  assert(route_reply[driver].result==1 && route_reply[driver].reply_tick==2501);
  ++record[0xdc0];
  assert(route_exit_stamp_calc(record,101,*now,900)==101);
  *count=0; *retry=2680; supported=0;
  assert(!repair_local_route(driver,&hull,&start,&front) && probe.x==front.x && *retry==2680);
  --record[0xdc0]; ++*generation;
  repair_route_reply_calc(record,driver,2502,0);
  assert(route_reply[driver].result==1 && route_reply[driver].reply_tick==2501);
  assert(!repair_local_route(driver,&hull,&start,&front) && probe.x==front.x && *retry==2680);
  *count=1;
  assert(route_exit_stamp_calc(record,101,*now,900)==101);
  /* Identical entity addresses and reused slot keys across an Operations map
     change still start from the new map's fresh failure and clock. */
  *(unsigned *)(record+8)=*generation; *now=50; *retry=230; *count=0;
  assert(!repair_local_route(driver,&hull,&start,&front) && probe.x==front.x);
  repair_route_reply_calc(record,driver,50,0);
  *now=80; ++*objective;
  SpotVec invalid=front;
  invalid.y=NAN;
  assert(!repair_local_route(driver,&hull,&start,&invalid) && isnan(probe.y) && *retry==230);
  assert(!repair_local_route(driver,&hull,&start,&front) && probe.x!=front.x && !*retry);
  *retry=230; --*objective;
  *now=49;
  assert(!repair_local_route(driver,&hull,&start,&front) && probe.x==front.x && *retry==230);
  *now=230;
  assert(!repair_local_route(driver,&hull,&start,&front) && probe.x==front.x && *retry==230);
  test_hook_toggle(mod);
  puts("PASS: failed front route, native partial-leg geometry, rejected hull probe and objective-specific retry");
}
