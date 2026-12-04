enum { RELIEF_GOALS=64, RELIEF_LIMIT=4, RELIEF_RESERVE=4 };

typedef struct {
  SpotVec center;
  ULONGLONG pressure_since, quiet_since;
  unsigned enemies, nearby;
  bool valid;
} ReliefGoal;

typedef struct {
  Addr player, body;
  unsigned team;
  SpotVec pos;
  bool alive;
} ReliefSoldier;

typedef struct {
  Addr body;
  unsigned bot, life, home, destination;
} ReliefOrder;

static SRWLOCK relief_lock=SRWLOCK_INIT;
static struct {
  Addr world;
  unsigned generation, sector, count;
  ULONGLONG next_sample;
  ReliefGoal goals[RELIEF_GOALS];
  ReliefSoldier soldiers[255];
  ReliefOrder orders[RELIEF_LIMIT];
} relief;

static void relief_sample(Addr world, unsigned team, ULONGLONG now) {
  Addr mod=repair_mod;
  unsigned generation=spot_int(mod+MOD_GENERATION), sector=spot_int(world+0x70);
  if (relief.world!=world || relief.generation!=generation || relief.sector!=sector) {
    memset(&relief,0,sizeof relief);
    relief.world=world;
    relief.generation=generation;
    relief.sector=sector;
  }
  if (now<relief.next_sample) return;
  relief.next_sample=now+500;
  static BYTE rows[255][64];
  unsigned count=spot_int(mod+MOD_SOLDIER_COUNT), goals=spot_int(mod+0x7f3898);
  uint64_t allowed=spot_ptr(mod+0x3153d8+team*8);
  if (!allowed) allowed=spot_ptr(mod+0x3153d0);
  bool fresh=goals<=RELIEF_GOALS && count<=255 && count &&
             sector==spot_int(mod+0x8f58dc) &&
             spot_read(mod+MOD_SOLDIER_ROWS,rows,count*sizeof rows[0]);
  relief.count=fresh ? count : 0;
  for (unsigned i=0;i<relief.count;++i) {
    ReliefSoldier *s=relief.soldiers+i;
    memcpy(&s->player,rows[i],sizeof s->player);
    memcpy(&s->body,rows[i]+8,sizeof s->body);
    memcpy(&s->pos,rows[i]+0x10,sizeof s->pos);
    memcpy(&s->team,rows[i]+0x1c,sizeof s->team);
    s->alive=rows[i][0x20]!=0;
  }
  for (unsigned i=0;i<RELIEF_LIMIT;++i) {
    ReliefOrder *loan=relief.orders+i;
    if (!loan->body) continue;
    Addr owner=spot_ptr(mod+0xbb1c00+8*loan->bot);
    if (spot_ptr(owner+0x1d18)!=loan->body || spot_int(owner+0x1c34)!=team ||
        spot_int(mod+0xebf410+4*loan->bot)!=loan->life) *loan=(ReliefOrder){0};
  }
  for (unsigned i=0;i<RELIEF_GOALS;++i) {
    ReliefGoal *g=relief.goals+i;
    Addr row=mod+0x3145a0+56*i;
    Addr objective=fresh && i<goals && (allowed>>i&1) ? spot_ptr(row) : 0;
    unsigned flags=0, enemies=0;
    if (objective) {
      BYTE status=0;
      if (spot_read(objective+0x2fc,&status,1)) flags=status;
      enemies=spot_int(mod+0x8f0750+4*(3*i+team));
    }
    if (!objective || (flags&0x12)!=0x12 || spot_int(objective+0x180)!=team ||
        enemies>255 || !spot_read(row+8,&g->center,sizeof g->center) ||
        !isfinite(g->center.x) || !isfinite(g->center.z)) {
      *g=(ReliefGoal){0};
      continue;
    }
    g->valid=true;
    g->enemies=enemies;
    if (enemies) {
      if (!g->pressure_since) g->pressure_since=now;
      g->quiet_since=0;
    } else {
      if (!g->quiet_since) g->quiet_since=now;
      g->pressure_since=0;
    }
    g->nearby=0;
    for (unsigned j=0;j<relief.count;++j) {
      const ReliefSoldier *s=relief.soldiers+j;
      if (s->alive && s->team==team && distance_xz2(g->center,s->pos)<85.0f*85.0f) ++g->nearby;
    }
  }
}

/* A transfer is a loan, not a new permanent assignment. Keep the source
   garrison and hand control back to the stock goal when pressure reverses. */
static int relief_choose(unsigned home, unsigned bot, unsigned life, Addr body,
                         const SpotVec *position, ULONGLONG now) {
  ReliefGoal *source=relief.goals+home;
  ReliefOrder *empty=NULL;
  unsigned sent=0;
  for (unsigned i=0;i<RELIEF_LIMIT;++i) {
    ReliefOrder *loan=relief.orders+i;
    if (!loan->body) { if (!empty) empty=loan; continue; }
    if (loan->bot==bot) {
      ReliefGoal *dest=relief.goals+loan->destination;
      if (position && loan->life==life && loan->body==body && loan->home==home && source->valid &&
          dest->valid && !(source->pressure_since && now-source->pressure_since>=2000) &&
          !(dest->quiet_since && now-dest->quiet_since>=4000)) return (int)loan->destination;
      plog("defender_relief bot=%u action=release home=%u target=%u",bot,loan->home,loan->destination);
      *loan=(ReliefOrder){0};
      return (int)home;
    }
    if (loan->home==home) ++sent;
  }
  if (!empty || !source->valid || source->enemies || !source->quiet_since ||
      now-source->quiet_since<2000 || source->nearby<=RELIEF_RESERVE+sent ||
      sent>=source->nearby/2 || !position || !(distance_xz2(*position,source->center)<85.0f*85.0f))
    return (int)home;
  unsigned best=home;
  for (unsigned i=0;i<RELIEF_GOALS;++i) {
    ReliefGoal *dest=relief.goals+i;
    if (i!=home && dest->valid && dest->pressure_since && now-dest->pressure_since>=2000 &&
        dest->enemies>relief.goals[best].enemies && (17*i+37*bot)%100<35 &&
        distance_xz2(*position,source->center)<distance_xz2(*position,dest->center) &&
        distance_xz2(source->center,dest->center)<=250.0f*250.0f) best=i;
  }
  if (best!=home) {
    *empty=(ReliefOrder){body,bot,life,home,best};
    plog("defender_relief bot=%u action=lend home=%u target=%u nearby=%u reserved=%u",
         bot,home,best,source->nearby,sent+1);
  }
  return (int)best;
}

static int defender_relief_goal(Addr player) {
  int goal=((int (*)(Addr))(repair_mod+0x9b480))(player);
  if (!repair_breakthrough()) return goal;
  int bot=owned_bot(player,2);
  Addr world=spot_ptr(repair_mod+0xbadbe8), body=spot_ptr(player+0x1d18);
  if (bot<0 || !world || !body) return goal;
  int home=goal<0 ? (int)spot_int(repair_mod+0x330018+0x15a8*bot) : goal;
  if ((unsigned)home>=RELIEF_GOALS) return goal;
  AcquireSRWLockExclusive(&relief_lock);
  ULONGLONG now=GetTickCount64();
  relief_sample(world,2,now);
  const SpotVec *position=NULL;
  for (unsigned i=0;i<relief.count;++i) {
    const ReliefSoldier *s=relief.soldiers+i;
    if (s->player==player && s->body==body && s->alive && s->team==2) {
      position=&s->pos;
      break;
    }
  }
  int result=relief_choose((unsigned)home,(unsigned)bot,spot_int(repair_mod+0xebf410+4*bot),
                           body,position,now);
  ReleaseSRWLockExclusive(&relief_lock);
  return result==home ? goal : result;
}
