/* Called on the offline server's roster tick and the stock deployment / team paths. */
enum { P1_SEAT=1, P1_DEPLOY=2, P1_TEAM=4 };
static unsigned p1_features, deploy_grace_ms, team_match_limit;
static Addr p1_mod;

static bool playing_team(unsigned team) { return team==1 || team==2; }
static bool local_identity(Addr player) {
  if (!player || spot_ptr(player)!=spot_game+PLAYER_VT) return false;
  Addr id=spot_ptr(player+0x38);
  if (!id || (id>>8)==(UINT64_C(0x4246314400000000)>>8)) return false;
  Addr local=spot_ptr(p1_mod+MOD_LOCAL_ID);
  return local ? id==local : ((CrewPredicate)(p1_mod+0xde380))(player)!=0;
}

/* The caller passes the server's slot array. Revalidate the cached slot on every use. */
static Addr roster_local(Addr roster, unsigned count, ULONGLONG now) {
  static unsigned slot;
  static ULONGLONG next_scan;
  if (!roster || !count || count>255) return 0;
  Addr p=slot<count ? spot_ptr(roster+slot*sizeof(Addr)) : 0;
  if (p && local_identity(p) && spot_int(p+0x1d08)==slot) return p;
  if (now<next_scan) return 0;
  next_scan=now+250;
  Addr players[255];
  if (!spot_read(roster,players,count*sizeof(Addr))) return 0;
  for (unsigned i=0;i<count;++i)
    if (players[i] && local_identity(players[i]) && spot_int(players[i]+0x1d08)==i) {
      slot=i;
      return players[i];
    }
  return 0;
}

/* A bot's identity encodes its one-based index into the mod's owned roster. */
static int owned_bot(Addr p, unsigned team) {
  if (!p || p==UINTPTR_MAX || spot_ptr(p)!=spot_game+PLAYER_VT || spot_int(p+0x1c34)!=team) return -1;
  Addr id=spot_ptr(p+0x38);
  unsigned index=(unsigned)(id&255)-1;
  unsigned count=spot_int(p1_mod+0xbadc18);
  if ((id&~(Addr)255)!=UINT64_C(0x4246314400000000) || count>254 || index>=count ||
      spot_ptr(p1_mod+0xbb1c00+8*index)!=p) return -1;
  return (int)index;
}

typedef SHORT (WINAPI *KeyStateFn)(int);
typedef HWND (WINAPI *ForegroundFn)(void);
typedef DWORD (WINAPI *WindowProcessFn)(HWND,LPDWORD);
static KeyStateFn key_state;
static ForegroundFn foreground;
static WindowProcessFn window_process;
static void configure_seat_input(void) {
  HMODULE ui=GetModuleHandleW(L"user32.dll");
  if (!ui) return;
  key_state=(KeyStateFn)GetProcAddress(ui,"GetAsyncKeyState");
  foreground=(ForegroundFn)GetProcAddress(ui,"GetForegroundWindow");
  window_process=(WindowProcessFn)GetProcAddress(ui,"GetWindowThreadProcessId");
}

/* Ignore held keys across focus, level and vehicle changes. F1 wins simultaneous presses. */
static unsigned seat_keys(Addr *active_vehicle) {
  static Addr previous_vehicle;
  static unsigned held;
  DWORD pid=0;
  Addr vehicle=*active_vehicle;
  if (vehicle && !key_state) configure_seat_input();
  if (vehicle && foreground && window_process && key_state)
    window_process(foreground(),&pid);
  if (pid!=GetCurrentProcessId() || (key_state(VK_MENU)&0x8000) ||
      (key_state(VK_CONTROL)&0x8000) || (key_state(VK_SHIFT)&0x8000)) vehicle=0;
  *active_vehicle=vehicle;
  unsigned down=0;
  if (vehicle)
    for (int i=0;i<8;++i) if (key_state(VK_F1+i)&0x8000) down|=1u<<i;
  unsigned pressed=vehicle && vehicle==previous_vehicle ? down&~held : 0;
  held=down;
  previous_vehicle=vehicle;
  return pressed;
}

typedef struct {
  Addr player, vehicle, bot;
  unsigned from, to;
  ULONGLONG expires, retry_at;
} SeatRequest;
static SeatRequest seat_request;

static void player_seat(Addr player, Addr vehicle, unsigned keys, ULONGLONG now) {
  SeatRequest *r=&seat_request;
  if (r->vehicle && (r->vehicle!=vehicle || r->player!=player || now>=r->expires)) *r=(SeatRequest){0};
  if (!vehicle || (!keys && !r->vehicle)) return;
  /* The vehicle reader writes 0x160 bytes, including fields after CrewSnapshot. */
  union { CrewSnapshot crew; BYTE native[0x160]; } snapshot={0};
  CrewSnapshot *v=&snapshot.crew;
  unsigned team=spot_int(player+0x1c34), from=spot_int(player+0x1d30);
  if (!playing_team(team) || !seat_engine_ready() ||
      !((BYTE (*)(Addr,void *))(p1_mod+MOD_VEHICLE))(vehicle,&snapshot) ||
      v->entity!=vehicle || !v->seats || v->count>64 || from>=v->count ||
      seat_occupant(v,from)!=player) { *r=(SeatRequest){0}; return; }
  if (keys) {
    *r=(SeatRequest){0};
    unsigned to=(unsigned)__builtin_ctz(keys);
    if (to>=v->count || to==from) return;
    Addr bot=seat_occupant(v,to);
    int index=owned_bot(bot,team);
    if (index<0 || spot_ptr(bot+0x1d38)!=vehicle || spot_int(bot+0x1d30)!=to) return;
    *r=(SeatRequest){.player=player,.vehicle=vehicle,.bot=bot,.from=from,.to=to,.expires=now+1200};
    /* Move to an empty passenger seat if possible. On a full vehicle issue the
       same exit input as vehicle_native_exit_request, once, and await the seat. */
    NativeSeatEnter enter=(NativeSeatEnter)(spot_game+0xd461d0);
    bool moved=false;
    for (unsigned i=1;i<v->count;++i) if (i!=to && seat_occupant(v,i)==0) {
      enter(bot,vehicle,i);
      moved=seat_occupant(v,i)==bot;
      break;
    }
    if (!moved && seat_occupant(v,to)==bot)
      ((void (*)(unsigned,unsigned))(p1_mod+0xa5820))((unsigned)index,0x5bdca916);
  }
  if (r->to>=v->count) { *r=(SeatRequest){0}; return; }
  Addr occupant=seat_occupant(v,r->to);
  if (from==r->from && occupant==r->bot) return;
  if (from==r->from && !occupant) {
    if (now<r->retry_at) return;
    r->retry_at=now+150;
    NativeSeatEnter enter=(NativeSeatEnter)(spot_game+0xd461d0);
    enter(player,vehicle,r->to);
    if (seat_occupant(v,r->to)==player && spot_int(player+0x1d30)==r->to)
      plog("p1_seat from=%u to=%u confirmed=1",from,r->to);
    else return;
  }
  *r=(SeatRequest){0};
}

typedef struct { Addr point; ULONGLONG since; bool available, reported; } DeployPoint;
static DeployPoint deploy_points[64];
static unsigned deploy_team;
static Addr deploy_world;
static unsigned deploy_generation;
static ULONGLONG next_census;
static bool point_grace(DeployPoint *s, Addr point, bool available, ULONGLONG now) {
  if (s->point!=point || s->available!=available)
    *s=(DeployPoint){.point=point,.since=now,.available=available};
  return available && now-s->since<deploy_grace_ms;
}

enum { DEPLOY_ROWS=0xa00770, DEPLOY_STRIDE=0x310, DEPLOY_COUNT=0x901788 };
static DeployPoint *deploy_point(Addr point) {
  DeployPoint *empty=NULL;
  for (unsigned i=0;i<64;++i) {
    if (deploy_points[i].point==point) return &deploy_points[i];
    if (!empty && !deploy_points[i].point) empty=&deploy_points[i];
  }
  return empty;
}
static bool point_available(Addr point, BYTE enabled) {
  Addr handle, reservation;
  return enabled && spot_read(point+0x328,&handle,sizeof(handle)) &&
         (!handle || (spot_read(handle,&reservation,sizeof(reservation)) && !reservation));
}
static void observe_deploy(Addr world, unsigned generation, unsigned team, ULONGLONG now) {
  if (world!=deploy_world || generation!=deploy_generation || team!=deploy_team) {
    memset(deploy_points,0,sizeof(deploy_points));
    deploy_world=world; deploy_generation=generation; deploy_team=team; next_census=0;
  }
  if (!team || now<next_census) return;
  next_census=now+100;
  unsigned count=spot_int(p1_mod+DEPLOY_COUNT);
  if (count>64 || spot_int(p1_mod+0xa0cb70)!=generation) return;
  Addr current[64]={0};
  for (unsigned i=0;i<count;++i) {
    Addr row=p1_mod+DEPLOY_ROWS+i*DEPLOY_STRIDE, point=spot_ptr(row);
    if (point && spot_int(row+8)==team) current[i]=point;
  }
  for (unsigned i=0;i<64;++i) if (deploy_points[i].point) {
    unsigned j=0;
    while (j<count && current[j]!=deploy_points[i].point) ++j;
    if (j==count) deploy_points[i]=(DeployPoint){0};
  }
  for (unsigned i=0;i<count;++i) if (current[i]) {
    BYTE enabled=0;
    DeployPoint *s=deploy_point(current[i]);
    if (s && spot_read(current[i]+0x2bc,&enabled,1))
      point_grace(s,current[i],point_available(current[i],enabled),now);
  }
}

/* Both planners call the same native enabled-byte reader before testing reservations. */
static BYTE player_deploy_enabled(Addr address, Addr row) {
  BYTE enabled=((BYTE (*)(Addr))(p1_mod+0x40c50))(address);
  Addr index=(row-(p1_mod+DEPLOY_ROWS))/DEPLOY_STRIDE;
  if (!deploy_team || index>=64 || spot_int(row+8)!=deploy_team ||
      spot_int(p1_mod+0x7edff8)!=2 || deploy_generation!=spot_int(p1_mod+MOD_GENERATION)) return enabled;
  Addr point=address-0x2bc;
  bool available=point_available(point,enabled);
  DeployPoint *state=deploy_point(point);
  if (!state) return enabled;
  ULONGLONG now=GetTickCount64();
  bool protect=point_grace(state,point,available,now);
  if (protect && !state->reported) {
    state->reported=true;
    plog("p1_deploy window_ms=%u team=%u point=%p",deploy_grace_ms,deploy_team,(void *)point);
  }
  return protect ? 0 : enabled;
}

/* A successful AI reservation can be released between two census samples. */
static BYTE player_reserved(Addr point, Addr player, BYTE (*reserve)(Addr,Addr), const char *model) {
  DeployPoint *s=deploy_team ? deploy_point(point) : NULL;
  if (s && s->point==point && spot_int(p1_mod+0x7edff8)==2 &&
      spot_int(player+0x1c34)==deploy_team) {
    /* A plan may have been made before the point became unavailable. Verify its
       current window before the native reservation changes hands. */
    static const char *const models[]={"heavytank","landship","assaulttruck","lighttank",
                                      "scoutplane","2seater","bomber","heavybomber"};
    BYTE enabled=0;
    if (spot_read(point+0x2bc,&enabled,1) && point_available(point,enabled) &&
        point_grace(s,point,true,GetTickCount64())) {
      for (unsigned i=0;i<sizeof(models)/sizeof(*models);++i)
        if (!strncmp(model,models[i],48)) return 0;
    }
  }
  BYTE ok=reserve(point,player);
  if (ok && s && s->point==point) s->available=false;
  return ok;
}

typedef BYTE (*NativeTeam)(Addr,Addr,unsigned,BYTE,BYTE);
/* Native room already excludes ready humans and engine-reserved slots. The
   offline manager can advertise 255 slots even in a smaller configured match. */
static unsigned player_bot_limit(unsigned wanted, unsigned room, unsigned capacity) {
  if (room>capacity) return 0;
  unsigned limit=team_match_limit && team_match_limit<capacity ? team_match_limit : capacity;
  unsigned occupied=capacity-room;
  unsigned usable=limit>occupied+2 ? limit-occupied-2 : 0;
  return wanted<usable ? wanted : usable;
}

typedef struct { Addr identity, world; unsigned generation, team; } TeamChoice;
static TeamChoice choice;
static SRWLOCK choice_lock=SRWLOCK_INIT;

static void remember_team(TeamChoice value) {
  AcquireSRWLockExclusive(&choice_lock);
  choice=value;
  ReleaseSRWLockExclusive(&choice_lock);
}

/* This is the stock undeployed-player request, with both of its original flags.
   If the destination is full, exchange with an owned, undeployed AI. The stock
   roster tick reads bb23f0 to reconcile each AI's server team. */
static BYTE player_change_team(Addr service, Addr player, unsigned to, BYTE flag, BYTE notify) {
  NativeTeam change=(NativeTeam)(spot_game+0x7a79df0);
  unsigned from=spot_int(player+0x1c34);
  BYTE result=change(service,player,to,flag,notify);
  if (result || !playing_team(from) || to!=3-from || !local_identity(player) ||
      spot_int(player+0x1c34)!=from || spot_ptr(player+0x1d38)) return result;
  unsigned count=spot_int(p1_mod+0xbadc18);
  Addr bots[254], candidate=0;
  unsigned index=0, same=0, opposite=0;
  if (!count || count>254 || !spot_read(p1_mod+0xbb1c00,bots,count*sizeof(Addr))) return result;
  for (unsigned i=0;i<count;++i) {
    Addr p=bots[i];
    if (!p) continue;
    unsigned team=spot_int(p+0x1c34);
    if (team==from) ++same;
    if (team!=to) continue;
    ++opposite;
    if (!candidate && owned_bot(p,to)==(int)i && spot_int(p1_mod+0xbb23f0+4*i)==to &&
        !spot_ptr(p+0x1d18) && !spot_ptr(p+0x1d38) && !spot_ptr(p+0x1d58)) {
      candidate=p; index=i;
    }
  }
  if (!candidate || opposite<same) return result;
  unsigned *assigned=(unsigned *)(p1_mod+0xbb23f0+4*index);
  void (*assign)(Addr,unsigned)=(void (*)(Addr,unsigned))(spot_game+0x6365390);
  assign(candidate,from);
  if (spot_int(candidate+0x1c34)!=from) return result;
  *assigned=from;
  result=change(service,player,to,flag,notify);
  if (spot_int(player+0x1c34)==to) {
    plog("p1_team bot_exchange=%u from=%u to=%u",index,from,to);
    return 1;
  }
  *assigned=to;
  assign(candidate,to);
  return result;
}

/* The mod captures the pre-button team before calling the game handler. This
   callback also sees buttons the game handled before the mod's fallback ran. */
static void player_team_button(const BYTE *request) {
  ((void (*)(const BYTE *))(p1_mod+0x111630))(request);
  unsigned type, wanted, before;
  Addr player;
  memcpy(&player,request+0x10,sizeof(player));
  memcpy(&type,request+0x1c,4); memcpy(&wanted,request+0x20,4); memcpy(&before,request+0x24,4);
  if (type!=0x94f923a5 || !playing_team(before) || !local_identity(player)) return;
  if (!wanted) wanted=3-before;
  if (playing_team(wanted) && spot_int(player+0x1c34)==wanted) {
    if (spot_int(p1_mod+0x7edff8)!=2) {
      remember_team((TeamChoice){0});
      return;
    }
    remember_team((TeamChoice){spot_ptr(player+0x38),spot_ptr(spot_game+SERVER_WORLD),
                               spot_int(p1_mod+MOD_GENERATION),wanted});
    plog("p1_team selected=%u",wanted);
  }
}

static void player_leave(const char *message) {
  remember_team((TeamChoice){0});
  ((void (*)(const char *,...))(p1_mod+0xc57e0))(message);
}

static void restore_team(Addr player, Addr world, unsigned generation, unsigned mode, ULONGLONG now) {
  static ULONGLONG next_try;
  AcquireSRWLockShared(&choice_lock);
  TeamChoice saved=choice;
  ReleaseSRWLockShared(&choice_lock);
  if (!saved.team || mode!=2 || !player || !world ||
      (saved.world==world && saved.generation==generation) ||
      saved.identity!=spot_ptr(player+0x38) || now<next_try) return;
  unsigned team=spot_int(player+0x1c34);
  BYTE ready[3];
  if (!playing_team(team) || !spot_read(player+0x1dc0,ready,sizeof(ready)) ||
      !ready[0] || !ready[1] || !ready[2]) return;
  if (team!=saved.team) {
    if (spot_ptr(player+0x1d18) || spot_ptr(player+0x1d38)) return;
    next_try=now+1000;
    player_change_team(spot_game+0x3a09840,player,saved.team,1,1);
    if (spot_int(player+0x1c34)!=saved.team) return;
    plog("p1_team restored=%u generation=%u",saved.team,generation);
  }
  AcquireSRWLockExclusive(&choice_lock);
  if (choice.identity==saved.identity && choice.team==saved.team &&
      choice.world==saved.world && choice.generation==saved.generation) {
    choice.world=world; choice.generation=generation;
  }
  ReleaseSRWLockExclusive(&choice_lock);
}

static void player_roster_tick(Addr manager, Addr roster, unsigned count) {
  ((void (*)(Addr,Addr,unsigned))(p1_mod+0x12e5f0))(manager,roster,count);
  if (!spot_game || spot_ptr(p1_mod+0xeca360)!=spot_game) return;
  ULONGLONG now=GetTickCount64();
  Addr world=spot_ptr(spot_game+SERVER_WORLD);
  Addr player=world ? roster_local(roster,count,now) : 0;
  unsigned mode=spot_int(p1_mod+0x7edff8), generation=spot_int(p1_mod+MOD_GENERATION);
  if (p1_features&P1_TEAM) restore_team(player,world,generation,mode,now);
  if (p1_features&P1_DEPLOY) {
    unsigned team=mode==2 && player ? spot_int(player+0x1c34) : 0;
    observe_deploy(world,generation,playing_team(team) ? team : 0,now);
  }
  if (p1_features&P1_SEAT) {
    Addr vehicle=player ? spot_ptr(player+0x1d38) : 0;
    unsigned keys=seat_keys(&vehicle);
    player_seat(player,vehicle,keys,now);
  }
}
