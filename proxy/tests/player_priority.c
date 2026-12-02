/* Build with gcc -O2 -Iproxy proxy/tests/player_priority.c proxy/repair.S. */
#include <windows.h>
static ULONGLONG wall;
static ULONGLONG test_clock(void) { return wall; }
#define GetTickCount64 test_clock
#include "proxy.c"
#include <assert.h>

static BYTE human_data[0x1e00], bot_data[0x1e00], guest_data[0x1e00];
static Addr human=(Addr)human_data, bot=(Addr)bot_data, guest=(Addr)guest_data;
static Addr seat_slots[3], seat_objects[3], vehicle=0x777700;
static unsigned nseats, exits, entries, team_calls;
static bool deny_team, deny_seat;

static void stub(Addr at,Addr target) {
  assert(VirtualAlloc((void *)(at&~(Addr)4095),4096,MEM_COMMIT,PAGE_EXECUTE_READWRITE));
  memcpy((void *)at,"\xff\x25\0\0\0\0",6);
  memcpy((void *)(at+6),&target,8);
  FlushInstructionCache(GetCurrentProcess(),(void *)at,14);
}
static void seat(Addr p,unsigned i) {
  *(unsigned *)(p+0x1d30)=i;
  *(Addr *)(p+0x1d38)=vehicle;
  seat_slots[i]=p;
}
static BYTE snapshot(Addr v,void *out) {
  assert(v==vehicle);
  *(CrewSnapshot *)out=(CrewSnapshot){.entity=v,.seats=(Addr)seat_objects,.count=nseats,.team=1};
  return 1;
}
static BYTE enter(Addr p,Addr v,unsigned i) {
  assert(v==vehicle && i<nseats && !seat_slots[i]);
  ++entries;
  if (p==human && deny_seat) return 0;
  seat_slots[spot_int(p+0x1d30)]=0;
  seat(p,i);
  return 1;
}
static void issue_exit(unsigned i,unsigned action) {
  assert(i==0 && action==0x5bdca916);
  ++exits;
}
static BYTE enabled_byte(Addr a) { return *(BYTE *)a; }
static void assign(Addr p,unsigned team) { *(unsigned *)(p+0x1c34)=team; }
static BYTE change(Addr service,Addr p,unsigned to,BYTE flag,BYTE notify) {
  assert(service==spot_game+0x3a09840 && p==human && flag==1 && notify==1);
  ++team_calls;
  if (deny_team || spot_int(bot+0x1c34)==to) return 0;
  assign(p,to);
  return 1;
}
static void button(const BYTE *r) { (void)r; }
static void no_log(const char *format,...) { (void)format; }

static void test_seats(void) {
  nseats=3;
  for (unsigned i=0;i<3;++i) seat_objects[i]=(Addr)&seat_slots[i]-0xa8;
  seat(human,1); seat(guest,0);
  player_seat(human,vehicle,1,wall);
  assert(!exits && !entries);                         /* A human owns F1. */
  seat(bot,0); assign(bot,2);
  player_seat(human,vehicle,1,wall);
  assert(!exits && !entries);                         /* Enemy bot. */
  assign(bot,1);
  player_seat(human,vehicle,3,wall);
  assert(seat_slots[0]==human && seat_slots[2]==bot && !exits && entries==2);
  nseats=2; seat(bot,0); seat(human,1);
  player_seat(human,vehicle,1,wall);
  player_seat(human,vehicle,0,++wall);
  assert(exits==1 && entries==2 && seat_slots[1]==human);
  seat(guest,0); player_seat(human,vehicle,0,++wall);
  assert(!seat_request.vehicle && seat_slots[0]==guest);
  seat(bot,0); player_seat(human,vehicle,1,++wall);
  seat_slots[0]=0; deny_seat=true;
  player_seat(human,vehicle,0,++wall);
  assert(seat_request.vehicle && entries==3);
  player_seat(human,vehicle,0,++wall);
  assert(entries==3);
  deny_seat=false; player_seat(human,vehicle,0,wall+=150);
  assert(seat_slots[0]==human && entries==4 && !seat_request.vehicle);
  seat(human,1); seat(bot,0); player_seat(human,vehicle,1,++wall);
  seat_slots[0]=0; player_seat(human,vehicle,0,wall+=1200);
  assert(seat_slots[1]==human && !seat_request.vehicle);
}

static BYTE reserved(Addr point,Addr p) { (void)point; return p==bot; }
static void test_deployment(void) {
  BYTE point1[0x340]={0}, point2[0x340]={0};
  Addr p=(Addr)point1, q=(Addr)point2, row=p1_mod+DEPLOY_ROWS, second=row+DEPLOY_STRIDE;
  deploy_grace_ms=5000; wall=10000;
  *(unsigned *)(p1_mod+MOD_GENERATION)=*(unsigned *)(p1_mod+0xa0cb70)=5;
  *(unsigned *)(p1_mod+DEPLOY_COUNT)=2; *(unsigned *)(p1_mod+0x7edff8)=2;
  *(Addr *)row=p; *(Addr *)second=q;
  *(unsigned *)(row+8)=1; *(unsigned *)(second+8)=2;
  point1[0x2bc]=point2[0x2bc]=1;
  observe_deploy(99,5,1,wall);
  assert(!player_deploy_enabled(p+0x2bc,row) && player_deploy_enabled(q+0x2bc,second));
  wall+=4999;
  assert(!player_deploy_enabled(p+0x2bc,row));
  ++wall;
  assert(player_deploy_enabled(p+0x2bc,row));
  /* Same points, different census order. */
  *(Addr *)second=p; *(unsigned *)(second+8)=1;
  *(Addr *)row=q; *(unsigned *)(row+8)=2;
  observe_deploy(99,5,1,wall);
  assert(player_deploy_enabled(p+0x2bc,second));
  assert(player_reserved(p,bot,reserved,"heavytank"));
  assert(!player_reserved(p,bot,reserved,"heavytank"));  /* stale plan during a new window */
  assert(!player_deploy_enabled(p+0x2bc,second));
  wall+=5000;
  assert(player_deploy_enabled(p+0x2bc,second));
  Addr reservation=human; *(Addr *)(point1+0x328)=(Addr)&reservation;
  observe_deploy(99,5,1,wall);
  reservation=0; assert(!player_deploy_enabled(p+0x2bc,second));
  *(unsigned *)(p1_mod+0x7edff8)=1;
  assert(player_deploy_enabled(p+0x2bc,second));
  *(unsigned *)(p1_mod+0x7edff8)=2;
  *(unsigned *)(p1_mod+MOD_GENERATION)=*(unsigned *)(p1_mod+0xa0cb70)=6;
  observe_deploy(100,6,1,wall+=6000);
  assert(!player_deploy_enabled(p+0x2bc,second));
}

static void test_teams(void) {
  assert(player_bot_limit(254,254,255)==252);
  team_match_limit=64;
  assert(player_bot_limit(63,254,255)==61);  /* 1 human, 2 open slots */
  assert(player_bot_limit(20,254,255)==20);
  assert(player_bot_limit(63,252,255)==59);  /* additional occupied/reserved slots */
  team_match_limit=128;
  assert(player_bot_limit(127,254,255)==125);
  assert(player_bot_limit(127,1,64)==0);
  Addr service=spot_game+0x3a09840;
  unsigned *assigned=(unsigned *)(p1_mod+0xbb23f0);
  *(Addr *)(human+0x1d38)=*(Addr *)(bot+0x1d38)=0;
  assign(human,1); assign(bot,2); *assigned=2;
  deny_team=true;
  assert(!player_change_team(service,human,2,1,1));
  assert(team_calls==2 && spot_int(bot+0x1c34)==2 && *assigned==2);
  deny_team=false;
  *(Addr *)(bot+0x1d18)=123;
  assert(!player_change_team(service,human,2,1,1) && team_calls==3);
  *(Addr *)(bot+0x1d18)=0;
  assert(player_change_team(service,human,2,1,1));
  assert(spot_int(bot+0x1c34)==1 && *assigned==1 && spot_int(human+0x1c34)==2);
  BYTE r[0x30]={0};
  *(Addr *)(r+0x10)=human; *(unsigned *)(r+0x1c)=0x94f923a5;
  *(unsigned *)(r+0x24)=1;  /* button requested 0 = toggle */
  player_team_button(r);
  assert(choice.team==2 && choice.identity==spot_ptr(human+0x38));
  unsigned gen=choice.generation;
  assign(human,1); memset(human_data+0x1dc0,1,3);
  restore_team(human,choice.world,gen,2,wall);
  restore_team(human,100,gen+1,1,wall);
  assert(spot_int(human+0x1c34)==1);
  restore_team(human,100,gen+1,2,wall);
  assert(spot_int(human+0x1c34)==2 && choice.world==100 && choice.generation==gen+1);
  player_leave("frontend");
  assert(!choice.team);
  player_team_button(r); assert(choice.team==2);
  assign(human,1); player_team_button(r);             /* unsuccessful toggle */
  assert(choice.team==2);
}

static void test_supply(void) {
  BYTE record[0x478]={0};
  Addr task=(Addr)record, soldier=0x1122;
  *(Addr *)(task+8)=human;
  *(Addr *)(task+0x10)=soldier;
  *(unsigned *)(task+0x18)=2;
  *(uint64_t *)(p1_mod+MOD_TICK)=*(uint64_t *)(task+0x30)=100;
  assert(supply_candidate(human,2,soldier)==1 && supply_candidate(human,3,soldier)==1);
  assert(!supply_candidate(bot,2,soldier) && !supply_candidate(guest,3,soldier));
  assert(!supply_candidate(human,1,soldier));
  supply_begin(task,4);
  assert(supply_candidate(human,2,soldier)==-1 && supply_candidate(human,3,soldier)==1);
  assert(supply_candidate(human,2,soldier+1)==1); /* respawn */
  *(unsigned *)(task+0x20)=3;
  assert(supply_candidate(human,2,soldier)==1);
  *(unsigned *)(task+0x20)=0;
  *(unsigned *)(task+0x18)=3;
  supply_begin(task,4);
  assert(supply_candidate(human,2,soldier)==1 && supply_candidate(human,3,soldier)==-1);
  *(uint64_t *)(p1_mod+MOD_TICK)=581;
  assert(supply_candidate(human,3,soldier)==1);
  *(uint64_t *)(p1_mod+MOD_TICK)=1; /* new round */
  assert(supply_candidate(human,3,soldier)==1);
}

int main(void) {
  p1_mod=repair_mod=(Addr)VirtualAlloc(NULL,0xf00000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE);
  spot_game=(Addr)VirtualAlloc(NULL,0x8000000,MEM_RESERVE,PAGE_NOACCESS);
  assert(p1_mod && spot_game);
  stub(p1_mod+MOD_VEHICLE,(Addr)snapshot); stub(p1_mod+0xa5820,(Addr)issue_exit);
  stub(p1_mod+0x40c50,(Addr)enabled_byte); stub(p1_mod+0x111630,(Addr)button);
  stub(p1_mod+0xc57e0,(Addr)no_log);
  stub(spot_game+0xd461d0,(Addr)enter); stub(spot_game+0x7a79df0,(Addr)change);
  stub(spot_game+0x6365390,(Addr)assign);
  seat_ready_cached=1;
  *(Addr *)human=*(Addr *)bot=*(Addr *)guest=spot_game+PLAYER_VT;
  *(Addr *)(human+0x38)=*(Addr *)(p1_mod+MOD_LOCAL_ID)=12345;
  *(Addr *)(bot+0x38)=UINT64_C(0x4246314400000001);
  *(Addr *)(guest+0x38)=98765;
  *(Addr *)(p1_mod+0xbb1c00)=bot; *(unsigned *)(p1_mod+0xbadc18)=1;
  assign(human,1); assign(guest,1);
  test_supply(); test_seats(); test_deployment(); test_teams();
  puts("PASS: player seat reclaim, deployment refresh windows, team exchange/rollback and Operations side restore");
}
