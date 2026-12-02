/* gcc -O2 -Iproxy proxy/tests/vehicle_side_routes.c proxy/tests/gameplay_frame.S proxy/repair.S -o vehicle_side_routes.exe
   vehicle_side_routes.exe unpacked-rva-image.bin
   The stock local planner, collision and steering run against fixture geometry.
   Vehicle and route samples come from PID 48392 and PID 8884. */
#include <windows.h>
static ULONGLONG test_time;
static ULONGLONG test_clock(void) { return test_time; }
#define GetTickCount64 test_clock
#include "proxy.c"
#include <assert.h>

enum { POLL=0x933cb };
static unsigned driver=31;
enum Terrain { BRIDGE, MISSING_EDGE, SHALLOW_FLOOR_UNDER_WATER, NARROW, WALL, OUT_OF_BOUNDS, BLOCK_driverH };
static enum Terrain terrain;
static SpotVec from={-15.023f,44.687f,259.496f},goal={-40.307f,37.199f,224.847f};
static CrewSnapshot hull;
static BYTE *row;
static float ux,uz,grade,width;
static SpotVec grid_end;
static unsigned grids,turn_rays,edge_misses,center_rays;
static BYTE tls[0x4d240],player[0x2000];
static LocalLeg poll;
#define AT(t,p,off) (*(t *)((BYTE *)(p)+(off)))
enum { AX,CX,DX,R8,R9,R10,R11,SI,DI,BP,R12,R13,R14,R15,BX };
Addr frame_gpr[15],frame_entry,frame_roster,frame_manager;
float frame_xmm[16];
BYTE frame_branch;
extern void run_game_frame(void),frame_yes(void),frame_no(void);
static BYTE locals[0x400];

static void jump(unsigned offset,Addr fn) {
  BYTE *ip=(BYTE *)repair_mod+offset;
  memcpy(ip,"\xff\x25\0\0\0\0",6);
  memcpy(ip+6,&fn,sizeof(fn));
}

static float along(SpotVec p) { return (p.x-from.x)*ux+(p.z-from.z)*uz; }
static float across(SpotVec p) { return (p.x-from.x)*uz-(p.z-from.z)*ux; }
static float ground_y(SpotVec p) { return from.y+AT(float,&hull,0x64)+grade*along(p); }
static bool edge_gap(SpotVec p) {
  float l=along(p),w=across(p);
  return l>4.5f && l<8.5f && ((w>1.0f && w<2.5f) || w< -2.5f || terrain==BLOCK_driverH);
}
static int cast(const SpotVec *a,const SpotVec *b,SpotVec *hit,SpotVec *normal) {
  if (!hit) {
    assert(!normal);
    if (fabsf(a->x-b->x)+fabsf(a->z-b->z)>0.001f) {
      ++turn_rays;
      return terrain==WALL;
    }
    return 0; /* ceiling clearance */
  }
  assert(normal && a->y>b->y);
  float w=across(*a);
  if (fabsf(w)<0.02f) ++center_rays;
  bool gap=edge_gap(*a);
  if ((terrain==MISSING_EDGE || terrain==BLOCK_driverH || terrain==WALL || terrain==OUT_OF_BOUNDS ||
       terrain==NARROW) && gap) { ++edge_misses; return 0; }
  *hit=(SpotVec){a->x,ground_y(*a),a->z};
  float n=hypotf(1,grade);
  *normal=(SpotVec){-grade*ux/n,1/n,-grade*uz/n};
  return 1;
}
/* Native water surfaces use an origin/normal plus four clipping planes.
   56705..56767 registers these rows. AA840 queries them at each track sample. */
static void set_water(enum Terrain kind) {
  BYTE *water=(BYTE *)repair_mod+0xcb1910;
  memset(water,0,0xe0);
  AT(unsigned,repair_mod,0xcb1908)=kind==SHALLOW_FLOOR_UNDER_WATER ? 2 : kind==BRIDGE ? 1 : 0;
  for (unsigned i=0;i<AT(unsigned,repair_mod,0xcb1908);i++,water+=0x70) {
    AT(SpotVec,water,8)=((SpotVec){from.x,ground_y(from)+(kind==BRIDGE ? -8 : 1),from.z});
    AT(float,water,0x18)=1.0f;
    if (kind==BRIDGE) continue;
    float origin=from.x*ux+from.z*uz,lateral=from.x*uz-from.z*ux;
    float low=i ? -100 : 1.0f,high=i ? -2.5f : 2.5f;
    const float planes[4][4]={{ux,0,uz,-origin-4.5f},{-ux,0,-uz,origin+8.5f},
                              {uz,0,-ux,-lateral-low},{-uz,0,ux,lateral+high}};
    memcpy(water+0x20,planes,sizeof(planes));
    AT(unsigned,water,0x60)=4;
  }
}
static int grid(Addr query,const SpotVec *a,const SpotVec *b,float half_width) {
  assert(query==repair_mod+0xb61a0 && fabsf(a->y-ground_y(*a))<0.01f &&
         fabsf(half_width-width)<0.001f);
  grid_end=*b;
  ++grids;
  return terrain!=NARROW || fabsf(across(*b))<0.5f;
}
static BYTE area(unsigned bot,const SpotVec *a,const SpotVec *b,unsigned check) {
  assert(bot==driver && a && b && check==1);
  return terrain!=OUT_OF_BOUNDS || fabsf(across(*b))<0.5f;
}

static void bind_fixture_tls(unsigned slot,unsigned table_read) {
  assert(!memcmp((void *)(repair_mod+slot),"\x8b\x0d",2));
  memcpy((void *)(repair_mod+slot),"\x31\xc9\x90\x90\x90\x90",6);
  BYTE table[]={0x48,0x8d,0x05,0,0,0,0,0x90,0x90};
  int disp=0x320000-(table_read+7);
  memcpy(table+3,&disp,4);
  memcpy((void *)(repair_mod+table_read),table,sizeof(table));
}

static void setup_native(const char *image) {
  repair_mod=(Addr)VirtualAlloc(NULL,0x7300000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);
  FILE *f=fopen(image,"rb");
  assert(repair_mod && f && fread((void *)repair_mod,1,0x305000,f)==0x305000);
  fclose(f);
  BYTE *ip=(BYTE *)repair_mod+POLL;
  int disp; memcpy(&disp,ip+1,4);
  assert(ip[0]==0xe8 && POLL+5+disp==0x13e340);
  memcpy(ip-4,"\x48\x83\xec\x28",4);
  memcpy(ip+5,"\x48\x83\xc4\x28\xc3",5);
  poll=(LocalLeg)(ip-4);
  /* Replace the image's module TLS selector/table with an isolated table.
     Keep its query generation reads and comparison inside the local planner. */
  bind_fixture_tls(0x13e575,0x13e58a);
  bind_fixture_tls(0xd929a,0xd92a0);
  AT(Addr,repair_mod,0x320000)=(Addr)tls;
  tls[0x4d238]=1;
  jump(0x1d10a0,(Addr)hypotf);
  jump(0x66b0,(Addr)grid);
  jump(0xd5a50,(Addr)area);
  jump(0xb61a0,(Addr)cast);
  memcpy((void *)(repair_mod+0x40dd0),"\x8b\x01\xc3",3);
  memcpy((void *)(repair_mod+0xcf280),"\xb0\x01\xc3",3);
  const unsigned leaf[]={0x12eb0,0x15030,0x151160,0xc57e0};
  for (unsigned i=0;i<sizeof(leaf)/sizeof(*leaf);++i) AT(BYTE,repair_mod,leaf[i])=0xc3;
  AT(Addr,repair_mod,0xbb1c00+8*driver)=(Addr)player;
  AT(unsigned,repair_mod,0xbadc18)=driver+1;
  AT(unsigned,player,0x1c34)=1;
  AT(unsigned,repair_mod,MOD_GENERATION)=7;
  row=(BYTE *)(repair_mod+0x522d10+driver*0xf30);
  hull.entity=0x15e3a0f790ULL;
  hull.pos=from;
  AT(SpotVec,&hull,0x40)=((SpotVec){0.986f,0.118f,-0.115f});
  AT(SpotVec,&hull,0x60)=((SpotVec){-1.64f,-0.5f,-3.62f});
  AT(SpotVec,&hull,0x70)=((SpotVec){1.64f,2.1f,3.62f});
  width=1.64f+0.15f;
  float length=sqrtf(distance_xz2(from,goal));
  ux=(goal.x-from.x)/length;uz=(goal.z-from.z)/length;
  grade=(goal.y-ground_y(from))/length;
  assert(FlushInstructionCache(GetCurrentProcess(),(void *)repair_mod,0x305000));
}

static void reset(enum Terrain kind) {
  memset(row,0,0xf30);
  memset(route_reply+driver,0,sizeof(*route_reply));
  terrain=kind;
  set_water(kind);
  grids=turn_rays=edge_misses=center_rays=0;
  AT(Addr,row,0)=hull.entity;
  AT(unsigned,row,8)=7;
  AT(unsigned,row,0xdc0)=3;
  AT(int,row,0xc50)=10;
  AT(uint64_t,repair_mod,MOD_TICK)=1000;
  AT(uint64_t,row,0xdd0)=1180;
  repair_route_reply_calc(row,driver,1000,0);
}
static BYTE step(unsigned tick) {
  AT(uint64_t,repair_mod,MOD_TICK)=tick;
  return poll(driver,&hull,&from,&goal);
}

static void install(unsigned site) {
  for (unsigned i=0;i<R2_NHOOK;i++) if (repair_hooks[i].rva==site) {
    assert(gameplay_install(repair_mod,2,repair_hooks+i,1,"side route"));
    assert(AT(BYTE,repair_mod,site)==0xe9);
    return;
  }
  assert(!"missing site");
}

/* Run the native blocked-driver retry, then enter the existing drive hook
   with that actual row. No direct writes create the obstacle or expiry. */
static void stock_retry(unsigned tick) {
  Addr bp=(Addr)locals+0x100;
  memset(frame_gpr,0,sizeof(frame_gpr));
  memset(frame_xmm,0,sizeof(frame_xmm));
  AT(unsigned,bp,-0x74)=driver;
  AT(Addr,bp,-0x50)=(Addr)&hull;
  AT(float,bp,-0x7c)=from.x; AT(float,bp,-0x5c)=from.y; AT(float,bp,-0x78)=from.z;
  AT(SpotVec,bp,0)=from; AT(float,bp,-8)=from.z;
  frame_gpr[BP]=bp; frame_gpr[SI]=(Addr)row; frame_gpr[DI]=(Addr)&hull;
  frame_xmm[13]=4.12f;
  AT(uint64_t,repair_mod,MOD_TICK)=tick;
  repair_route_reply_calc(row,driver,tick-270,25);
  AT(int,row,0xc54)=25;
  AT(float,row,0xc44)=9.0f;
  AT(uint64_t,row,0xe88)=tick+20;
  frame_entry=repair_mod+0x95d5f; frame_branch=0; run_game_frame();
  assert(frame_branch && !AT(uint64_t,row,0xc54) && AT(uint64_t,row,0xc68)==tick+1);
  unsigned slot=(AT(unsigned,row,0xd3c)-1)%3;
  assert(AT(uint64_t,row,0xd18+8*slot)==tick+1350);
  frame_xmm[15]=0.15f; frame_xmm[3]=0;
  frame_entry=repair_mod+0x96002;frame_branch=0;run_game_frame();
  assert(frame_branch && frame_xmm[15]==0.15f); /* no change to this frame's throttle */
}

static void test_mark_v_retries(void) {
  driver=26;
  row=(BYTE *)(repair_mod+0x522d10+driver*0xf30);
  AT(Addr,repair_mod,0xbb1c00+8*driver)=(Addr)player;
  AT(Addr,repair_mod,0xbadbe8)=0x772288;
  hull.entity=0x15dda50630ULL;
  from=(SpotVec){8.316f,41.314f,331.728f};
  goal=(SpotVec){37.693f,43.684f,326.847f};
  hull.pos=from;
  AT(SpotVec,&hull,0x40)=((SpotVec){0.159f,0.287f,-0.945f});
  AT(SpotVec,&hull,0x60)=((SpotVec){-2.07f,-0.5f,-4.12f});
  AT(SpotVec,&hull,0x70)=((SpotVec){2.07f,2.5f,4.12f});
  width=2.07f+0.15f;
  float distance=sqrtf(distance_xz2(from,goal));
  ux=(goal.x-from.x)/distance; uz=(goal.z-from.z)/distance;
  grade=(goal.y-ground_y(from))/distance;
  install(0x96002);
  /* The adjacent steering block starts at 95f13. Use a five-byte branch
     there so both native blocks can run independently in the pivot fixture. */
  jump(0x310000,(Addr)frame_yes);
  AT(BYTE,repair_mod,0x95f0d)=0xe9;
  AT(int32_t,repair_mod,0x95f0e)=0x310000-0x95f12;
  jump(0x9600e,(Addr)frame_yes);
  AT(BYTE,repair_mod,0x110a80)=0xc3;
  assert(FlushInstructionCache(GetCurrentProcess(),(void *)repair_mod,0x305000));
  for (unsigned scenario=0;scenario<5;scenario++) {
    reset(scenario==1 ? WALL : BRIDGE);
    AT(int,row,0xc50)=14; AT(uint64_t,row,0xdd0)=0; AT(unsigned,row,0xdf8)=1;
    stock_retry(2000);
    assert(route_reply[driver].wall_retries==1 && AT(uint64_t,row,0xe88)==2020);
    if (scenario==2) row[0xd4d]=1;
    if (scenario==3) AT(unsigned,row,0xdf8)=0;
    if (scenario==4) hull.pos.x+=5;
    stock_retry(2390);
    if (scenario>=2) {
      assert(route_reply[driver].wall_retries==1 && AT(uint64_t,row,0xe88)==2410);
      if (scenario==4) hull.pos.x-=5;
      continue;
    }
    assert(route_reply[driver].wall_retries==2 && AT(uint64_t,row,0xe88)==2391);
    assert((step(2391)!=0)==(scenario==0) && turn_rays && grids==(scenario==0));
    assert(AT(uint64_t,row,0xd18)==3350 && AT(uint64_t,row,0xd20)==3740);
    assert(AT(int,row,0xc50)==14 && (row[0xd4f]!=0)==(scenario==0));
    if (scenario==0) {
      SpotVec end=AT(SpotVec,row,0x3c);
      float gain=distance-sqrtf(distance_xz2(end,goal));
      assert(gain>8 && route_reply[driver].short_leg);
      printf("Mark V repeated-retry fixture: native partial endpoint %.2fm closer to goal.\n",gain);
    }
  }
  puts("PASS: repeated full-route obstacle releases trigger one validated side attempt; traffic, moving hull and wall vetoes hold.");
}

/* Run the planner's real owner check and its driver's real -1 consumer. */
static void native_queue_reply(unsigned tick) {
  AT(uint64_t,repair_mod,MOD_TICK)=tick;
  frame_gpr[R13]=driver;
  frame_entry=repair_mod+0xb1a83; frame_branch=0; run_game_frame();
  assert(frame_branch && (int)frame_gpr[DI]==-1);
  frame_gpr[SI]=(Addr)row; frame_gpr[R15]=driver; frame_gpr[R14]=tick;
  frame_entry=repair_mod+0x93581; frame_branch=0; run_game_frame();
  assert(frame_branch && AT(uint64_t,row,0xc68)==tick+1);
}

static void test_rolls_royce_queue(void) {
  /* PID 8884, MP_Desert, driver 41 waited for goal 0 while the single
     shared planner ran for 59, 10 and 40. Its own request arrived at 701734 ms. */
  driver=41; row=(BYTE *)(repair_mod+0x522d10+driver*0xf30);
  AT(unsigned,repair_mod,0xbadc18)=driver+1;
  AT(Addr,repair_mod,0xbb1c00+8*driver)=(Addr)player;
  hull.entity=0x166afc25b0ULL;
  from=(SpotVec){-294.250f,142.878f,-1.388f}; goal=(SpotVec){-200.695f,152.240f,179.443f};
  hull.pos=from;
  AT(SpotVec,&hull,0x60)=((SpotVec){-1.03f,-0.5f,-2.48f});
  AT(SpotVec,&hull,0x70)=((SpotVec){1.03f,1.8f,2.48f});
  width=1.03f+0.15f;
  float length=sqrtf(distance_xz2(from,goal));
  ux=(goal.x-from.x)/length; uz=(goal.z-from.z)/length;
  grade=(goal.y-ground_y(from))/length;
  /* The pending status word is zero for both this driver and a different
     driver. The actual native return value is identical in the two cases. */
  AT(unsigned,repair_mod,0x613ecc)=0;
  jump(0xb27e6,(Addr)frame_yes); jump(0x936c0,(Addr)frame_yes);
  install(0x93581);
  for (unsigned scenario=0;scenario<8;++scenario) {
    reset(scenario==1 ? MISSING_EDGE : BRIDGE);
    memset(route_reply+driver,0,sizeof(*route_reply));
    AT(int,row,0xc50)=0; AT(uint64_t,row,0xdd0)=0;
    for (unsigned tick=1000;tick<1060;++tick) {
      AT(unsigned,repair_mod,0x613eb8)=scenario==2 ? driver : tick<1020 ? 59 : tick<1040 ? 10 : 40;
      if (scenario==3 && tick==1050) ++AT(int,row,0xc50);
      if (scenario==4 && tick>=1020 && tick<=1040) continue;
      if (tick==1030) assert(!step(tick));
      native_queue_reply(tick);
    }
    if (scenario==5) AT(unsigned,repair_mod,0x613eb8)=driver; /* acquired between polls */
    if (scenario==6) row[0xd4e]=1;
    if (scenario==7) ++AT(unsigned,row,0xdc0);
    int owner=AT(int,repair_mod,0x613eb8);
    assert((step(1060)!=0)==(scenario==0));
    assert(AT(int,repair_mod,0x613eb8)==owner && AT(uint64_t,row,0xc68)==1060);
    if (scenario==0) {
      SpotVec end=AT(SpotVec,row,0x3c);
      assert(AT(int,row,0xc54)==1 && row[0xd4f] && route_reply[driver].short_leg);
      assert(fabsf(length-sqrtf(distance_xz2(end,goal))-22.0f)<0.02f);
    } else {
      assert(!AT(int,row,0xc54));
      if (scenario==1) {
        assert(edge_misses);
        unsigned previous=grids;
        for (unsigned t=1060;t<1150;++t) {
          if (t==1090 || t==1120) assert(!step(t) && grids==previous);
          native_queue_reply(t);
        }
        assert(!step(1150) && grids>previous);
      } else assert(!grids);
    }
  }
  puts("PASS Rolls-Royce shared planner wait: native partial leg, unchanged owner, terrain veto, retry spacing and stale replies");
}

typedef struct { unsigned ms; SpotVec pos; float yaw,error,speed; } PivotSample;
static const PivotSample a7v_turn[]={
  {392359,{326.635f,84.277f,501.646f},-.405f,1.166f,.453f},
  {395375,{327.174f,84.409f,502.383f}, .071f,1.202f,.195f},
  {398359,{327.275f,84.513f,502.755f}, .316f,1.164f,.089f},
  {401484,{327.250f,84.589f,502.969f}, .509f,1.087f,.064f},
  {404484,{327.143f,84.664f,503.125f}, .681f,1.006f,.067f}
};
static float interpolate(float a,float b,float t) { return a+t*(b-a); }

static void test_a7v_turn(void) {
  /* PID 8884, MP_Fields. Feed recorded hull angles/positions on waypoint
     36/63 through the stock tracked-turn producer and yaw-rate controller. */
  driver=65; row=(BYTE *)(repair_mod+0x522d10+driver*0xf30);
  hull.entity=0x173005f530ULL;
  AT(SpotVec,&hull,0x60)=((SpotVec){-1.78f,-0.5f,-4.25f});
  AT(SpotVec,&hull,0x70)=((SpotVec){1.78f,2.5f,4.25f});
  BYTE (*tracked)(const char *)=(void *)(repair_mod+0x13c600);
  assert(tracked("Gameplay/Vehicles/GER_A7V/GER_A7V") && !tracked("Gameplay/Vehicles/GER_Romfell/GER_Romfell"));
  jump(0xb0a20,(Addr)cast); jump(0x960e5,(Addr)frame_no);
  assert(FlushInstructionCache(GetCurrentProcess(),(void *)repair_mod,0x305000));
  for (unsigned scenario=0;scenario<6;++scenario) {
    reset(scenario==3 ? WALL : BRIDGE);
    memset(vehicle_recovery+driver,0,sizeof(*vehicle_recovery));
    AT(int,row,0xc50)=13; AT(int,row,0xc54)=63; AT(int,row,0xc58)=36;
    AT(SpotVec,row,0x3c+36*sizeof(SpotVec))=((SpotVec){325.418f,84.941f,502.923f});
    row[0xc95]=1; row[0xd4e]=scenario==4;
    int direction=scenario==5 ? -1 : 1;
    unsigned assisted=0,reversed=0;
    unsigned tick=12000;
    for (unsigned i=0;i+1<sizeof(a7v_turn)/sizeof(*a7v_turn);++i) {
      const PivotSample *a=&a7v_turn[i],*b=a+1;
      for (unsigned j=0;j<90;++j,++tick) {
        float t=j/90.f;
        test_time=a->ms+(unsigned)(t*(b->ms-a->ms));
        float yaw=scenario==1 ? a7v_turn[0].yaw : interpolate(a->yaw,b->yaw,t)*direction;
        float error=interpolate(a->error,b->error,t)*direction;
        if (scenario==2) yaw=-yaw; /* rotation away from the requested direction */
        hull.pos=(SpotVec){interpolate(a->pos.x,b->pos.x,t),interpolate(a->pos.y,b->pos.y,t),
                           interpolate(a->pos.z,b->pos.z,t)};
        AT(SpotVec,&hull,0x20)=((SpotVec){cosf(yaw),0,sinf(yaw)});
        AT(SpotVec,&hull,0x40)=((SpotVec){-sinf(yaw),0,cosf(yaw)});
        AT(float,row,0xc3c)=interpolate(a->speed,b->speed,t);
        AT(uint64_t,repair_mod,MOD_TICK)=tick;
        Addr bp=(Addr)locals+0x100;
        AT(unsigned,bp,-0x74)=driver; AT(Addr,bp,-0x50)=(Addr)&hull;
        AT(float,bp,-0x54)=yaw; AT(float,bp,-0x58)=error;
        AT(float,bp,-0x10)=(b->ms-a->ms)/90000.f;
        AT(BYTE,bp,-0x80)=0;
        memset(frame_gpr,0,sizeof(frame_gpr)); memset(frame_xmm,0,sizeof(frame_xmm));
        frame_gpr[BP]=bp; frame_gpr[SI]=(Addr)row; frame_gpr[R13]=1;
        frame_xmm[11]=error;
        frame_entry=repair_mod+0x95891; frame_branch=0; run_game_frame();
        assert(frame_branch && frame_xmm[15]==(scenario==3 || scenario==4 ? 0 : 0.15f));
        frame_gpr[AX]=0;
        frame_entry=repair_mod+0x95f13; run_game_frame();
        assert(frame_branch==(scenario!=3 && scenario!=4));
        assisted+=frame_xmm[15]==0.15f && frame_xmm[10]==direction;
        reversed+=frame_xmm[15]<0;
      }
    }
    assert(turn_rays && (assisted>300)==(scenario==0 || scenario==5));
    assert((reversed>0)==(scenario==1 || scenario==2));
    assert(AT(int,row,0xc58)==36 && AT(int,row,0xc54)==63);
  }
  puts("PASS A7V recorded pivot: both turn directions, measured yaw, stalled/wrong-way recovery, collision and traffic vetoes");
}

int main(int argc,char **argv) {
  assert(argc==2);
  setup_native(argv[1]);
  reset(MISSING_EDGE);
  assert(!step(1001) && !step(1031) && !step(1061));
  assert(grids==3 && edge_misses==3 && center_rays && !turn_rays && !AT(uint64_t,row,0xc54));
  puts("Stock: 3 polls rejected the same line at the right wheel despite center support.");
  install(POLL);
  reset(BRIDGE);
  assert(step(1001) && !turn_rays && grids==1 && !edge_misses && AT(int,row,0xc54)==1);
  for (unsigned kind=MISSING_EDGE;kind<=BLOCK_driverH;kind++) {
    reset(kind);
    assert(!step(1001) && !step(1031) && !AT(uint64_t,row,0xc54));
    assert(turn_rays && route_reply[driver].failed_direct==1001);
    bool feasible=kind==MISSING_EDGE || kind==SHALLOW_FLOOR_UNDER_WATER;
    assert((step(1061)!=0)==feasible);
    assert(AT(int,row,0xc50)==10 && grids<=3);
    if (feasible) {
      SpotVec end=AT(SpotVec,row,0x3c);
      float progress=sqrtf(distance_xz2(from,goal))-sqrtf(distance_xz2(end,goal));
      assert(progress>9 && along(end)>12 && across(end)>12 && fabsf(end.y-ground_y(end))<0.001f);
      assert(row[0xd4f] && route_reply[driver].short_leg && AT(int,row,0xc54)==1);
      printf("Native accepted side waypoint, length %.2fm, %.2fm closer to goal.\n",
             sqrtf(distance_xz2(from,end)),progress);
    } else {
      assert(!AT(uint64_t,row,0xc54) && !row[0xd4f] && !AT(uint64_t,row,0xc80));
      assert(!step(1091) && route_reply[driver].failed_direct==1091);
    }
  }
  reset(MISSING_EDGE); assert(!step(1001)); row[0xea2]=1; assert(!step(1031) && !turn_rays);
  reset(MISSING_EDGE); assert(!step(1001)); row[0xea3]=1; assert(!step(1031) && !turn_rays);
  reset(MISSING_EDGE); assert(!step(1001)); row[0xd4d]=1; assert(!step(1031) && !turn_rays);
  reset(MISSING_EDGE); assert(!step(1001)); AT(unsigned,row,0xdc0)++; assert(!step(1031) && !turn_rays);
  reset(MISSING_EDGE); assert(!step(1001)); repair_route_reply_calc(row,driver,1015,-1); assert(!step(1031) && !turn_rays);
  reset(MISSING_EDGE); assert(!step(1001)); assert(!step(1180) && !turn_rays);
  puts("PASS: native three-track support, submerged bank, slope/bridge, turn, width, area and stale request checks.");
  test_mark_v_retries();
  test_rolls_royce_queue();
  test_a7v_turn();
}
