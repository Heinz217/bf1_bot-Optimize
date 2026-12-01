/* Host-only synthetic run, never loaded by the game. */
#include "../proxy/proxy.c"
#include <assert.h>

static unsigned char context[0x80], manager[0x300], actors[3][0x1d80];
static unsigned char soldiers[2][0x240], vehicles[2][0x240], hp[3][0x38], comp[0x130], data[0xd0], collection[24];
static unsigned char seat[0xb0], sensor[72];
static Addr roster[3], entries[1], chosen;
static SpotVec origin={0,0,0}, dest={24,0,0};
static Addr ray_target;
static int accepts, infantry_gate=1, native_rays=1, fresh=1, aa=1, vehicle_team=2;
static unsigned char *region(size_t n) { return VirtualAlloc(NULL,n,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE); }
static void wptr(Addr a, Addr v) { memcpy((void *)a,&v,sizeof(v)); }
static void wint(Addr a, unsigned v) { memcpy((void *)a,&v,sizeof(v)); }
static void wfloat(Addr a, float v) { memcpy((void *)a,&v,sizeof(v)); }
static void jumpto(Addr a, Addr p) {
  memcpy((void *)a,"\xff\x25\x00\x00\x00\x00",6);
  wptr(a+6,p);
  FlushInstructionCache(GetCurrentProcess(),(void *)a,14);
}
static Addr member(void *p, unsigned off) { return (Addr)p+off; }
static void mock_reset(unsigned gen, Addr target) {
  wptr(spot_mod+MOD_TICK,400+gen);
  wint(spot_mod+MOD_GENERATION,gen);
  memset(comp,0,sizeof(comp));
  chosen=target;
  wptr(member(comp,0),spot_game+SPOT_COMPONENT_VT);
  wptr(member(comp,8), (Addr)collection);
  wptr(member(comp,16),(Addr)data);
  wptr(member(comp,0x78),member(comp,0x98));
  wptr(member(comp,0x80),member(comp,0x98));
  wptr(target+0x38,(Addr)collection);
}
static Addr mock_find(Addr target,Addr type) {
  assert(type==spot_game+SPOT_TYPEINFO);
  return target==chosen ? (Addr)comp : 0;
}
static void mock_spot(Addr c,Addr player) {
  assert(c==(Addr)comp && player==(Addr)actors[1]);
  ++accepts;
  wfloat(c+0x70,6.0f);
  wint(c+0x74,1);
}
static uintptr_t mock_scan(Addr p,unsigned i,const SpotVec *a,const SpotVec *b,float head) {
  assert(p==(Addr)actors[1] && i==1 && a==&origin && b==&origin && head==0.5f);
  Addr r=spot_mod+MOD_COMBAT+504;
  wptr(r,(Addr)actors[2]);wptr(r+8,(Addr)soldiers[1]);
  wptr(r+0x50,spot_ptr(spot_mod+MOD_TICK)-(fresh?0:1));
  wint(r+0x5c,(unsigned)infantry_gate);
  memcpy((void *)(r+384),&dest,sizeof(dest));
  return 0x1122334455667788ull;
}
static bool mock_ray(const SpotVec *a,const SpotVec *b,Addr self,Addr target,float tolerance) {
  assert(a==&origin && b==&dest && self==(Addr)vehicles[0] && target==ray_target && tolerance==2.5f);
  return native_rays!=0;
}
static unsigned char mock_cached(Addr s,const SpotVec *a,const SpotVec *b,Addr self,Addr target,Addr arg,float tol) {
  assert(s==(Addr)sensor && arg==0x4200);
  wptr(s+56,spot_ptr(spot_mod+MOD_TICK)-(fresh?0:1));
  return mock_ray(a,b,self,target,tol);
}
static float mock_hp(Addr p) { assert(p==(Addr)hp[2]); return 100.0f; }
static unsigned char mock_vehicle(Addr p,void *out) {
  assert(p==(Addr)vehicles[1]);
  wint(member(out,20),vehicle_team);
  memcpy((char *)out+0x80,"mock",5);
  return 1;
}
static unsigned mock_fixed(const char *s) { assert(!strcmp(s,"mock"));return aa; }
static void infantry(void) { assert(spot_after_scan((Addr)actors[1],1,&origin,&origin,0.5f)==0x1122334455667788ull); }
static bool turret(void) { return spot_after_ray(&origin,&dest,(Addr)vehicles[0],ray_target,2.5f); }
static bool cached(void) {return spot_after_cached_ray((Addr)sensor,&origin,&dest,(Addr)vehicles[0],ray_target,0x4200,2.5f);}

static void config_value(const char *ini,const char *key,const char *value) {
  assert(WritePrivateProfileStringA("bf1bot",key,value,ini));
}

static void test_noop_patch(void) {
  unsigned char *image=region(0x1000);
  assert(image);
  ((IMAGE_DOS_HEADER *)image)->e_lfanew=0x100;
  ((IMAGE_NT_HEADERS *)(image+0x100))->OptionalHeader.SizeOfImage=0x1000;
  PATCH patch={.rva=0x280,.expect={0x0f,0x2f,0x35,0x2a,0x66,0x15,0x00},
               .mask={1,1,1,1,1,1,1},.repl={0x0f,0x2f,0x35,0x2a,0x66,0x15,0x00},
               .hasrepl={1,1,1,1,1,1,1},.len=7};
  memcpy(image+patch.rva,patch.expect,patch.len);
  assert(apply_one((HMODULE)image,&patch,0)==1 && patch.applied==2);
  assert(apply_one((HMODULE)image,&patch,1)==1 && patch.applied==2);
  assert(!memcmp(image+patch.rva,patch.repl,patch.len));
  assert(VirtualFree(image,0,MEM_RELEASE));
}

static void test_spot_config(void) {
  char temp[MAX_PATH], ini[MAX_PATH];
  DWORD n=GetTempPathA(sizeof(temp),temp);
  assert(n && n<sizeof(temp) && GetTempFileNameA(temp,"spt",0,ini));
  spot_load_config(ini);
  assert(!spot_enabled && spot_ranges[SPOT_INF]==175.0f &&
         spot_ranges[SPOT_VEH]==425.0f && spot_ranges[SPOT_AA]==500.0f);
  assert(spot_bot_cooldown_ms==6000 && spot_target_cooldown_ms==7500);
  config_value(ini,"enable_auto_spot","1");
  spot_load_config(ini);
  assert(spot_enabled && spot_ranges[SPOT_INF]==175.0f && spot_bot_cooldown_ms==6000);

  config_value(ini,"spot_infantry_range_m","-25");
  config_value(ini,"spot_vehicle_range_m","900");
  config_value(ini,"spot_aa_range_m","999999999999999999");
  config_value(ini,"spot_bot_cooldown_ms","1");
  config_value(ini,"spot_target_cooldown_ms","35000");
  spot_load_config(ini);
  assert(spot_ranges[SPOT_INF]==30.0f && spot_ranges[SPOT_VEH]==800.0f &&
         spot_ranges[SPOT_AA]==1000.0f);
  assert(spot_bot_cooldown_ms==1000 && spot_target_cooldown_ms==30000);
  config_value(ini,"spot_infantry_range_m","invalid");
  spot_load_config(ini);
  assert(spot_ranges[SPOT_INF]==175.0f);

  config_value(ini,"spot_infantry_range_m","120");
  config_value(ini,"spot_vehicle_range_m","640");
  config_value(ini,"spot_aa_range_m","350");
  config_value(ini,"spot_bot_cooldown_ms","2200");
  config_value(ini,"spot_target_cooldown_ms","4100");
  spot_load_config(ini);
  assert(DeleteFileA(ini));
  assert(spot_near(origin,(SpotVec){120,0,0},SPOT_INF));
  assert(!spot_near(origin,(SpotVec){121,0,0},SPOT_INF));
  assert(spot_near(origin,(SpotVec){350,0,0},SPOT_AA));
  assert(!spot_near(origin,(SpotVec){351,0,0},SPOT_AA));

  int before=accepts;
  ray_target=(Addr)vehicles[1];
  mock_reset(9,ray_target);
  aa=0;
  dest.x=641;
  assert(turret() && accepts==before);
  dest.x=640;
  assert(turret() && accepts==before+1);  /* Mounted prefilter uses the greatest configured range. */

  memset(spot_bot_until,0,sizeof(spot_bot_until));
  memset(spot_recent,0,sizeof(spot_recent));
  memset(spot_priority_until,0,sizeof(spot_priority_until));
  wfloat(member(comp,0x70),0.0f);
  spot_apply((Addr)actors[1],1,chosen,SPOT_VEH,origin,(SpotVec){641,0,0},10000);
  assert(accepts==before+1);
  spot_apply((Addr)actors[1],1,chosen,SPOT_VEH,origin,dest,10000);
  assert(accepts==before+2 && spot_bot_until[1]==12200 && spot_recent[0].until==14100);
  assert(!spot_cooldown(0x1234000,1,SPOT_VEH,12199));
  assert(spot_cooldown(0x1234000,1,SPOT_VEH,12200));
  assert(!spot_cooldown(chosen,2,SPOT_VEH,14099));
  assert(spot_cooldown(chosen,2,SPOT_VEH,14100));
  puts("INI defaults, clamping, custom mounted range and configured cooldowns OK");
}

int main(void) {
  InitializeCriticalSection(&g_logcs);
  strcpy(g_logpath,"spot-unit.log");
  Addr loaded=(Addr)region(0x110000);
  assert(loaded);
  for (unsigned i=0;i<SPOT_NHOOK;i++)memcpy((void *)(loaded+spot_hooks[i].rva),spot_hooks[i].expect,5);
  *(unsigned char *)(loaded+spot_hooks[2].rva)=0xcc;
  assert(!spot_install_hooks(loaded));
  for (unsigned i=0;i<2;i++)assert(spot_bytes(loaded+spot_hooks[i].rva,spot_hooks[i].expect,5));
  *(unsigned char *)(loaded+spot_hooks[2].rva)=0xe8;
  assert(spot_install_hooks(loaded));
  FILE *f=fopen("spot-relays.txt","w");
  assert(f);
  for (unsigned i=0;i<SPOT_NHOOK;i++) {
    Addr at=loaded+spot_hooks[i].rva;
    int32_t disp;
    assert(spot_read(at+1,&disp,sizeof(disp)));
    assert(spot_bytes(at,spot_hooks[i].applied,5));
    Addr relay=at+5+(intptr_t)disp;
    assert(spot_bytes(relay,"\xff\x25\x00\x00\x00\x00",6));
    assert(spot_ptr(relay+6)==spot_hooks[i].dest);
    MEMORY_BASIC_INFORMATION page;
    assert(VirtualQuery((void *)relay,&page,sizeof(page)) && page.Protect==PAGE_EXECUTE_READ);
    fprintf(f,"%X %llX %llX",spot_hooks[i].rva,(unsigned long long)at,(unsigned long long)relay);
    for (unsigned j=0;j<5;j++) fprintf(f," %02X",((unsigned char *)at)[j]);
    for (unsigned j=0;j<14;j++) fprintf(f," %02X",((unsigned char *)relay)[j]);
    fputc('\n',f);
  }
  fclose(f);
  puts("relay preflight writes zero bytes on one EXPECT mismatch; 3 RX call relays OK");

  spot_game=(Addr)region(0x4000000);spot_mod=(Addr)region(0xf00000);
  assert(spot_game && spot_mod);
  spot_engine=1;
  wptr(spot_game+GAME_CONTEXT,(Addr)context);
  wptr(spot_game+SERVER_WORLD,0x10000);
  wptr(member(context,104),(Addr)manager);
  wint(member(manager,16),3);
  wptr(member(manager,0x2c0),(Addr)roster);
  wptr(spot_mod+MOD_LOCAL_ID,0xcdef);
  wfloat(member(data,0x84),6);
  for (unsigned i=0;i<3;++i) {
    roster[i]=(Addr)actors[i];
    wptr(member(actors[i],0),spot_game+PLAYER_VT);
    wptr(member(actors[i],0x38),i?0x4246314400000000ull+i:0xcdef);
    wint(member(actors[i],0x1d08),i);
    wint(member(actors[i],0x1c34),i==2?2:1);
  }
  for (unsigned i=0;i<2;++i) {
    wptr(member(actors[i+1],0x1d18),(Addr)soldiers[i]);
    wptr(member(actors[i+1],0x1d58),(Addr)soldiers[i]);
    wptr(member(soldiers[i],0),spot_game+SOLDIER_VT);
    wptr(member(soldiers[i],0x210),(Addr)hp[i]);wptr(member(hp[i],0),spot_game+SOLDIER_HP_VT);
    wfloat(member(hp[i],0x20),100.0f);
    wptr(member(vehicles[i],0),spot_game+VEHICLE_VT);
    wptr(member(vehicles[i],0x210),(Addr)hp[2]);
  }
  wptr(member(hp[2],0),spot_game+VEHICLE_HP_VT);
  wptr(spot_game+VEHICLE_HP_VT+0xf0,spot_game+VEHICLE_HP);
  wptr(spot_game+SOLDIER_VT+0x118,spot_game+FIND_COMPONENT);
  wptr(spot_game+VEHICLE_VT+0x118,spot_game+FIND_COMPONENT);
  entries[0]=(Addr)seat;wptr(member(seat,0xa8),(Addr)actors[1]);
  wptr(member(vehicles[0],0x1c0),(Addr)entries);wptr(member(vehicles[0],0x1c8),(Addr)(entries+1));
  jumpto(spot_mod+MOD_SCAN,(Addr)mock_scan);jumpto(spot_mod+MOD_RAY,(Addr)mock_ray);
  jumpto(spot_mod+MOD_CACHED_RAY,(Addr)mock_cached);jumpto(spot_mod+MOD_VEHICLE,(Addr)mock_vehicle);
  jumpto(spot_mod+MOD_FIXED_KIND,(Addr)mock_fixed);jumpto(spot_game+VEHICLE_HP,(Addr)mock_hp);
  jumpto(spot_game+ACTIVE_SPOT,(Addr)mock_spot);jumpto(spot_game+FIND_COMPONENT,(Addr)mock_find);

  mock_reset(1,(Addr)soldiers[1]);infantry();infantry();
  assert(accepts==1 && spot_count[SPOT_INF]==1 && spot_int(member(comp,0x74))==1);
  mock_reset(2,(Addr)soldiers[1]);infantry_gate=0;infantry();assert(accepts==1);
  infantry_gate=0x101;infantry();assert(accepts==1);
  infantry_gate=1;fresh=0;infantry();assert(accepts==1);
  fresh=1;dest.x=176;infantry();assert(accepts==1);
  dest.x=170;wfloat(member(hp[1],0x20),0);infantry();assert(accepts==1);
  wfloat(member(hp[1],0x20),100);wint(member(actors[2],0x1c34),1);infantry();assert(accepts==1);
  wint(member(actors[2],0x1c34),2);infantry();assert(accepts==2);
  puts("infantry LOS, stale, deferred, range, dead, team, generation and per-bot/enemy throttles OK");

  ray_target=(Addr)vehicles[1];
  mock_reset(3,ray_target);wptr(member(actors[1],0x1d58),(Addr)vehicles[0]);
  native_rays=0;dest.x=480;assert(!turret() && accepts==2);
  native_rays=1;assert(turret() && accepts==3 && spot_count[SPOT_AA]==1);
  mock_reset(4,(Addr)vehicles[1]);dest.x=501;assert(turret() && accepts==3);
  aa=0;dest.x=426;assert(turret() && accepts==3);
  dest.x=425;vehicle_team=0;assert(turret() && accepts==3);
  vehicle_team=2;fresh=0;assert(cached() && accepts==3);
  fresh=1;wint(spot_mod+MOD_SIGHT_DEFERRED,1);assert(cached() && accepts==3);
  wint(spot_mod+MOD_SIGHT_DEFERRED,0);assert(cached() && accepts==4 && spot_count[SPOT_VEH]==1);
  mock_reset(5,(Addr)vehicles[1]);wptr(member(comp,8),0x20000);assert(turret() && accepts==4);
  mock_reset(6,(Addr)vehicles[1]);wint(member(comp,0x74),2);assert(turret() && accepts==4);
  mock_reset(7,(Addr)vehicles[1]);wptr(spot_game+SERVER_WORLD,0);assert(turret() && accepts==4);
  puts("mounted LOS, AA/vehicle range and priority, neutral, stale ray, destroyed component, squad and unload OK");

  mock_reset(8,(Addr)soldiers[1]);wptr(spot_game+SERVER_WORLD,0x10000);
  ray_target=(Addr)soldiers[1];
  wint(spot_mod+MOD_SOLDIER_COUNT,1);
  wptr(spot_mod+MOD_SOLDIER_ROWS,(Addr)actors[2]);
  wptr(spot_mod+MOD_SOLDIER_ROWS+8,ray_target);
  dest.x=176;assert(turret() && accepts==4);
  dest.x=172;assert(turret() && accepts==5 && spot_count[SPOT_INF]==3);
  puts("mounted infantry spot at 172 m with native LOS; 176 m excluded");

  ULONGLONG now=GetTickCount64();
  memset(spot_bot_until,0,sizeof(spot_bot_until)); memset(spot_recent,0,sizeof(spot_recent));
  spot_priority_until[SPOT_INF]=0;
  spot_bot_until[1]=now+6000;spot_recent[0]=(SpotRecent){chosen,now+7500};
  assert(!spot_cooldown(0x1234000,1,SPOT_INF,now+5999));
  assert(!spot_cooldown(chosen,2,SPOT_INF,now+7499));
  assert(spot_cooldown(chosen,1,SPOT_INF,now+7500));
  spot_summary_at=now;spot_frame(now);
  assert(!spot_count[0] && !spot_count[1] && !spot_count[2]);
  puts("cooldown boundaries and 30-second summary OK");
  test_noop_patch();
  test_spot_config();
  return 0;
}

