#ifndef BF1BOT_COUNTRY_FIXTURE_H
#define BF1BOT_COUNTRY_FIXTURE_H

/* Include after proxy.c. This synthetic chain belongs only to the fixture. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define NAME_FIX_AT(type,base,offset) (*(type *)((BYTE *)(base)+(offset)))

static struct {
  BYTE context[0x38];
  BYTE settings[0x28];
  Addr teams[3];
  BYTE entries[2][0x20];
  BYTE kits[2][0x30];
  struct { unsigned pad,count; Addr item[32]; } rows[2];
  BYTE assets[2][4][0x18];
  char paths[2][4][128];
} name_fixture;

static void name_fixture_team(unsigned team,const char *prefix) {
  static const char *const classes[]={"Assault","Medic","Support","Scout"};
  assert((team==1 || team==2) && prefix);
  unsigned index=team-1;
  memset(name_fixture.entries[index],0,sizeof(name_fixture.entries[index]));
  memset(name_fixture.kits[index],0,sizeof(name_fixture.kits[index]));
  memset(&name_fixture.rows[index],0,sizeof(name_fixture.rows[index]));
  memset(name_fixture.assets[index],0,sizeof(name_fixture.assets[index]));
  memset(name_fixture.paths[index],0,sizeof(name_fixture.paths[index]));
  name_fixture.teams[team]=(Addr)name_fixture.entries[index];
  NAME_FIX_AT(Addr,name_fixture.entries[index],0x18)=(Addr)name_fixture.kits[index];
  NAME_FIX_AT(Addr,name_fixture.kits[index],0x28)=(Addr)name_fixture.rows[index].item;
  name_fixture.rows[index].count=12;
  for (unsigned i=0;i<4;++i) {
    int length=snprintf(name_fixture.paths[index][i],sizeof(name_fixture.paths[index][i]),
                        "Gameplay/Kits/%s%s",prefix,classes[i]);
    assert(length>0 && (size_t)length<sizeof(name_fixture.paths[index][i]));
    NAME_FIX_AT(Addr,name_fixture.assets[index][i],0x10)=(Addr)name_fixture.paths[index][i];
    name_fixture.rows[index].item[i]=(Addr)name_fixture.assets[index][i];
  }
}

static void name_fixture_bind(Addr game) {
  assert(game && GAME_CONTEXT+sizeof(Addr)<=0x6500000);
  Addr page=(game+GAME_CONTEXT)&~(Addr)4095;
  assert(VirtualAlloc((void *)page,4096,MEM_COMMIT,PAGE_READWRITE));
  memset(&name_fixture,0,sizeof(name_fixture));
  NAME_FIX_AT(Addr,name_fixture.context,0x30)=(Addr)name_fixture.settings;
  NAME_FIX_AT(Addr,name_fixture.settings,0x20)=(Addr)name_fixture.teams;
  name_fixture_team(1,"GER");
  name_fixture_team(2,"UK");
  NAME_FIX_AT(Addr,game,GAME_CONTEXT)=(Addr)name_fixture.context;
}

#endif
