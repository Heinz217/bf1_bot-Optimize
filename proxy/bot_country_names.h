#ifndef BF1BOT_COUNTRY_NAMES_H
#define BF1BOT_COUNTRY_NAMES_H

/* ASCII transliterations keep every First.Last callsign inside the native
   23-byte limit. Each pool has 16 distinct first names and 16 surnames; the
   resulting 256 combinations cover all 255 naming slots without a suffix. */
enum BotNameCountry {
  BOT_NAME_OFF, BOT_NAME_BRITAIN, BOT_NAME_GERMANY, BOT_NAME_FRANCE,
  BOT_NAME_USA, BOT_NAME_ITALY, BOT_NAME_AUSTRIA_HUNGARY, BOT_NAME_OTTOMAN,
  BOT_NAME_RUSSIA, BOT_NAME_COUNTRY_COUNT, BOT_NAME_AUTO=BOT_NAME_COUNTRY_COUNT
};

static const struct {
  const wchar_t *key;
  const char *first[16], *last[16];
} bot_country_names[BOT_NAME_COUNTRY_COUNT] = {
  {L"off", {0}, {0}},
  {L"britain",
   {"Arthur","George","William","Edward","Alfred","Frederick","Henry","Albert",
    "Thomas","Walter","Harold","Ernest","Percy","Reginald","Cecil","Sidney"},
   {"Smith","Brown","Taylor","Wilson","Evans","Thomas","Roberts","Walker",
    "Wright","Thompson","White","Hughes","Edwards","Green","Hall","Clarke"}},
  {L"germany",
   {"Friedrich","Wilhelm","Heinrich","Otto","Karl","Ernst","Walter","Hermann",
    "Paul","Hans","August","Richard","Kurt","Fritz","Emil","Ludwig"},
   {"Mueller","Schmidt","Schneider","Fischer","Weber","Wagner","Becker","Schulz",
    "Hoffmann","Schaefer","Koch","Bauer","Richter","Klein","Wolf","Schroeder"}},
  {L"france",
   {"Jean","Pierre","Louis","Henri","Marcel","Andre","Rene","Lucien",
    "Emile","Jules","Paul","Leon","Maurice","Georges","Gaston","Charles"},
   {"Martin","Bernard","Dubois","Fontaine","Robert","Richard","Petit","Durand",
    "Leroy","Moreau","Simon","Laurent","Lefebvre","Michel","Garcia","Roux"}},
  {L"usa",
   {"John","James","William","Charles","Joseph","Frank","Robert","Edward",
    "Thomas","Harry","Walter","Albert","Samuel","Clarence","Roy","Raymond"},
   {"Johnson","Williams","Jones","Miller","Davis","Anderson","Moore","Jackson",
    "Harris","Lewis","Robinson","Young","Allen","King","Scott","Baker"}},
  {L"italy",
   {"Giuseppe","Giovanni","Antonio","Luigi","Francesco","Carlo","Pietro","Mario",
    "Angelo","Vincenzo","Domenico","Alberto","Enrico","Paolo","Umberto","Giorgio"},
   {"Rossi","Russo","Ferrari","Esposito","Bianchi","Romano","Colombo","Ricci",
    "Marino","Greco","Bruno","Gallo","Conti","DeLuca","Costa","Giordano"}},
  {L"austria_hungary",
   {"Franz","Josef","Karl","Anton","Leopold","Rudolf","Ferdinand","Johann",
    "Alois","Gustav","Otto","Emil","Jan","Miklos","Istvan","Laszlo"},
   {"Gruber","Huber","Mayer","Hofer","Steiner","Leitner","Berger","Winkler",
    "Novak","Svoboda","Dvorak","Horvath","Kovacs","Nagy","Farkas","Kiss"}},
  {L"ottoman",
   {"Mehmet","Mustafa","Ahmet","Ali","Huseyin","Hasan","Ibrahim","Ismail",
    "Osman","Yusuf","Suleyman","Abdullah","Halil","Recep","Salih","Mahmut"},
   {"Kemal","Riza","Nuri","Cemal","Enver","Fethi","Cevdet","Refik",
    "Tevfik","Kazim","Sami","Hakim","Sabri","Fahri","Asim","Ziya"}},
  {L"russia",
   {"Ivan","Nikolai","Alexei","Dmitri","Mikhail","Sergei","Vasily","Pavel",
    "Pyotr","Andrei","Fyodor","Grigori","Viktor","Boris","Stepan","Yuri"},
   {"Ivanov","Petrov","Smirnov","Kuznetsov","Popov","Sokolov","Lebedev","Kozlov",
    "Novikov","Morozov","Volkov","Solovyov","Vasilyev","Zaitsev","Pavlov","Semenov"}}
};

#endif
