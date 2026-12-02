/* The server processes ordinary deployment selection itself. An optional elite
   attempt must commit the requested faction appearance and primary weapon. */
static const char *const elite_names[] = {"Sentry", "Flamethrower", "AntiTank", "Raider", "Runner"};
static unsigned elite_mask, elite_limit;
static ULONGLONG elite_cooldown;
static SRWLOCK elite_lock = SRWLOCK_INIT;

static struct EliteSeat {
  Addr player;
  unsigned bot;
  ULONGLONG after;
} elite_seats[2][256];

static volatile LONG elite_building[256];

static struct EliteRecovery {
  Addr player, world;
  unsigned generation, team, failed;
} elite_recovery[256];

static unsigned elite_cursor[2], elite_generation;
static Addr elite_world;
static ULONGLONG elite_refused[2][5];

typedef struct {
  Addr player, kit, world;
  unsigned bot, team, kind, generation;
  struct EliteSeat *seat;
  unsigned ordinary, failed;
  bool fallback, passthrough;
} EliteAttempt;

static _Thread_local EliteAttempt *elite_attempt;

static unsigned elite_config(void) {
  WCHAR list[160];
  elite_mask = 0;
  if (GetPrivateProfileIntW(L"elite_kits", L"enabled", 0, g_tweakpath) != 1)
    return 0;
  elite_limit = GetPrivateProfileIntW(L"elite_kits", L"max_per_team", 1, g_tweakpath);
  if (!elite_limit || elite_limit > 256)
    return 0;
  elite_cooldown =
      1000ULL * GetPrivateProfileIntW(L"elite_kits", L"respawn_cooldown_s", 120, g_tweakpath);
  DWORD len = GetPrivateProfileStringW(L"elite_kits", L"classes", L"Sentry,Flamethrower", list, 160,
                                       g_tweakpath);
  WCHAR *comment = wcspbrk(list, L";#");
  if (len >= 159 && !comment)
    return 0;
  if (comment)
    *comment = 0;
  WCHAR *ctx = NULL;
  for (WCHAR *tok = wcstok_s(list, L",", &ctx); tok; tok = wcstok_s(NULL, L",", &ctx)) {
    while (*tok == L' ' || *tok == L'\t')
      ++tok;
    size_t n = wcslen(tok);
    while (n && (tok[n - 1] == L' ' || tok[n - 1] == L'\t'))
      tok[--n] = 0;
    const WCHAR *const names[] = {L"Sentry", L"Flamethrower", L"AntiTank", L"Raider", L"Runner"};
    for (unsigned i = 0; i < 5; i++)
      if (!_wcsicmp(names[i], tok))
        elite_mask |= 1u << i;
  }
  return elite_mask ? 4u : 0u;
}

static unsigned elite_type(Addr kit) {
  static const char *const teams[] = {"AHU", "UK",  "GER", "USA", "OTM", "ITA",
                                      "FRA", "RUS", "BOL", "UKG", "OTT", "UKM"};
  char path[48];
  Addr name = spot_ptr(kit + 0x10);
  if (!name || !spot_read(name, path, sizeof path) || !memchr(path, 0, sizeof path) ||
      _strnicmp(path, "Gameplay/Kits/", 14))
    return 5;
  const char *leaf = path + 14;
  for (unsigned f = 0; f < sizeof(teams) / sizeof(*teams); f++) {
    size_t n = strlen(teams[f]);
    if (_strnicmp(leaf, teams[f], n))
      continue;
    for (unsigned i = 0; i < 5; i++)
      if (!_stricmp(leaf + n, elite_names[i]))
        return i;
  }
  return 5;
}

static Addr elite_choices(Addr kit, unsigned field) {
  Addr group = spot_ptr(kit + field), rows = group ? spot_ptr(group + 0x10) : 0;
  if (!rows || spot_int(rows - 4) - 1u >= 16)
    return 0;
  Addr first = spot_ptr(rows);
  return first ? spot_ptr(first + 0x20) : 0;
}

static bool elite_contains(Addr choices, Addr item) {
  unsigned n = choices ? spot_int(choices - 4) : 0;
  if (!item || !n || n > 256)
    return false;
  for (unsigned i = 0; i < n; i++)
    if (spot_ptr(choices + 8 * i) == item)
      return true;
  return false;
}

static bool elite_readback(EliteAttempt *a) {
  unsigned wa = spot_int(spot_game + 0x34a7998), ap = spot_int(spot_game + 0x3497f10);
  if (ap < 0x1de0 || wa < ap || wa > 0x4000)
    return false;
  Addr rows = spot_ptr(a->player + wa + 0x740), end = spot_ptr(a->player + wa + 0x748);
  Addr vis = spot_ptr(a->player + ap + 8), vend = spot_ptr(a->player + ap + 0x10);
  if (!rows || end < rows || end - rows < 0x60 || !vis || vend <= vis || vend - vis > 128 * 8)
    return false;
  Addr actual = spot_ptr(rows + 8);
  Addr submitted = spot_ptr(repair_mod + 0xeb5540 + 128 * a->bot);
  if ((!a->fallback || submitted) && actual != submitted)
    return false;
  if (!elite_contains(elite_choices(a->kit, 0x50), actual))
    return false;
  return elite_contains(elite_choices(a->kit, 0x30), spot_ptr(vis));
}

static unsigned elite_choose(Addr p, unsigned bot, Addr kits, unsigned ordinary, unsigned skip) {
  EliteAttempt *a = elite_attempt;
  if (!a || a->player != p || a->bot != bot || a->seat || ordinary >= 4)
    return ordinary;
  if (a->fallback) {
    Addr rows = spot_ptr(kits + 0x28);
    unsigned n = rows ? spot_int(rows - 4) : 0;
    if (n > 32)
      return UINT32_MAX;
    for (unsigned k = 0; k < 4; k++) {
      unsigned cls = (ordinary + k) & 3;
      if (cls >= n || ((a->failed | skip) & (1u << cls)))
        continue;
      Addr kit = spot_ptr(rows + 8 * cls);
      if (kit) {
        a->kit = kit;
        a->ordinary = cls;
        return cls;
      }
    }
    return UINT32_MAX;
  }
  unsigned team = spot_int(p + 0x1c34);
  if (!playing_team(team) || spot_ptr(p) != spot_game + PLAYER_VT ||
      spot_ptr(p + 0x38) != (UINT64_C(0x4246314400000000) + bot + 1) ||
      spot_ptr(repair_mod + 0xbb1c00 + 8 * bot) != p)
    return ordinary;
  Addr world = spot_ptr(repair_mod + 0xbadbe8);
  unsigned generation = spot_int(repair_mod + MOD_GENERATION);
  if (!world)
    return ordinary;
  AcquireSRWLockExclusive(&elite_lock);
  if (world != elite_world || generation != elite_generation) {
    memset(elite_seats, 0, sizeof elite_seats);
    memset(elite_cursor, 0, sizeof elite_cursor);
    memset(elite_refused, 0, sizeof elite_refused);
    elite_world = world;
    elite_generation = generation;
  }
  ULONGLONG now = GetTickCount64();
  struct EliteSeat *open = NULL;
  for (unsigned t = 0; t < 2; t++)
    for (unsigned j = 0; j < elite_limit; j++) {
      struct EliteSeat *s = &elite_seats[t][j];
      if (s->player && (s->bot == bot || spot_ptr(repair_mod + 0xbb1c00 + s->bot * 8) != s->player ||
                        spot_int(s->player + 0x1c34) != t + 1)) {
        s->player = 0;
        s->after = now + elite_cooldown;
      }
      if (t + 1 == team && !open && !s->player && now >= s->after)
        open = s;
    }
  if (open) {
    Addr rows = spot_ptr(kits + 0x28);
    unsigned count = rows ? spot_int(rows - 4) : 0;
    unsigned choices[5] = {0};
    for (unsigned i = 4; i < count && count <= 32; i++) {
      Addr kit = spot_ptr(rows + 8 * i);
      unsigned k = kit ? elite_type(kit) : 5;
      if (k < 5 && (elite_mask & (1u << k)) && now >= elite_refused[team - 1][k])
        choices[k] = i;
    }
    for (unsigned j = 0; j < 5; j++) {
      unsigned k = (elite_cursor[team - 1] + j) % 5;
      if (!choices[k])
        continue;
      ordinary = choices[k];
      elite_cursor[team - 1] = (k + 1) % 5;
      a->kit = spot_ptr(rows + 8 * ordinary);
      a->world = world;
      a->generation = generation;
      a->team = team;
      a->kind = k;
      a->seat = open;
      *open = (struct EliteSeat){.player = p, .bot = bot};
      break;
    }
  }
  ReleaseSRWLockExclusive(&elite_lock);
  return ordinary;
}

static BYTE elite_build_once(Addr player, unsigned bot, Addr context) {
  typedef BYTE (*Build)(Addr, unsigned, Addr);
  Build build = (Build)(repair_mod + 0xf63c0);
  struct EliteRecovery *retry = &elite_recovery[bot];
  Addr world = spot_ptr(repair_mod + 0xbadbe8);
  unsigned gen = spot_int(repair_mod + MOD_GENERATION), team = spot_int(player + 0x1c34);
  if (retry->player != player || retry->world != world || retry->generation != gen ||
      retry->team != team)
    *retry = (struct EliteRecovery){0};
  EliteAttempt a = {.player = player, .bot = bot};
  if (!retry->player) {
    elite_attempt = &a;
    BYTE result = build(player, bot, context);
    elite_attempt = NULL;
    if (!a.seat)
      return result;
    bool verified = result && elite_readback(&a);
    AcquireSRWLockExclusive(&elite_lock);
    bool current = a.world == spot_ptr(repair_mod + 0xbadbe8) &&
                   a.generation == spot_int(repair_mod + MOD_GENERATION) && a.world == elite_world &&
                   a.generation == elite_generation && a.seat->player == player && a.seat->bot == bot &&
                   spot_ptr(repair_mod + 0xbb1c00 + 8 * bot) == player &&
                   spot_int(player + 0x1c34) == a.team;
    if (current && !verified) {
      *a.seat = (struct EliteSeat){0};
      elite_refused[a.team - 1][a.kind] = GetTickCount64() + 30000;
    }
    ReleaseSRWLockExclusive(&elite_lock);
    if (!current)
      return 0;
    plog("elite_deployment team=%u bot=%u kit=%s verified=%u", a.team, bot, elite_names[a.kind],
         verified);
    if (verified)
      return 1;
    *retry = (struct EliteRecovery){.player = player, .world = world, .generation = gen, .team = team};
  }
  EliteAttempt fallback = {.player = player, .bot = bot, .fallback = true, .failed = retry->failed};
  elite_attempt = &fallback;
  BYTE result = build(player, bot, context);
  elite_attempt = NULL;
  if (fallback.passthrough || (result && fallback.kit && elite_readback(&fallback))) {
    *retry = (struct EliteRecovery){0};
    return result;
  }
  /* A previous kit is still on the server. Retry another allowed ordinary class
     on the next native build, restarting once the current faction is exhausted. */
  retry->failed = fallback.kit ? retry->failed | (1u << fallback.ordinary) : 0;
  return 0;
}

static BYTE elite_build(Addr player, unsigned bot, Addr context) {
  typedef BYTE (*Build)(Addr, unsigned, Addr);
  if (bot >= 256 || !elite_mask)
    return ((Build)(repair_mod + 0xf63c0))(player, bot, context);
  if (InterlockedCompareExchange(elite_building + bot, 1, 0))
    return 0;
  EliteAttempt *outer = elite_attempt;
  BYTE result = elite_build_once(player, bot, context);
  elite_attempt = outer;
  InterlockedExchange(elite_building + bot, 0);
  return result;
}
