/* gcc -O2 -Iproxy proxy/tests/defender_relief.c proxy/repair.S -o relief.exe
   relief.exe unpacked-rva-image.bin */
#include "proxy.c"
#include <assert.h>

#define AT(T,p,o) (*(T *)((BYTE *)(p)+(o)))

static BYTE world[0x74], objectives[2][0x300];
static BYTE players[12][0x1d20];

static void snapshot(unsigned friends, unsigned left, unsigned right, ULONGLONG now) {
  AT(unsigned,repair_mod,MOD_SOLDIER_COUNT)=friends;
  AT(unsigned,repair_mod,0x8f0750+4*(3*10+2))=left;
  AT(unsigned,repair_mod,0x8f0750+4*(3*11+2))=right;
  relief_sample((Addr)world,2,now);
}

int main(int argc,char **argv) {
  assert(argc==2);
  repair_mod=(Addr)VirtualAlloc(NULL,0xf00000,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE);
  FILE *f=fopen(argv[1],"rb");
  assert(repair_mod && f && fread((void *)repair_mod,1,0x305000,f)==0x305000);
  fclose(f);
  assert(gameplay_install(repair_mod,1,&defender_relief_hook,1,"defender_relief_test"));
  AT(unsigned,repair_mod,0x7f3898)=12;
  AT(uint64_t,repair_mod,0x3153d8+2*8)=UINT64_C(3)<<10;
  for (unsigned i=0;i<2;++i) {
    Addr row=repair_mod+0x3145a0+56*(10+i);
    AT(Addr,row,0)=(Addr)objectives[i];
    AT(SpotVec,row,8)=(SpotVec){.x=140.0f*i};
    AT(BYTE,objectives[i],0x2fc)=0x12;
    AT(unsigned,objectives[i],0x180)=2;
  }
  for (unsigned i=0;i<12;++i) {
    Addr row=repair_mod+MOD_SOLDIER_ROWS+64*i;
    AT(unsigned,row,0x1c)=2;
    AT(BYTE,row,0x20)=1;
  }
  const SpotVec home={0}, away={.x=140};
  unsigned bots[12], n=0;
  for (unsigned bot=0;n<12;++bot)
    if ((17*11+37*bot)%100<35) bots[n++]=bot;
  for (unsigned i=0;i<n;++i) {
    AT(Addr,repair_mod,0xbb1c00+8*bots[i])=(Addr)players[i];
    AT(unsigned,repair_mod,0xebf410+4*bots[i])=1;
    AT(Addr,players[i],0x1d18)=i+1;
    AT(unsigned,players[i],0x1c34)=2;
  }

  snapshot(12,0,3,1000);
  snapshot(12,0,3,2500);
  assert(relief_choose(10,bots[0],1,1,&home,2500)==10); /* transient pressure */
  snapshot(5,0,3,3000);
  assert(relief.goals[10].nearby==5 && relief.goals[11].nearby==0);
  assert(relief_choose(10,bots[0],1,1,&home,3000)==11);
  assert(relief_choose(10,bots[1],1,2,&home,3000)==10); /* four stay */
  snapshot(12,0,3,3500);
  for (unsigned i=1;i<RELIEF_LIMIT;++i)
    assert(relief_choose(10,bots[i],1,i+1,&home,3500)==11);
  assert(relief_choose(10,bots[4],1,5,&home,3500)==10);
  assert(relief_choose(10,bots[0],1,1,&away,3500)==11); /* retain arriving bots */

  snapshot(12,2,3,4000);
  snapshot(12,2,3,5500);
  assert(relief_choose(10,bots[0],1,1,&away,5500)==11);
  snapshot(12,2,3,6000);
  for (unsigned i=0;i<RELIEF_LIMIT;++i)
    assert(relief_choose(10,bots[i],1,i+1,&away,6000)==10); /* sustained pressure at home */
  assert(relief_choose(10,bots[4],1,5,&home,6000)==10);

  snapshot(12,0,3,6500);
  snapshot(12,0,3,8500);
  assert(relief_choose(10,bots[0],2,12,&home,8500)==11);
  AT(unsigned,world,0x70)=AT(unsigned,repair_mod,0x8f58dc)=1;
  snapshot(12,0,3,9000);
  assert(!relief.orders[0].body && relief_choose(10,bots[0],2,12,&away,9000)==10);
  AT(unsigned,objectives[1],0x180)=1;
  snapshot(12,0,3,11000);
  assert(!relief.goals[11].valid && relief_choose(10,bots[0],2,12,&home,11000)==10);
  puts("PASS bounded lending, pressure reversal, sector reset and objective ownership");
}
