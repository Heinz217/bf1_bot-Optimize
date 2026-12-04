enum { RELIEF_GOALS=64, RELIEF_LIMIT=16, RELIEF_RESERVE=4 };

typedef struct {
  SpotVec center;
  ULONGLONG pressure_since, quiet_since, threat_since;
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
  unsigned bot, life, destination;
  int home;
  bool leaving, incoming;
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

static void relief_release(ReliefOrder *loan) {
  plog("defender_relief bot=%u action=release home=%d target=%u",loan->bot,loan->home,loan->destination);
  *loan=(ReliefOrder){0};
}

static bool relief_near(const ReliefGoal *goal, SpotVec position) {
  return distance_xz2(goal->center,position)<85.0f*85.0f;
}

static void relief_sample(Addr world, unsigned team, ULONGLONG now) {
  Addr mod=repair_mod;
  unsigned generation=spot_int(mod+MOD_GENERATION), sector=spot_int(world+0x70);
  if (relief.world!=world || relief.generation!=generation || relief.sector!=sector) {
    for (unsigned i=0;i<RELIEF_LIMIT;++i)
      if (relief.orders[i].body) relief_release(relief.orders+i);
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
      if (s->alive && s->team==team && relief_near(g,s->pos)) ++g->nearby;
    }
    if (enemies>=2 || enemies>g->nearby) {
      if (!g->threat_since) g->threat_since=now;
    } else g->threat_since=0;
  }
  for (unsigned i=0;i<RELIEF_LIMIT;++i) {
    ReliefOrder *loan=relief.orders+i;
    if (!loan->body) continue;
    if ((loan->home>=0 && !relief.goals[loan->home].valid) || !relief.goals[loan->destination].valid) {
      relief_release(loan);
      continue;
    }
    Addr owner=spot_ptr(mod+0xbb1c00+8*loan->bot);
    if (spot_ptr(owner+0x1d18)!=loan->body || spot_int(owner+0x1c34)!=team ||
        spot_int(mod+0xebf410+4*loan->bot)!=loan->life) {
      relief_release(loan);
      continue;
    }
    unsigned j=0;
    for (;j<relief.count;++j) {
      const ReliefSoldier *s=relief.soldiers+j;
      if (s->player!=owner || s->body!=loan->body || !s->alive || s->team!=team) continue;
      loan->leaving=loan->home>=0 && relief_near(relief.goals+loan->home,s->pos);
      loan->incoming=!relief_near(relief.goals+loan->destination,s->pos);
      break;
    }
    if (j==relief.count) relief_release(loan);
  }
}

/* A transfer is a loan, not a new permanent assignment. Keep the source
   garrison and hand control back to the stock goal when pressure reverses. */
static int relief_choose(int home, unsigned bot, unsigned life, Addr body,
                         const SpotVec *position, ULONGLONG now) {
  const ReliefGoal *source=home>=0 ? relief.goals+home : NULL;
  ReliefOrder *empty=NULL;
  unsigned leaving=0, incoming[RELIEF_GOALS]={0};
  for (unsigned i=0;i<RELIEF_LIMIT;++i) {
    ReliefOrder *loan=relief.orders+i;
    if (!loan->body) { if (!empty) empty=loan; continue; }
    if (loan->bot==bot) {
      ReliefGoal *dest=relief.goals+loan->destination;
      if (position && loan->life==life && loan->body==body && loan->home==home && dest->valid &&
          (!source || (source->valid && !(source->threat_since && now-source->threat_since>=2000))) &&
          !(dest->quiet_since && now-dest->quiet_since>=5000)) return (int)loan->destination;
      relief_release(loan);
      return home;
    }
    if (loan->home==home && loan->leaving) ++leaving;
    if (loan->incoming) ++incoming[loan->destination];
  }
  if (!empty || !position) return home;
  bool at_home=source && relief_near(source,*position);
  if (source) {
    unsigned reserve=RELIEF_RESERVE+3*source->enemies;
    if (!source->valid ||
        (source->enemies ? source->enemies>1 || source->nearby<reserve+leaving :
         !source->quiet_since || now-source->quiet_since<1000) ||
        (at_home && source->nearby<=reserve+leaving)) return home;
  }
  int best=home, best_gap=0;
  bool best_near=false;
  for (unsigned j=0;j<RELIEF_GOALS;++j) {
    unsigned i=(37*bot+j)%RELIEF_GOALS;
    const ReliefGoal *dest=relief.goals+i;
    if ((int)i==home || !dest->valid || !dest->pressure_since || now-dest->pressure_since<1000) continue;
    bool at_dest=relief_near(dest,*position);
    if (!at_dest && source && distance_xz2(source->center,dest->center)>500.0f*500.0f) continue;
    int gap=(int)dest->enemies-(int)(dest->nearby+incoming[i]);
    // Keep defenders already holding a pressured point, even if another point has a larger gap.
    if ((at_dest && !best_near) || (at_dest==best_near && gap>best_gap)) {
      best=(int)i;
      best_gap=gap;
      best_near=at_dest;
    }
  }
  if (best!=home) {
    *empty=(ReliefOrder){.body=body,.bot=bot,.life=life,.destination=(unsigned)best,
                         .home=home,.leaving=at_home,.incoming=!best_near};
    plog("defender_relief bot=%u action=lend home=%d target=%d gap=%d",bot,home,best,best_gap);
  }
  return best;
}

static int defender_relief_goal(Addr player) {
  int goal=((int (*)(Addr))(repair_mod+0x9b480))(player);
  if (!repair_breakthrough()) return goal;
  int bot=owned_bot(player,2);
  Addr world=spot_ptr(repair_mod+0xbadbe8), body=spot_ptr(player+0x1d18);
  if (bot<0 || !world || !body) return goal;
  int home=goal<0 ? (int)spot_int(repair_mod+0x330018+0x15a8*bot) : goal;
  AcquireSRWLockExclusive(&relief_lock);
  ULONGLONG now=GetTickCount64();
  relief_sample(world,2,now);
  if ((unsigned)home>=RELIEF_GOALS || !relief.goals[home].valid) home=-1;
  const SpotVec *position=NULL;
  for (unsigned i=0;i<relief.count;++i) {
    const ReliefSoldier *s=relief.soldiers+i;
    if (s->player==player && s->body==body && s->alive && s->team==2) {
      position=&s->pos;
      break;
    }
  }
  int result=relief_choose(home,(unsigned)bot,spot_int(repair_mod+0xebf410+4*bot),
                           body,position,now);
  ReleaseSRWLockExclusive(&relief_lock);
  return result==home ? goal : result;
}
