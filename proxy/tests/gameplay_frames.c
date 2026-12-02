/* From the project root, with 64-bit MinGW:
   gcc -O2 -Iproxy proxy/tests/gameplay_frames.c proxy/tests/gameplay_frame.S proxy/repair.S -o frames.exe
   frames.exe path/to/unpacked-rva-image.bin
   The fixture needs the supported bf1bot.dll's unpacked .text and .rdata at
   their RVAs. Production installers and stock instructions run in this process.
   Only engine services and designated block exits are replaced. */
#include "proxy.c"
#include <assert.h>
#include <math.h>

enum { AX,CX,DX,R8,R9,R10,R11,SI,DI,BP,R12,R13,R14,R15,BX };
Addr frame_gpr[15], frame_entry, frame_roster, frame_manager;
float frame_xmm[16];
BYTE frame_branch;
extern void run_game_frame(void), frame_yes(void), frame_no(void);

static BYTE locals[0x1000], human[0x1e00], ally[0x1e00], body[0x230], health[0x40];
static BYTE tasks[2][0x478], inputs[0x20];
static const Addr bp=(Addr)(locals+0x100);
static const float start_pos[3]={0,0,0};
static float player_pos[3];
static BYTE ready, walkable;
static unsigned key_presses, equip_requests;
static Addr equipped;
static float key_strength;
enum { ACTION=0x5103 };
#define FIELD(type,base,off) (*(type *)((BYTE *)(base)+(off)))

static void redirect(Addr at, void (*fn)(void)) {
  memcpy((void *)at,"\xff\x25\0\0\0\0",6);
  memcpy((void *)(at+6),&fn,sizeof(fn));
  assert(FlushInstructionCache(GetCurrentProcess(),(void *)at,14));
}
#define STUB(base,offset,fn) redirect((base)+(offset),(void (*)(void))(fn))

static void reset_frame(void) {
  memset(locals,0,sizeof(locals));
  for (unsigned i=0;i<15;i++) frame_gpr[i]=0x11550000+i;
  for (unsigned i=0;i<16;i++) frame_xmm[i]=100.0f+i;
  frame_gpr[BP]=bp;
}
static bool run(unsigned rva) {
  frame_entry=p1_mod+rva;
  frame_branch=2;
  run_game_frame();
  assert(frame_branch<2);
  return frame_branch!=0;
}
static BYTE can_fire(Addr item) { assert(item==0xcafe); return ready; }
static void enable_action(Addr ctx, unsigned action, BYTE enabled) {
  assert(ctx==p1_mod+0xbb27f0 && action==ACTION && enabled==1);
}
static void analog_action(Addr ctx, unsigned action, float value) {
  assert(ctx==p1_mod+0xbb27f0 && action==ACTION);
  key_strength=value;
}
static void digital_action(Addr ctx, unsigned action, BYTE down) {
  assert(ctx==p1_mod+0xbb27f0 && action==ACTION);
  key_presses=down;
}
static Addr read_ptr(Addr at) { return *(Addr *)at; }
static unsigned read_u32(Addr at) { return *(unsigned *)at; }
static float read_float(Addr at) { return *(float *)at; }
static BYTE location(Addr soldier, float *out) {
  assert(soldier==(Addr)body);
  memcpy(out,player_pos,sizeof(player_pos));
  return 1;
}
static BYTE path_probe(const float *from,const float *to) {
  assert(from[0]==0 && from[2]==0 && to[0]==0 && to[2]==2);
  return walkable;
}
static Addr active_gadget(Addr context) { assert(context==0xbeef); return equipped; }
static void equip_gadget(unsigned bot,unsigned slot,Addr task) {
  assert(bot==4 && slot==5 && (task==(Addr)tasks[0] || task==(Addr)tasks[1]));
  ++equip_requests;
}
static void ignore_log(const char *fmt,...) { (void)fmt; }

static float candidate(BYTE *player, unsigned kind, float distance, float hp,
                       unsigned reserve, float best, bool expected) {
  reset_frame();
  frame_gpr[AX]=reserve;
  frame_gpr[SI]=(Addr)player;
  frame_gpr[DI]=(Addr)body;
  FIELD(unsigned,bp,-0x5c)=kind;
  frame_xmm[6]=hp;
  frame_xmm[7]=distance;
  frame_xmm[11]=0;
  frame_xmm[14]=best;
  assert(run(0x11efd4)==expected);
  assert(frame_gpr[AX]==reserve && frame_gpr[DX]==0x11550000+DX);
  for(unsigned i=2;i<=5;i++) assert(frame_xmm[i]==100.0f+i);
  if (expected) {
    assert(FIELD(unsigned,bp,-0x80)==reserve);
    assert(frame_gpr[R11]==(Addr)player && frame_gpr[R8]==(Addr)body);
  } else {
    assert(frame_gpr[R9]==0x11550000+R9 && frame_gpr[R11]==0x11550000+R11);
  }
  return frame_xmm[14];
}
static void begin_support(unsigned kind) {
  reset_frame();
  BYTE *task=tasks[kind-2];
  frame_gpr[R14]=(Addr)task;
  frame_gpr[SI]=4;
  frame_gpr[R8]=(Addr)body;
  frame_gpr[R11]=(Addr)human;
  FIELD(Addr,bp,8)=((Addr)kind<<32)|5;
  FIELD(unsigned,bp,-0x80)=17;
  FIELD(Addr,p1_mod,MOD_TICK)=100;
  assert(run(0x11f130));
  assert(FIELD(Addr,task,8)==(Addr)human && FIELD(Addr,task,0x10)==(Addr)body);
  assert(FIELD(unsigned,task,0x18)==kind && FIELD(unsigned,task,0xbc)==17);
  assert(!strcmp((const char *)frame_gpr[AX],kind==2?"heal":"ammo"));
}
static void test_supply(void) {
  STUB(p1_mod,0x11f096,frame_no);
  STUB(p1_mod,0x11f0c8,frame_yes);
  STUB(p1_mod,0x11f1bf,frame_yes);
  for (unsigned kind=2;kind<=3;kind++) {
    float best=candidate(ally,kind,1,42,17,999,true);
    best=candidate(human,kind,30,42,17,best,true);
    assert(best<1 && candidate(ally,kind,0,42,17,best,false)==best);
    assert(candidate(ally,kind,15,42,17,999,true)==15);
    candidate(ally,kind,15.01f,42,17,999,false);
    candidate(human,kind,30.01f,42,17,999,false);
    candidate(human,kind,NAN,42,17,999,false);
    candidate(human,kind,1,0,17,999,false);
  }
  candidate(human,2,1,95,17,999,false);
  candidate(human,3,1,42,40,999,true);
  candidate(human,3,1,42,41,999,false);
  assert(!supply_assignment[0] && !supply_assignment[1]);
  begin_support(2);
  candidate(human,2,1,42,17,999,false);
  candidate(human,3,1,42,17,999,true);
  begin_support(3);
  candidate(human,2,1,42,17,999,false);
  candidate(human,3,1,42,17,999,false);
  FIELD(unsigned,tasks[0],0x20)=3;
  candidate(human,2,1,42,17,999,true);
  candidate(human,3,1,42,17,999,false);
  FIELD(Addr,p1_mod,MOD_TICK)=581;
  candidate(human,3,1,42,17,999,true);
  puts("PASS stock eligibility, 15/30 m, ranking, ammo EAX and separate committed reservations");
}

static void test_movement(void) {
  STUB(p1_mod,0x413e0,read_ptr);
  STUB(p1_mod,0x40dd0,read_u32);
  STUB(p1_mod,0x40e50,read_float);
  STUB(p1_mod,0xf3220,location);
  STUB(p1_mod,0x11f471,frame_yes);
  STUB(p1_mod,0xa4ea0,path_probe);
  STUB(p1_mod,0xaabd0,active_gadget);
  STUB(p1_mod,0xa8dc0,equip_gadget);
  STUB(p1_mod,0xc57e0,ignore_log);
  STUB(p1_mod,0x11e736,frame_yes);
  STUB(p1_mod,0x120286,frame_yes);
  FIELD(Addr,human,0x1d18)=(Addr)body;
  FIELD(Addr,body,0x210)=(Addr)health;
  FIELD(Addr,health,0)=spot_game+0x2cc9230;
  FIELD(float,health,0x20)=42;
  FIELD(unsigned,human,0x1c34)=FIELD(unsigned,ally,0x1c34)=1;
  for (unsigned kind=2;kind<=3;kind++) {
    BYTE *task=tasks[kind-2];
    for (unsigned step=0;step<2;step++) {
      reset_frame();
      player_pos[2]=30-step*5;
      FIELD(Addr,bp,-0x38)=(Addr)ally;
      frame_xmm[11]=0;
      frame_gpr[DI]=1;
      frame_gpr[R14]=(Addr)task;
      assert(run(0x11f240) && (frame_gpr[DI]&255)==1);
      assert(FIELD(float,task,0xa8)==player_pos[2] && FIELD(float,task,0xb4)==player_pos[2]);
    }
    for (unsigned path=0;path<2;path++) {
      reset_frame();
      walkable=path;
      frame_gpr[R15]=kind;
      frame_gpr[R14]=(Addr)task;
      frame_gpr[R13]=(Addr)start_pos;
      frame_gpr[R12]=(Addr)inputs;
      frame_xmm[6]=frame_xmm[9]=frame_xmm[10]=0;
      frame_xmm[8]=1;
      frame_xmm[7]=frame_xmm[11]=25;
      frame_xmm[15]=2;
      assert(run(0x11f8d5));
      assert(FIELD(float,inputs,0)==(float)path && FIELD(float,inputs,4)==0);
      assert(task[0x400]==path);
    }
    /* Walk the near-range path each time, including slot selection, equipment,
       and the bot's final gadget input. No jump directly into the charge logic. */
    const unsigned ticks[]={99,100,129,130,131,160};
    FIELD(float,task,0xb4)=1;
    FIELD(unsigned,task,0x20)=0;
    equip_requests=0;
    for(unsigned s=0;s<sizeof(ticks)/sizeof(ticks[0]);s++) {
      reset_frame();
      FIELD(Addr,bp,-0x48)=0xbeef;
      FIELD(Addr,bp,-0x70)=0x1234;
      FIELD(Addr,bp,-0x68)=0xcafe;
      frame_gpr[R15]=kind;
      frame_gpr[R14]=(Addr)task;
      frame_gpr[R13]=(Addr)start_pos;
      frame_gpr[R12]=(Addr)inputs;
      frame_gpr[SI]=4;
      frame_xmm[9]=frame_xmm[10]=0;
      frame_xmm[11]=1;
      frame_xmm[15]=2;
      FIELD(Addr,p1_mod,MOD_TICK)=ticks[s];
      equipped=s ? 0x1234 : 0;
      ready=ticks[s]!=131;
      assert(run(0x11f8d5) && equip_requests==1);
      assert(FIELD(float,inputs,0)==0 && FIELD(float,inputs,4)==0);
      assert(inputs[0x10]==(ticks[s]==130));
      assert(FIELD(unsigned,task,0x20)==(s==0 ? 0u : ticks[s]<130 ? 1u : 2u));
    }
  }
  puts("PASS stock moving target coordinates, path/blocked movement, near-range and gadget input");
}

static bool gun(unsigned kind,BYTE airborne,BYTE request,unsigned bot,unsigned tick,BYTE merged) {
  reset_frame();
  FIELD(Addr,p1_mod,MOD_TICK)=tick;
  FIELD(unsigned,bp,-0x6c)=kind;
  FIELD(unsigned,bp,-0x68)=bot;
  FIELD(BYTE,bp,-0x7f)=airborne;
  FIELD(Addr,bp,0x170)=0xcafe;
  FIELD(unsigned,bp,0x180)=ACTION;
  FIELD(BYTE,bp,0xc60)=merged;
  frame_gpr[DI]=request;
  assert(run(0x84d47) && FIELD(unsigned,bp,-0x58)==1);
  assert(FIELD(unsigned,bp,0xaa0)==ACTION);
  BYTE recorded=FIELD(BYTE,bp,0xc60);
  frame_gpr[R12]=0;
  frame_gpr[CX]=1;
  frame_xmm[7]=0;
  frame_xmm[8]=1;
  key_presses=99;
  key_strength=-1;
  assert(run(0x84f7e) && key_presses==recorded && key_strength==(float)recorded);
  return recorded!=0;
}
static void test_aa(void) {
  BYTE saved[14];
  memcpy(saved,(void *)(p1_mod+0x84d4e),sizeof(saved));
  STUB(p1_mod,0x84d4e,frame_yes);
  reset_frame();
  frame_gpr[DI]=1;
  FIELD(unsigned,bp,-0x6c)=1;
  FIELD(BYTE,bp,-0x7f)=1;
  assert(run(0x84d47) && frame_gpr[AX]==spot_game && frame_gpr[CX]==0x11550000+CX);
  memcpy((void *)(p1_mod+0x84d4e),saved,sizeof(saved));
  assert(FlushInstructionCache(GetCurrentProcess(),(void *)(p1_mod+0x84d4e),sizeof(saved)));
  STUB(p1_mod,0x84dcf,frame_yes);
  STUB(p1_mod,0x85007,frame_yes);
  ready=1;
  for (unsigned bot=0;bot<3;bot++) {
    unsigned stopped=0;
    for (unsigned t=0;t<32;t++) {
      bool fire=gun(1,1,1,bot,t,0);
      assert(fire==(((t+bot*7)&31)>=6));
      stopped+=!fire;
      assert(gun(1,0,1,bot,t,0) && gun(2,1,1,bot,t,0) && gun(0,1,1,bot,t,0));
      assert(!gun(1,1,0,bot,t,0) && gun(1,1,1,bot,t,1));
    }
    assert(stopped==6);
  }
  ready=0;
  assert(!gun(1,1,1,0,16,0));
  ready=1;
  aa_pause_ticks=0;
  for(unsigned t=0;t<32;t++) assert(gun(1,1,1,0,t,0));
  puts("PASS fixed gun native merge and digital/analog output, 6/32, phases, ground, other kinds and disabled");
}

static Addr test_slots[4];
static unsigned detach_calls, remove_calls;
static bool retain_body, retain_slot;
static void unregister_input(Addr player) { assert(player==(Addr)ally); }
static void stop_bot(unsigned index) { assert(index==1); }
static void leave_squad(Addr service,Addr player,unsigned squad,unsigned flags) {
  assert(service==spot_game+0x3a09840 && player==(Addr)ally && !squad && !flags);
}
static BYTE read_byte(Addr at) { return *(BYTE *)at; }
static void detach_bot(Addr player) {
  assert(player==(Addr)ally);
  ++detach_calls;
  if (!retain_body) {
    FIELD(Addr,player,0x1d18)=FIELD(Addr,player,0x1d58)=0;
    FIELD(BYTE,player,0x1d60)=0;
  }
}
static void remove_bot(Addr manager,Addr player) {
  assert(manager==frame_manager && player==(Addr)ally);
  assert(FIELD(unsigned,player,0x1c34)==2 && !FIELD(Addr,player,0x1d18));
  ++remove_calls;
  if (!retain_slot) test_slots[3]=0;
}
static void native_shrink(unsigned tick) {
  reset_frame();
  frame_gpr[R8]=tick;
  frame_gpr[R10]=2;
  frame_gpr[R12]=1;
  frame_gpr[R13]=4;
  frame_gpr[R15]=0;
  run(0x149453);
}
static void test_native_shrink(void) {
  /* Enter the same stock roster-count gate used after the production limit.
     Native cleanup must observe detachment AND an empty engine slot before
     it clears the mod-owned tail, its team, and its per-index AI state. */
  STUB(p1_mod,0x7f0a0,unregister_input);
  STUB(p1_mod,0x1166f0,stop_bot);
  STUB(p1_mod,0x40c50,read_byte);
  STUB(p1_mod,0x40ed0,read_ptr);
  STUB(p1_mod,0x149cee,frame_yes);
  STUB(p1_mod,0x149c48,frame_no);
  const unsigned offsets[]={0x7a798c0,0x6357310,0x62f1b60};
  for(unsigned i=0;i<3;i++)
    assert(VirtualAlloc((void *)((spot_game+offsets[i])&~(Addr)4095),4096,MEM_COMMIT,PAGE_EXECUTE_READWRITE));
  STUB(spot_game,offsets[0],leave_squad);
  STUB(spot_game,offsets[1],detach_bot);
  STUB(spot_game,offsets[2],remove_bot);
  frame_roster=(Addr)test_slots;
  frame_manager=0xba55;
  test_slots[0]=(Addr)human;
  test_slots[3]=(Addr)ally;
  FIELD(unsigned,ally,0x1c34)=2;
  FIELD(unsigned,ally,0x1d08)=3;
  FIELD(Addr,ally,0x38)=UINT64_C(0x4246314400000002);
  FIELD(Addr,ally,0x1d18)=FIELD(Addr,ally,0x1d58)=(Addr)body;
  FIELD(BYTE,ally,0x1d60)=1;
  FIELD(unsigned,p1_mod,0xbadc18)=2;
  FIELD(Addr,p1_mod,0xbb1c08)=(Addr)ally;
  FIELD(unsigned,p1_mod,0xbb23f4)=2;
  FIELD(Addr,p1_mod,0xebd448)=0x1234;
  native_shrink(29);
  assert(!detach_calls && !remove_calls);
  retain_body=true;
  native_shrink(30);
  assert(detach_calls==1 && !remove_calls && FIELD(unsigned,p1_mod,0xbadc18)==2);
  retain_body=false; retain_slot=true;
  native_shrink(60);
  assert(detach_calls==2 && remove_calls==1 && FIELD(Addr,p1_mod,0xbb1c08)==(Addr)ally);
  assert(FIELD(unsigned,p1_mod,0xbb23f4)==2 && FIELD(Addr,p1_mod,0xebd448)==0x1234);
  retain_slot=false;
  native_shrink(90);
  assert(remove_calls==2 && !test_slots[3] && test_slots[0]==(Addr)human);
  assert(FIELD(unsigned,p1_mod,0xbadc18)==1 && !FIELD(Addr,p1_mod,0xbb1c08));
  assert(!FIELD(unsigned,p1_mod,0xbb23f4) && !FIELD(Addr,p1_mod,0xebd448));
  puts("PASS stock tail removal, detach and engine slot confirmation, AI roster/assignment cleanup");
}

static unsigned dispatched, fallback;
static void before_dispatch(Addr dispatcher,Addr message) {
  assert(dispatcher==0xbb && message==0xcc);
}
static void stock_dispatch(Addr dispatcher,Addr message) {
  assert(dispatcher==0xbb && message==0xcc);
  ++dispatched;
}
static void stock_fallback(void *request) { assert(request); ++fallback; }
static void test_team_dispatch(void) {
  assert(gameplay_install(p1_mod,P1_TEAM,player_hooks,P1_NHOOK,"frame-team"));
  FIELD(Addr,p1_mod,0xe6a1f8)=(Addr)stock_dispatch;
  STUB(p1_mod,0xea5f0,before_dispatch);
  STUB(p1_mod,0x111630,stock_fallback);
  STUB(p1_mod,0x8aa3d,frame_yes);
  for(unsigned disposition=0;disposition<3;disposition++) {
    reset_frame();
    frame_gpr[AX]=disposition;
    frame_gpr[R15]=0xbb;
    frame_gpr[R14]=0xcc;
    frame_gpr[SI]=0;
    dispatched=fallback=0;
    assert(run(0x8a991));
    assert(dispatched==(disposition!=2) && fallback==(disposition==1));
  }
  puts("PASS deferred team capture bypasses both native dispatch and fallback, other messages keep stock behavior");
}

/* The offline mod's reply builder backs the team selection dialog. Capture
   the payload at the game send boundary, including the actual team readback. */
static int reply_result;
static unsigned reply_team, replies, destroyed;

static void init_reply(Addr msg, unsigned realm, unsigned type, unsigned target) {
  assert(msg && realm==0x802ae469 && type==0xcad89984 && target==0xff);
}
static BYTE send_reply(Addr connection, Addr msg) {
  assert(connection==0x98760 && FIELD(Addr,msg,0)==spot_game+0x2cfae80);
  reply_result=FIELD(int,msg,0x4c);
  reply_team=FIELD(unsigned,msg,0x50);
  ++replies;
  return 1;
}
static void destroy_reply(Addr msg) {
  assert(FIELD(Addr,msg,0)==spot_game+0x2cfae80);
  ++destroyed;
}

static void test_team_response(void) {
  const unsigned offsets[]={0x66215c0,0x6411220,0x6622110};
  for(unsigned i=0;i<3;i++)
    assert(VirtualAlloc((void *)((spot_game+offsets[i])&~(Addr)4095),4096,MEM_COMMIT,PAGE_EXECUTE_READWRITE));
  STUB(spot_game,offsets[0],init_reply);
  STUB(spot_game,offsets[1],send_reply);
  STUB(spot_game,offsets[2],destroy_reply);
  void (*respond)(Addr,int,unsigned)=(void (*)(Addr,int,unsigned))(p1_mod+0x12b260);
  respond(0x98760,-1,2);
  assert(replies==1 && destroyed==1 && reply_result==-1 && reply_team==2);
  respond(0x98760,4,1);
  assert(replies==2 && destroyed==2 && reply_result==4 && reply_team==1);
  puts("PASS stock switch-team response serializer, result and actual team");
}

int main(int argc,char **argv) {
  if (argc!=2) { fprintf(stderr,"Usage: %s unpacked-rva-image.bin\n",argv[0]); return 2; }
  p1_mod=(Addr)VirtualAlloc(NULL,0x7200000,MEM_RESERVE,PAGE_NOACCESS);
  spot_game=(Addr)VirtualAlloc(NULL,0x8c00000,MEM_RESERVE,PAGE_NOACCESS);
  assert(p1_mod && spot_game);
  assert(VirtualAlloc((void *)p1_mod,0xf00000,MEM_COMMIT,PAGE_EXECUTE_READWRITE));
  /* CPU feature dispatch used by the stock sin/cos functions, baseline SSE2. */
  assert(VirtualAlloc((void *)(p1_mod+0x71b3000),4096,MEM_COMMIT,PAGE_READWRITE));
  FILE *raw=fopen(argv[1],"rb");
  assert(raw && fread((void *)p1_mod,1,0x300000,raw)==0x300000);
  fclose(raw);
  wcscpy(g_patchpath,L"patches/bf1bot_patches.txt");
  assert(load_patches());
  for (int i=0;i<g_npatch;i++) assert(patch_preflight((HMODULE)p1_mod,0xf00000,&g_patches[i]));
  assert(patch_commit((HMODULE)p1_mod));
  assert(gameplay_install(p1_mod,1,supply_hooks,SUPPLY_NHOOK,"frame-supply"));
  aa_pause_ticks=6;
  assert(gameplay_install(p1_mod,1,&aa_pause_hook,1,"frame-AA"));
  const unsigned offsets[]={0x8beaac0,0x61b74e0,0x61d4080,0x61d3b70};
  for(unsigned i=0;i<4;i++)
    assert(VirtualAlloc((void *)((spot_game+offsets[i])&~(Addr)4095),4096,MEM_COMMIT,PAGE_EXECUTE_READWRITE));
  STUB(spot_game,offsets[0],can_fire);
  STUB(spot_game,offsets[1],enable_action);
  STUB(spot_game,offsets[2],analog_action);
  STUB(spot_game,offsets[3],digital_action);
  FIELD(Addr,p1_mod,0xeca360)=spot_game;
  FIELD(Addr,human,0)=FIELD(Addr,ally,0)=spot_game+PLAYER_VT;
  FIELD(Addr,p1_mod,MOD_LOCAL_ID)=FIELD(Addr,human,0x38)=123;
  FIELD(Addr,ally,0x38)=UINT64_C(0x4246314400000001);
  test_supply();
  test_movement();
  test_aa();
  test_native_shrink();
  test_team_dispatch();
  test_team_response();
  return 0;
}
