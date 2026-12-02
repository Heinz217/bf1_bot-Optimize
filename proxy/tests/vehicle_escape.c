/* gcc -O2 -Iproxy proxy/tests/vehicle_escape.c proxy/repair.S -o vehicle_escape.exe
   vehicle_escape.exe unpacked-rva-image.bin */
#include "proxy.c"
#include <assert.h>

enum { ESCAPE=0xd6c40, GROUND_CALL=0x95691, OTHER_CALL=0x942f8, ANGLE_SITE=0xd6da5 };
enum { REJECT_ALL, ACCEPT_FIRST, REJECT_STAGES, ACCEPT_SHORT };
typedef BYTE (*EscapeFn)(const CrewSnapshot *, float, float, BYTE, BYTE *, BYTE);
typedef struct { float range,angle; unsigned reverse; } Candidate;
typedef struct {
  Candidate candidates[16];
  unsigned count, paths, turns, short_paths;
  BYTE success,reverse;
  float heading;
  uint64_t expires;
} Trial;

static CrewSnapshot hull;
static BYTE *record;
static unsigned policy;
static Trial trial;
static const unsigned bot=7;
static const float heading=0.25f;
static const uint64_t tick=1000;

static void redirect(unsigned rva,Addr function) {
  BYTE *entry=(BYTE *)(repair_mod+rva);
  memcpy(entry,"\xff\x25\0\0\0\0",6);
  memcpy(entry+6,&function,sizeof(function));
  assert(FlushInstructionCache(GetCurrentProcess(),entry,14));
}

/* The actual two stock CALL instructions stay in the image. The copied
   prologue supplies Win64 shadow space and forwards stack arguments 5 and 6,
   so the escape function sees each caller's real return address. */
static EscapeFn stock_call(unsigned rva) {
  static const BYTE prologue[]={
    0x48,0x8b,0x44,0x24,0x28,       /* mov rax,[rsp+28h] */
    0x44,0x8b,0x54,0x24,0x30,       /* mov r10d,[rsp+30h] */
    0x48,0x83,0xec,0x38,            /* sub rsp,38h */
    0x48,0x89,0x44,0x24,0x20,       /* mov [rsp+20h],rax */
    0x44,0x89,0x54,0x24,0x28        /* mov [rsp+28h],r10d */
  };
  static const BYTE epilogue[]={0x48,0x83,0xc4,0x38,0xc3};
  BYTE *call=(BYTE *)(repair_mod+rva), *entry=call-sizeof(prologue);
  int32_t displacement;
  memcpy(&displacement,call+1,sizeof(displacement));
  assert(call[0]==0xe8 && call+5+displacement==(BYTE *)(repair_mod+ESCAPE));
  memcpy(entry,prologue,sizeof(prologue));
  memcpy(call+5,epilogue,sizeof(epilogue));
  assert(FlushInstructionCache(GetCurrentProcess(),entry,sizeof(prologue)+5+sizeof(epilogue)));
  return (EscapeFn)entry;
}

/* The four stock probe sites are the environment boundary. The original
   candidate loops, failure branches, success writes and return all execute. */
static BYTE traffic(unsigned index,const CrewSnapshot *vehicle,float range,BYTE reverse,float angle) {
  assert(index==bot && vehicle==&hull && reverse<=1 && trial.count<16);
  assert(range==(reverse ? 3.0f : 2.0f) || (range==2.2f && angle==0.0f));
  trial.candidates[trial.count++]=(Candidate){range,angle,reverse};
  if (policy==REJECT_ALL) return 0;
  if (policy==ACCEPT_SHORT) return range==2.2f;
  return policy!=REJECT_STAGES || trial.count!=1;
}

static BYTE path(const CrewSnapshot *vehicle,float range,BYTE reverse,float angle,Addr extra) {
  const Candidate *c=&trial.candidates[trial.count-1];
  assert(vehicle==&hull && !extra && c->range==range && c->reverse==reverse && c->angle==angle);
  ++trial.paths;
  return policy!=REJECT_STAGES || trial.count!=2;
}

static BYTE turn(const CrewSnapshot *vehicle,float angle) {
  const Candidate *c=&trial.candidates[trial.count-1];
  assert(vehicle==&hull && c->angle!=0.0f && angle==(c->reverse ? -c->angle : c->angle));
  ++trial.turns;
  return policy!=REJECT_STAGES || trial.count!=3;
}

static BYTE short_path(const CrewSnapshot *vehicle,BYTE reverse) {
  const Candidate *c=&trial.candidates[trial.count-1];
  assert(vehicle==&hull && c->range==2.2f && !c->angle && c->reverse==reverse);
  return ++trial.short_paths==2;
}

static Trial run(EscapeFn fn,unsigned attempt,BYTE special,unsigned probe_policy) {
  memset(record,0,0xf30);
  *(unsigned *)(record+0xd64)=attempt-1;
  *(uint64_t *)(record+0xc80)=13;
  *(float *)(record+0xc90)=-4.0f;
  record[0xc96]=9;
  policy=probe_policy;
  trial=(Trial){0};
  trial.success=fn(&hull,1.0f,heading,0,record,special);
  trial.expires=*(uint64_t *)(record+0xc80);
  trial.heading=*(float *)(record+0xc90);
  trial.reverse=record[0xc96];
  assert(*(unsigned *)(record+0xd64)==attempt);
  assert(!memcmp(record+0xd50,(const BYTE *)&hull+0x50,3*sizeof(float)));
  if (!trial.success)
    assert(trial.expires==13 && trial.heading==-4.0f && trial.reverse==9);
  return trial;
}

static bool same_probe(Candidate a,Candidate b) {
  return a.reverse==b.reverse && a.angle==b.angle && a.range==b.range;
}

static void compare_probes(const Trial *a,const Trial *b,bool ordered) {
  assert(a->count==b->count && !a->success && !b->success);
  bool used[16]={false};
  for (unsigned i=0;i<a->count;++i) {
    unsigned j=ordered ? i : 0;
    while (j<b->count && (used[j] || !same_probe(a->candidates[i],b->candidates[j]))) ++j;
    assert(j<b->count && (!ordered || i==j));
    used[j]=true;
  }
}

int main(int argc,char **argv) {
  if (argc!=2) { fprintf(stderr,"Usage: %s unpacked-rva-image.bin\n",argv[0]); return 2; }
  repair_mod=(Addr)VirtualAlloc(NULL,0xf00000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE);
  assert(repair_mod);
  FILE *image=fopen(argv[1],"rb");
  assert(image && fread((void *)repair_mod,1,0x300000,image)==0x300000);
  fclose(image);
  EscapeFn callers[]={stock_call(GROUND_CALL),stock_call(OTHER_CALL),
                      (EscapeFn)(repair_mod+ESCAPE)};
  record=(BYTE *)(repair_mod+0x522d10+bot*0xf30);
  *(uint64_t *)(repair_mod+MOD_TICK)=tick;
  float position[]={3.0f,4.0f,5.0f};
  memcpy((BYTE *)&hull+0x50,position,sizeof(position));
  redirect(0xd8d50,(Addr)traffic); redirect(0xd5bb0,(Addr)path);
  redirect(0xd9200,(Addr)turn);    redirect(0xd7cf0,(Addr)short_path);

  Trial original[3][2][6],original_clear[3][2][6];
  for (unsigned c=0;c<3;++c) for (BYTE mode=0;mode<2;++mode)
    for (unsigned n=1;n<=6;++n) {
      original[c][mode][n-1]=run(callers[c],n,mode,REJECT_ALL);
      original_clear[c][mode][n-1]=run(callers[c],n,mode,ACCEPT_FIRST);
    }

  unsigned site=0;
  while (site<R2_NHOOK && repair_hooks[site].rva!=ANGLE_SITE) ++site;
  assert(site<R2_NHOOK);
  assert(gameplay_install(repair_mod,repair_hooks[site].feature,repair_hooks+site,1,"escape-test"));
  for (unsigned c=0;c<3;++c) for (BYTE mode=0;mode<2;++mode) {
    float previous=0;
    for (unsigned n=1;n<=6;++n) {
      const Trial *stock=&original[c][mode][n-1];
      Trial blocked=run(callers[c],n,mode,REJECT_ALL);
      assert(blocked.count==11 && !blocked.paths && !blocked.turns && !blocked.short_paths);
      bool changed=c==0 && !mode && n>=3;
      compare_probes(stock,&blocked,!changed);
      Trial clear=run(callers[c],n,mode,ACCEPT_FIRST);
      assert(clear.success && clear.count==1);
      if (!changed) {
        const Trial *old=&original_clear[c][mode][n-1];
        assert(old->success && old->count==1 && old->reverse==clear.reverse &&
               old->heading==clear.heading && old->expires==clear.expires);
        continue;
      }
      unsigned first_turn=stock->candidates[0].angle==0.0f ? 1 : 0;
      assert(blocked.candidates[0].reverse==stock->candidates[0].reverse &&
             blocked.candidates[0].angle*stock->candidates[first_turn].angle>0.0f);
      /* Both directions still run the original pair of signed angles;
         the zero-angle and short-distance fallback keep their native filters. */
      float preferred=n<=4 ? 0.55f : 1.0f;
      float other=n<=4 ? 1.0f : 0.55f;
      unsigned i=0;
      for (unsigned direction=0;direction<2;++direction) {
        const Candidate *first=&blocked.candidates[i];
        assert(fabsf(first->angle)==preferred && blocked.candidates[i+1].angle==-first->angle);
        assert(fabsf(blocked.candidates[i+2].angle)==other &&
               blocked.candidates[i+3].angle==-blocked.candidates[i+2].angle);
        assert(first->reverse==(direction ? !blocked.candidates[0].reverse : blocked.candidates[0].reverse));
        i+=4;
        if (first->reverse) assert(!blocked.candidates[i++].angle);
      }
      assert(i==9 && same_probe(stock->candidates[i],blocked.candidates[i]) &&
             same_probe(stock->candidates[i+1],blocked.candidates[i+1]));
      assert(clear.paths==1 && clear.turns==1 &&
             clear.heading==heading+clear.candidates[0].angle && clear.reverse==clear.candidates[0].reverse &&
             clear.expires==tick+(clear.reverse ? 87 : 65));
      if (n==4 || n==6) assert(previous==-clear.candidates[0].angle);
      previous=clear.candidates[0].angle;
      Trial fourth=run(callers[c],n,mode,REJECT_STAGES);
      assert(fourth.success && fourth.count==4 && fourth.paths==3 && fourth.turns==2 &&
             fourth.heading==heading+fourth.candidates[3].angle);
      Trial fallback=run(callers[c],n,mode,ACCEPT_SHORT);
      assert(fallback.success && fallback.count==11 && fallback.short_paths==2 &&
             fallback.reverse==fallback.candidates[10].reverse &&
             fallback.heading==heading && fallback.expires==tick+45);
    }
  }
  puts("PASS native escape candidate order, both callers and modes, vetoes, final fallback and failure");
}
