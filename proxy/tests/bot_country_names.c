/* No game process or upstream image is needed. Exercise the production
   formatter against a private mod-sized allocation with real team-table RVAs.
   gcc -O2 -Iproxy proxy/tests/bot_country_names.c proxy/repair.S -o names.exe */
#include "proxy.c"
#include <assert.h>
#include "bot_country_fixture.h"

static void check_pools(void) {
  char all[(BOT_NAME_COUNTRY_COUNT-1)*256][24];
  unsigned used=0;
  for (unsigned country=1;country<BOT_NAME_COUNTRY_COUNT;++country) {
    for (unsigned first=0;first<16;++first) for (unsigned last=0;last<16;++last) {
      const char *a=bot_country_names[country].first[first];
      const char *b=bot_country_names[country].last[last];
      assert(a && a[0] && b && b[0] && strlen(a)+strlen(b)+1<=23);
      int length=snprintf(all[used],24,"%s.%s",a,b);
      assert(length>0 && length<=23);
      for (int i=0;i<length;++i) assert((unsigned char)all[used][i]>=33 && (unsigned char)all[used][i]<127);
      for (unsigned i=0;i<used;++i) assert(_stricmp(all[used],all[i]));
      ++used;
    }
  }
}

static void check_config(void) {
  WCHAR dir[MAX_PATH],path[MAX_PATH];
  assert(GetTempPathW(MAX_PATH,dir) && GetTempFileNameW(dir,L"bcn",0,path));
  load_bot_name_countries(path);
  assert(!name_team_country[0] && !name_team_country[1]);
  for (unsigned country=0;country<BOT_NAME_COUNTRY_COUNT;++country) {
    assert(WritePrivateProfileStringW(L"rules",L"bot_name_team1_country",bot_country_names[country].key,path));
    assert(WritePrivateProfileStringW(L"rules",L"bot_name_team2_country",bot_country_names[country].key,path));
    load_bot_name_countries(path);
    assert(name_team_country[0]==country && name_team_country[1]==country);
  }
  const WCHAR *invalid[]={L"-1",L"9",L"german",L"unknown_country",L""};
  for (unsigned i=0;i<sizeof(invalid)/sizeof(*invalid);++i) {
    assert(WritePrivateProfileStringW(L"rules",L"bot_name_team1_country",invalid[i],path));
    assert(WritePrivateProfileStringW(L"rules",L"bot_name_team2_country",L"BRITAIN",path));
    load_bot_name_countries(path);
    assert(!name_team_country[0] && name_team_country[1]==BOT_NAME_BRITAIN);
  }
  assert(WritePrivateProfileStringW(L"rules",L"bot_name_team1_country",L"auto",path));
  assert(WritePrivateProfileStringW(L"rules",L"bot_name_team2_country",L"AUTO",path));
  load_bot_name_countries(path);
  assert(name_team_country[0]==BOT_NAME_AUTO && name_team_country[1]==BOT_NAME_AUTO);
  assert(DeleteFileW(path));
}

static unsigned *team_field(unsigned number) {
  return (unsigned *)(repair_mod+0xbb23f0+4*(number-1));
}

static bool belongs_to(const char *name,unsigned country) {
  const char *dot=strchr(name,'.');
  if (!dot) return false;
  bool first=false,last=false;
  for (unsigned i=0;i<16;++i) {
    const char *part=bot_country_names[country].first[i];
    if (strlen(part)==(size_t)(dot-name) && !strncmp(name,part,(size_t)(dot-name))) first=true;
    if (!strcmp(dot+1,bot_country_names[country].last[i])) last=true;
  }
  return first && last;
}

static void check_routing(void) {
  static const unsigned seeds[]={0,1,0x12345678u,0xffffffffu};
  char seen[255][24],again[24];
  for (unsigned s=0;s<sizeof(seeds)/sizeof(*seeds);++s) {
    name_seed=seeds[s];
    for (unsigned generation=0;generation<3;++generation) {
      *(unsigned *)(repair_mod+MOD_GENERATION)=generation;
      for (unsigned left=1;left<BOT_NAME_COUNTRY_COUNT;++left) {
        for (unsigned right=1;right<BOT_NAME_COUNTRY_COUNT;++right) {
          name_team_country[0]=left; name_team_country[1]=right;
          for (unsigned number=1;number<=255;++number) {
            /* Deliberately neither alternating teams nor a half/half split. */
            unsigned team=(number*7+number/3)%5<2 ? 1 : 2;
            *team_field(number)=team;
            int length=bot_display_name(seen[number-1],24,"BF1Bot_%02u",number);
            assert(length>0 && length<=23 && belongs_to(seen[number-1],team==1 ? left : right));
            bot_display_name(again,sizeof again,"BF1Bot_%02u",number);
            assert(!strcmp(again,seen[number-1]));
            for (unsigned i=0;i<number-1;++i) assert(strcmp(again,seen[i]));
          }
        }
      }
    }
  }
  assert(!name_unknown_teams);
}

static void check_fallback(void) {
  char legacy[255][24],actual[24];
  name_count=255;
  for (unsigned i=0;i<255;++i) snprintf(bot_names[i],24,"Custom_%u",i+1);
  name_team_country[0]=name_team_country[1]=0;
  for (unsigned number=1;number<=255;++number)
    {
      bot_display_name(legacy[number-1],24,"BF1Bot_%02u",number);
      assert(!strcmp(legacy[number-1],bot_names[name_slot(number-1,255,
        *(unsigned *)(repair_mod+MOD_GENERATION))]));
    }
  name_team_country[0]=BOT_NAME_FRANCE;
  const unsigned invalid[]={0,3,255,0xffffffffu};
  for (unsigned number=1;number<=255;++number) {
    *team_field(number)=2; /* off keeps the exact original list permutation. */
    bot_display_name(actual,24,"BF1Bot_%02u",number);
    assert(!strcmp(actual,legacy[number-1]));
    for (unsigned i=0;i<sizeof(invalid)/sizeof(*invalid);++i) {
      *team_field(number)=invalid[i];
      bot_display_name(actual,24,"BF1Bot_%02u",number);
      assert(!strcmp(actual,legacy[number-1]));
    }
  }
  assert(name_unknown_teams==255*4);
  Addr saved=repair_mod; repair_mod=0; /* Invalid numbers must not read any table. */
  bot_display_name(actual,24,"BF1Bot_%02u",0); assert(!strcmp(actual,"BF1Bot_00"));
  bot_display_name(actual,24,"BF1Bot_%02u",256); assert(!strcmp(actual,"BF1Bot_256"));
  repair_mod=saved;
  *team_field(1)=1;
  bot_display_name(actual,24,"BF1Bot_%02u",1);
  char first[24]; strcpy(first,actual);
  ++*(unsigned *)(repair_mod+MOD_GENERATION);
  bot_display_name(actual,24,"BF1Bot_%02u",1); assert(strcmp(first,actual));
  struct { char name[4]; unsigned guard; } tiny={{0},0x12345678};
  assert(bot_display_name(tiny.name,sizeof tiny.name,"BF1Bot_%02u",1)>3);
  assert(!tiny.name[3] && tiny.guard==0x12345678);
}

static void check_assignments(void) {
  char target[24],actual[24],cached[24],seen[255][24];
  unsigned *generation=(unsigned *)(repair_mod+MOD_GENERATION);
  *generation=100;
  name_seed=0x13579;
  name_count=255;
  name_team_country[0]=BOT_NAME_BRITAIN;
  name_team_country[1]=BOT_NAME_OFF;
  for (unsigned i=0;i<255;++i) snprintf(bot_names[i],24,"Custom_%u",i+1);
  reset_bot_name_assignments();
  assert(!bot_assigned_name(1,cached));
  *team_field(1)=1;
  bot_display_name(target,24,"BF1Bot_%02u",1);
  unsigned duplicate=name_slot(1,255,*generation);
  strcpy(bot_names[duplicate],target);
  /* A user can supply the same country name using different letter case. */
  for (char *p=bot_names[duplicate];*p;++p) if (*p>='a' && *p<='z') *p+='A'-'a';
  for (unsigned national_first=0;national_first<2;++national_first) {
    reset_bot_name_assignments();
    *team_field(1)=1; *team_field(2)=2;
    unsigned first=national_first ? 1 : 2,second=3-first;
    bot_display_name(seen[first-1],24,"BF1Bot_%02u",first);
    assert(!_stricmp(seen[first-1],target));
    bot_display_name(seen[second-1],24,"BF1Bot_%02u",second);
    assert(_stricmp(seen[0],seen[1]) && belongs_to(seen[0],BOT_NAME_BRITAIN));
    for (unsigned number=3;number<=255;++number) {
      *team_field(number)=number%3 ? 1 : 2;
      bot_display_name(seen[number-1],24,"BF1Bot_%02u",number);
    }
    for (unsigned i=0;i<255;++i) {
      assert(bot_assigned_name(i+1,cached) && !strcmp(cached,seen[i]));
      for (unsigned j=0;j<i;++j) assert(_stricmp(seen[i],seen[j]));
    }
    /* Readback is frozen even if a transfer changes the team table. */
    *team_field(1)=2;
    assert(bot_assigned_name(1,cached) && !strcmp(cached,seen[0]));
    /* A later creation of this slot uses its new team's pool. */
    bot_display_name(actual,24,"BF1Bot_%02u",1);
    assert(strncmp(actual,"Custom_",7)==0);
    assert(bot_assigned_name(1,cached) && !strcmp(cached,actual));
  }
  reset_bot_name_assignments();
  *generation=0;
  assert(!bot_assigned_name(1,cached));
  bot_display_name(actual,24,"BF1Bot_%02u",1);
  assert(bot_assigned_name(1,cached));
  *generation=UINT32_MAX;
  assert(!bot_assigned_name(1,cached));
  bot_display_name(actual,24,"BF1Bot_%02u",2);
  *generation=0; /* The earlier generation-zero record must not revive. */
  assert(!bot_assigned_name(1,cached));
  bot_display_name(actual,24,"BF1Bot_%02u",3);
  assert(!bot_assigned_name(1,cached) && !bot_assigned_name(2,cached));
  assert(bot_assigned_name(3,cached));
  assert(!bot_assigned_name(0,cached) && !bot_assigned_name(256,cached));
}

static void check_auto(void) {
  static const struct { const char *prefix; unsigned country; } aliases[]={
    {"AHU",BOT_NAME_AUSTRIA_HUNGARY},{"UK",BOT_NAME_BRITAIN},{"GER",BOT_NAME_GERMANY},
    {"USA",BOT_NAME_USA},{"OTM",BOT_NAME_OTTOMAN},{"ITA",BOT_NAME_ITALY},
    {"FRA",BOT_NAME_FRANCE},{"RUS",BOT_NAME_RUSSIA},{"BOL",BOT_NAME_RUSSIA},
    {"UKG",BOT_NAME_BRITAIN},{"OTT",BOT_NAME_OTTOMAN},{"UKM",BOT_NAME_BRITAIN}
  };
  spot_game=(Addr)VirtualAlloc(NULL,0x6500000,MEM_RESERVE,PAGE_NOACCESS);
  assert(spot_game);
  name_fixture_bind(spot_game);
  unsigned *generation=(unsigned *)(repair_mod+MOD_GENERATION);
  *generation=50;
  name_team_country[0]=name_team_country[1]=BOT_NAME_AUTO;
  reset_bot_name_assignments();
  assert(bot_effective_name_country(1)==BOT_NAME_GERMANY);
  assert(bot_effective_name_country(2)==BOT_NAME_BRITAIN);
  assert(!bot_effective_name_country(0) && !bot_effective_name_country(3));
  for (unsigned i=0;i<sizeof(aliases)/sizeof(*aliases);++i) {
    ++*generation;
    name_fixture_team(1,aliases[i].prefix);
    assert(bot_effective_name_country(1)==aliases[i].country);
    assert(bot_effective_name_country(1)==aliases[i].country); /* cache hit */
    assert(bot_effective_name_country(2)==BOT_NAME_BRITAIN);
    *team_field(17)=1;
    char name[24]; bot_display_name(name,24,"BF1Bot_%02u",17);
    assert(belongs_to(name,aliases[i].country));
  }
  Addr *links[]={
    (Addr *)(spot_game+GAME_CONTEXT),(Addr *)(name_fixture.context+0x30),
    (Addr *)(name_fixture.settings+0x20),name_fixture.teams+1,
    (Addr *)(name_fixture.entries[0]+0x18),(Addr *)(name_fixture.kits[0]+0x28),
    name_fixture.rows[0].item,(Addr *)(name_fixture.assets[0][0]+0x10)
  };
  for (unsigned i=0;i<sizeof(links)/sizeof(*links);++i) {
    ++*generation;
    Addr saved=*links[i]; *links[i]=1;
    assert(!bot_effective_name_country(1));
    *links[i]=saved;
    assert(bot_effective_name_country(1)==BOT_NAME_BRITAIN); /* failed resolution retries */
  }
  static const unsigned invalid_counts[]={0,1,3,33,UINT32_MAX};
  for (unsigned i=0;i<sizeof(invalid_counts)/sizeof(*invalid_counts);++i) {
    name_fixture.rows[0].count=invalid_counts[i];
    assert(!bot_effective_name_country(1));
  }
  name_fixture.rows[0].count=32;
  assert(bot_effective_name_country(1)==BOT_NAME_BRITAIN);
  name_fixture.rows[0].count=12;
  /* Malformed names, prefix near-matches and mixed factions never guess. */
  static const char *const bad[]={"Gameplay/Kits/UKUnknown","Gameplay/Kits/UKGAssaultSuffix",
    "Gameplay/Kits/GERMANAssault","Other/Kits/UKAssault","Gameplay/Kits/UKMedic"};
  for (unsigned i=0;i<sizeof(bad)/sizeof(*bad);++i) {
    ++*generation;
    strcpy(name_fixture.paths[0][0],bad[i]);
    assert(!bot_effective_name_country(1));
  }
  ++*generation;
  memset(name_fixture.paths[0][0],'X',sizeof(name_fixture.paths[0][0]));
  assert(!bot_effective_name_country(1));
  name_fixture_team(1,"UK");
  ++*generation;
  strcpy(name_fixture.paths[0][3],"Gameplay/Kits/GERScout");
  assert(!bot_effective_name_country(1));
  ++*generation;
  strcpy(name_fixture.paths[0][0],"Gameplay/Kits/UKGAssault");
  strcpy(name_fixture.paths[0][1],"Gameplay/Kits/UKMMedic");
  strcpy(name_fixture.paths[0][3],"Gameplay/Kits/UKScout");
  assert(bot_effective_name_country(1)==BOT_NAME_BRITAIN);
  /* Replacing a row in the same round invalidates the successful cache. */
  BYTE wrong_asset[0x18]={0};
  char wrong_name[128]="Gameplay/Kits/FRAAssault";
  *(Addr *)(wrong_asset+0x10)=(Addr)wrong_name;
  Addr saved_row=name_fixture.rows[0].item[0];
  name_fixture.rows[0].item[0]=(Addr)wrong_asset;
  assert(!bot_effective_name_country(1));
  name_fixture.rows[0].item[0]=saved_row;
  assert(bot_effective_name_country(1)==BOT_NAME_BRITAIN);
  /* Optional elite rows do not override the four ordinary faction classes. */
  name_fixture.rows[0].item[4]=(Addr)wrong_asset;
  assert(bot_effective_name_country(1)==BOT_NAME_BRITAIN);
  for (unsigned phase=0;phase<3;++phase) {
    *generation=phase==1 ? UINT32_MAX : 0;
    name_fixture_team(1,phase==0 ? "GER" : phase==1 ? "FRA" : "ITA");
    assert(bot_effective_name_country(1)==(phase==0 ? BOT_NAME_GERMANY :
      phase==1 ? BOT_NAME_FRANCE : BOT_NAME_ITALY));
  }
  /* A protected page must fail safely, not be dereferenced directly. */
  Addr inaccessible=(Addr)VirtualAlloc(NULL,4096,MEM_RESERVE|MEM_COMMIT,PAGE_NOACCESS);
  assert(inaccessible);
  ++*generation;
  Addr saved_name=*(Addr *)(name_fixture.assets[0][0]+0x10);
  *(Addr *)(name_fixture.assets[0][0]+0x10)=inaccessible;
  assert(!bot_effective_name_country(1));
  *(Addr *)(name_fixture.assets[0][0]+0x10)=saved_name;
  assert(VirtualFree((void *)inaccessible,0,MEM_RELEASE));
  assert(VirtualFree((void *)spot_game,0,MEM_RELEASE));
  spot_game=0;
  assert(!bot_effective_name_country(1));
  name_team_country[0]=BOT_NAME_GERMANY;
  assert(bot_effective_name_country(1)==BOT_NAME_GERMANY); /* explicit choice needs no kit source */
}

int main(void) {
  check_pools();
  check_config();
  repair_mod=(Addr)calloc(1,0xf00000);
  assert(repair_mod);
  check_routing();
  check_fallback();
  check_assignments();
  check_auto();
  free((void *)repair_mod);
  puts("PASS 2048 distinct country names, 23-byte bounds, valid/invalid INI settings");
  puts("PASS 64 country pairs x 4 seeds x 3 generations x 255 real team-table slots");
  puts("PASS exact global fallback for off/unknown teams, bounds, generation and truncation");
  puts("PASS mixed custom/country collisions in both orders, frozen readback, slot reuse and generation wrap");
  puts("PASS auto: real team-indexed chain, 12 aliases, cache/source changes, bounds and safe unknown/mixed fallback");
  return 0;
}
