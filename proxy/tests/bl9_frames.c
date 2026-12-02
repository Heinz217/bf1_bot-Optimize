/* gcc -O2 -Iproxy proxy/tests/bl9_frames.c proxy/repair.S -o bl9_frames.exe
   bl9_frames.exe unpacked-rva-image.bin
   Runs the stock approach/boarding, target search, trajectory, aim and fire
   functions. The fixture supplies the world, navigation and engine services. */
#include "proxy.c"
#include <assert.h>

enum { BOT=0, FIRE=1018135856, YAW=0x3cb631f5, PITCH=0xd30e818e };
#define AT(type,base,offset) (*(type *)((BYTE *)(base)+(offset)))
static BYTE player[0x1e00], enemy_player[0x1e00], soldier[0x300], enemy[0x300];
static BYTE hull[0x80], seat[0x110], components[0x60], firing[0x240], component[0x130];
static Addr seats[]={ (Addr)seat };
static CrewSnapshot vehicle;
static SpotVec target, muzzle_direction={0,0,1};
static int clip=4, offered_seat;
static BYTE airborne, blocked, ready=1, enter_confirmed=1;
static unsigned selections,routes,enters,confirmed,rays,discharges,trigger_presses;
static float analog_fire;
static const char asset[]="Xpack1/Gameplay/Vehicles/GBR_BL9/GBR_BL9";
static const char field_gun[]="Gameplay/Vehicles/GER_FK_96/GER_FK_96";

static void redirect(Addr base,unsigned rva,Addr function) {
  BYTE *at=(BYTE *)(base+rva);
  memcpy(at,"\xff\x25\0\0\0\0",6);
  memcpy(at+6,&function,sizeof(function));
  assert(FlushInstructionCache(GetCurrentProcess(),at,14));
}
#define MOD(rva,fn) redirect(repair_mod,rva,(Addr)(fn))

static Addr read_ptr(Addr at) { return AT(Addr,at,0); }
static unsigned read_int(Addr at) { return AT(unsigned,at,0); }
static BYTE read_byte(Addr at) { return AT(BYTE,at,0); }
static int no_seat(void) { return -1; }
static BYTE no(void) { return 0; }
static BYTE yes(void) { return 1; }
static void ignore(void) {}
static unsigned config(const char *section,const char *key,unsigned fallback) {
  assert(!strcmp(section,"Bots"));
  if (!strcmp(key,"AimErrorPercent")) return 0;
  return (!strcmp(key,"Combat") || !strcmp(key,"Vehicles")) ? 1 : fallback;
}
static void log_event(const char *fmt,...) {
  char line[420];
  va_list args;
  va_start(args,fmt);
  vsnprintf(line,sizeof(line),fmt,args);
  va_end(args);
  if (!strncmp(line,"vehicle_approach_selected ",26) && strstr(line,"fixed=1")) ++selections;
  if (!strncmp(line,"vehicle_approach_route ",23)) ++routes;
  if (!strncmp(line,"vehicle_native_enter ",21) && strstr(line,"confirmed=1")) ++confirmed;
  if (!strncmp(line,"fixed_native_discharge ",23) && strstr(line,"before=4 after=3")) ++discharges;
}
static BYTE snapshot(Addr entity,CrewSnapshot *out) {
  if (entity!=(Addr)hull) return 0;
  *out=vehicle;
  return 1;
}
static BYTE target_state(Addr entity,unsigned observer_team,SpotVec *point,BYTE *air,float *radius) {
  if (entity!=(Addr)enemy || observer_team==2) return 0;
  *point=target; *air=airborne; *radius=1;
  return 1;
}
static BYTE weapon_state(Addr entry,Addr gunner,BYTE *out,BYTE mode) {
  assert(entry==(Addr)component && gunner==(Addr)seat && !mode);
  memset(out,0,0xc8);
  AT(Addr,out,0)=(Addr)component;
  AT(Addr,out,0x10)=(Addr)firing;
  AT(unsigned,out,0x20)=FIRE;
  AT(int,out,0x24)=clip;
  AT(SpotVec,out,0x34)=muzzle_direction;
  /* BF1_I_ShockOps GBR_BL9_Artillery_Firing and GBR_BL9_Artillery_Shell.
     These are the three descending scale samples returned by 0x103200. */
  AT(float,out,0x40)=60;
  AT(float,out,0x44)=17;
  const float keys[3][3]={{0.6f,1,88},{1,1,45},{1,1,0}};
  memcpy(out+0x58,keys,sizeof(keys));
  AT(unsigned,out,0xb8)=3;
  AT(float,out,0xbc)=-1.5f;
  AT(float,out,0xc0)=1.5f;
  return 1;
}
static BYTE ray(const SpotVec *from,const SpotVec *to,Addr source,Addr hit,float tolerance) {
  assert(source==(Addr)hull && (!hit || hit==(Addr)enemy) && tolerance>=0);
  assert(isfinite(from->y) && isfinite(to->y));
  ++rays;
  return !blocked;
}
static int navigation(Addr world,Addr callback,float x,float y,float z,
                      float gx,float gy,float gz,SpotVec *out,unsigned cap) {
  (void)callback; (void)x; (void)y; (void)z;
  assert(world==(Addr)hull && cap==128);
  *out=(SpotVec){gx,gy,gz};
  return 1;
}
static int eligible(Addr body,Addr entity) {
  assert(body==(Addr)soldier && entity==(Addr)hull);
  return offered_seat;
}
static BYTE enter(Addr who,Addr entity,unsigned index) {
  assert(who==(Addr)player && entity==(Addr)hull && !index && !AT(Addr,seat,0xa8));
  ++enters;
  if (enter_confirmed) {
    AT(Addr,player,0x1d38)=AT(Addr,player,0x1d58)=entity;
    AT(unsigned,player,0x1d30)=index;
    AT(Addr,seat,0xa8)=who;
  }
  return 1;
}
static BYTE weapon_ready(Addr gun) { assert(gun==(Addr)firing); return ready; }
static void enable(Addr input,unsigned key,BYTE on) {
  assert(input==repair_mod+0xbb27f0 && (key==FIRE || key==YAW || key==PITCH) && on);
}
static void analog(Addr input,unsigned key,float amount) {
  assert(input==repair_mod+0xbb27f0 && isfinite(amount));
  if (key==FIRE) analog_fire=amount;
}
static void digital(Addr input,unsigned key,BYTE on) {
  assert(input==repair_mod+0xbb27f0);
  if (key==FIRE && on) {
    assert(ready && clip>0 && analog_fire==1);
    ++trigger_presses;
    --clip;                         /* Simulated engine consumption. */
  }
}
static void game_service(unsigned rva,Addr fn) {
  assert(VirtualAlloc((void *)((spot_game+rva)&~(Addr)4095),4096,MEM_COMMIT,PAGE_EXECUTE_READWRITE));
  redirect(spot_game,rva,fn);
}

static void prepare(const char *raw_path) {
  repair_mod=(Addr)VirtualAlloc(NULL,0x7200000,MEM_RESERVE,PAGE_NOACCESS);
  spot_game=(Addr)VirtualAlloc(NULL,0x8c00000,MEM_RESERVE,PAGE_NOACCESS);
  assert(repair_mod && spot_game);
  assert(VirtualAlloc((void *)repair_mod,0xf00000,MEM_COMMIT,PAGE_EXECUTE_READWRITE));
  assert(VirtualAlloc((void *)(repair_mod+0x71b1000),0x3000,MEM_COMMIT,PAGE_READWRITE));
  FILE *raw=fopen(raw_path,"rb");
  assert(raw && fread((void *)repair_mod,1,0x300000,raw)==0x300000);
  fclose(raw);
  wcscpy(g_patchpath,L"patches/bf1bot_patches.txt");
  assert(load_patches());
  for (int i=0;i<g_npatch;i++) assert(patch_preflight((HMODULE)repair_mod,0xf00000,g_patches+i));
  assert(patch_commit((HMODULE)repair_mod));
  vehicle=(CrewSnapshot){.entity=(Addr)hull,.seats=(Addr)seats,.count=1};
  strcpy(vehicle.model,asset);
  AT(SpotVec,&vehicle,0x20)=(SpotVec){1,0,0};
  AT(SpotVec,&vehicle,0x30)=(SpotVec){0,1,0};
  AT(SpotVec,&vehicle,0x40)=(SpotVec){0,0,1};
  AT(Addr,hull,0x30)=(Addr)hull;
  AT(Addr,hull,0x38)=(Addr)components;
  components[8]=1;
  AT(Addr,components,0x20)=(Addr)component;
  AT(unsigned,player,0x1c34)=1;
  AT(Addr,player,0x1d18)=AT(Addr,player,0x1d58)=(Addr)soldier;
  AT(Addr,repair_mod,0xbadbe8)=AT(Addr,repair_mod,0xbadc00)=(Addr)hull;
  AT(BYTE,repair_mod,0x7f103c)=1;
  AT(Addr,repair_mod,0xeca360)=spot_game;
  AT(Addr,repair_mod,0xbb1c00)=(Addr)player;
  AT(unsigned,repair_mod,0xbadc18)=1;
  AT(CrewSnapshot,repair_mod,0xb85060)=vehicle;
  AT(unsigned,repair_mod,0xb80498)=1;
  AT(Addr,repair_mod,MOD_SOLDIER_ROWS)=(Addr)enemy_player;
  AT(Addr,repair_mod,MOD_SOLDIER_ROWS+8)=(Addr)enemy;
  AT(unsigned,repair_mod,MOD_SOLDIER_ROWS+0x1c)=2;
  AT(unsigned,repair_mod,MOD_SOLDIER_COUNT)=1;
  AT(unsigned,repair_mod,0xb7f4a8)=128; /* ray budget */
  MOD(0x413e0,read_ptr); MOD(0x40dd0,read_int); MOD(0x40d50,read_int); MOD(0x40c50,read_byte);
  MOD(0x9e360,config); MOD(0xc57e0,log_event);
  MOD(0x104060,snapshot); MOD(0x103200,weapon_state); MOD(0xdc3d0,target_state); MOD(0x80780,ray);
  MOD(0x81c60,no_seat); MOD(0xc8700,no); MOD(0xa7020,no);
  MOD(0xcf280,yes); MOD(0x9810,navigation); MOD(0x403f0,yes);
  MOD(0xe2a90,no); MOD(0x119990,ignore); MOD(0x117f70,ignore); MOD(0x1113e0,ignore);
  game_service(0x62f5a20,(Addr)eligible); game_service(0xd461d0,(Addr)enter);
  game_service(0x8beaac0,(Addr)weapon_ready); game_service(0x61b74e0,(Addr)enable);
  game_service(0x61d4080,(Addr)analog); game_service(0x61d3b70,(Addr)digital);
}

typedef BYTE (*Solve)(const CrewSnapshot *,unsigned,const BYTE *,const SpotVec *,
                      const SpotVec *,SpotVec *,float *,float *);
static bool solution(const char *model,const SpotVec *point,float *pitch) {
  BYTE gun[0xc8]; SpotVec out,stationary={0}; float flight=0;
  weapon_state((Addr)component,(Addr)seat,gun,0);
  CrewSnapshot copy=vehicle;
  strcpy(copy.model,model);
  return ((Solve)(repair_mod+0xd2010))(&copy,2,gun,point,&stationary,&out,&flight,pitch)!=0;
}
static int useful(void) {
  return ((int (*)(Addr,unsigned,unsigned))(repair_mod+0xd22d0))((Addr)hull,1,0);
}

int main(int argc,char **argv) {
  assert(argc==2);
  prepare(argv[1]);
  unsigned (*kind)(const char *)=(void *)(repair_mod+MOD_FIXED_KIND);
  unsigned (*vehicle_class)(const char *,const char *)=(void *)(repair_mod+0x7d6a0);
  BYTE (*board)(Addr,unsigned,const SpotVec *,float,BYTE *)=(void *)(repair_mod+0x6c400);
  BYTE (*operate)(Addr,unsigned,const CrewSnapshot *,unsigned,float)=(void *)(repair_mod+0x83ad0);
  target=(SpotVec){85,0,38};
  float pitch=0;
  assert(!kind(asset) && !solution(asset,&target,&pitch) && !useful());
  assert(gameplay_install(repair_mod,1,bl9_hooks,BL9_NHOOK,"test-bl9"));
  assert(kind(asset)==2 && kind("xpack1/gameplay/vehicles/gbr_bl9/gbr_bl9")==2 && vehicle_class(asset,NULL)==1);
  assert(!kind(NULL) && !kind("Xpack1/Gameplay/Vehicles/GBR_BL9/GBR_BL9_Static"));
  assert(kind(field_gun)==2 && kind("stationaryaa")==1 && kind("vickershmg")==3 && kind("barragebaloon")==4);
  assert(solution(asset,&target,&pitch) && pitch>0.88f && pitch<1.49f);
  assert(!solution(field_gun,&target,&pitch));
  SpotVec ahead={0,0,100};
  assert(solution(field_gun,&ahead,&pitch) && pitch<0.7854f);
  assert(solution(asset,&ahead,&pitch) && pitch>0.7854f);
  assert(!solution(asset,&(SpotVec){0,0,-100},&pitch));
  assert(!solution(asset,&(SpotVec){0,0,340},&pitch));
  assert(!solution(asset,&(SpotVec){NAN,0,0},&pitch));
  assert(useful()==1 && rays>=6);
  blocked=1; assert(!useful()); blocked=0;
  airborne=1; assert(!useful()); airborne=0;
  AT(unsigned,repair_mod,MOD_SOLDIER_ROWS+0x1c)=1; assert(!useful());
  AT(unsigned,repair_mod,MOD_SOLDIER_ROWS+0x1c)=2;
  AT(unsigned,repair_mod,0xb7f4a8)=0; assert(useful()==-1);
  AT(unsigned,repair_mod,0xb7f4a8)=128;
  puts("PASS stock class, enemy search, BL9 pitch curve, traverse, arc collision and ray budget");

  BYTE motion[0x20]={0};
  SpotVec approach_pos={0,0,-25}, board_pos={0,0,-1};
  AT(uint64_t,repair_mod,MOD_TICK)=60;
  assert(board((Addr)player,BOT,&approach_pos,0.033f,motion));
  assert(selections==1 && routes==1 && AT(float,motion,0)>0 && !enters);
  AT(uint64_t,repair_mod,MOD_TICK)=90;
  enter_confirmed=0;
  board((Addr)player,BOT,&board_pos,0.033f,motion);
  assert(enters==1 && !confirmed && !AT(Addr,repair_mod,0x7f38a0+0x10));
  AT(uint64_t,repair_mod,MOD_TICK)=120;
  enter_confirmed=1;
  assert(board((Addr)player,BOT,&board_pos,0.033f,motion));
  assert(enters==2 && confirmed==1 && AT(Addr,repair_mod,0x7f38a0+0x10)==(Addr)hull);
  puts("PASS stock candidate, navigation, movement, native seat request and occupant confirmation");

  BYTE *input=(BYTE *)(repair_mod+0xbb27f0);
  input[0x4dc]=0xff;
  AT(uint64_t,repair_mod,MOD_TICK)=150;
  operate((Addr)player,BOT,&vehicle,0,0.033f);
  float yaw=AT(float,input,0x4f0);
  pitch=AT(float,input,0x4f4);
  assert((AT(unsigned,input,0x4d0)&1) && input[0x4dc]==0xfc);
  assert(fabsf(yaw+atan2f(target.x,target.z))<0.01f && pitch>0.88f && !trigger_presses);
  muzzle_direction=(SpotVec){-sinf(yaw)*cosf(pitch),sinf(pitch),cosf(yaw)*cosf(pitch)};
  /* Let native aim dwell on the same target while the game reports reloading. */
  ready=0;
  unsigned tick=151;
  for (;tick<=180;++tick) {
    AT(uint64_t,repair_mod,MOD_TICK)=tick;
    operate((Addr)player,BOT,&vehicle,0,0.033f);
    assert(!trigger_presses && !analog_fire);
  }
  ready=1;
  for (;tick<=210 && !trigger_presses;++tick) {
    AT(uint64_t,repair_mod,MOD_TICK)=tick;
    operate((Addr)player,BOT,&vehicle,0,0.033f);
  }
  assert(trigger_presses==1 && clip==3);
  ready=0;
  AT(uint64_t,repair_mod,MOD_TICK)=tick;
  operate((Addr)player,BOT,&vehicle,0,0.033f);
  assert(discharges==1 && trigger_presses==1 && !analog_fire);
  puts("PASS stock fixed seat tick, indirect aim input, alignment, readiness, trigger and discharge readback");
  return 0;
}
