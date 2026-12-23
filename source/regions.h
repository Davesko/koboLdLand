#ifndef REGIONS_H
#define REGIONS_H
#include <stdbool.h>
#include <stdint.h>
// A világ egyetlen nagy rács, a mezőit a land modul számolja. Bal oldalon a három
// otthoni kontinens (shape.c), jobb oldalon egymás alatt a két portálvilág és az
// Alvilág, a szélén a Tengerfenék. A kültér alatt több sorban a szobák, legalul a
// csarnokok. A REALM_ és ABYSS_ állandók, a SOUTH és a FAR_SOUTH a content/ rajzának
// mezőin értendők, minden függvény a világ mezőin.

// ROOM(név, szélesség, magasság). Soronként 15 szoba van, 32 mezőnként egy, a
// rajzuk a places.def-ben van. Az ajtajuk a déli fal közepén áll. Új szoba csak
// a lista végére kerülhet.
#define ROOM_LIST(ROOM) \
    ROOM(TAVERN,24,16) ROOM(FORGE,24,16) ROOM(OBSERVATORY,16,16) ROOM(MINE,24,24) \
    ROOM(OFFICE,16,16) ROOM(VELVET,24,16) ROOM(TOBACCO,16,16) ROOM(GUILD,16,16) \
    ROOM(SMITHY,16,16) ROOM(CATHEDRAL,24,24) ROOM(CASINO,24,16) ROOM(ARCHIVE,24,16) \
    ROOM(SEWER,24,24) ROOM(BALLROOM,24,16) ROOM(SHIPBAR,16,16) \
    ROOM(TAILOR,16,16) ROOM(BOWYER,16,16) ROOM(MAGIC,16,16) ROOM(BAKERY,16,16) \
    ROOM(JEWELER,16,16) ROOM(FLAT,16,16) ROOM(SQUAT,16,16) ROOM(BATH,24,16) \
    ROOM(FIRE_TEMPLE,24,24) ROOM(FIRE_SMITH,16,16) ROOM(FIRE_INN,24,16) ROOM(FIRE_GOODS,16,16) \
    ROOM(ICE_TEMPLE,24,24) ROOM(ICE_SMITH,16,16) ROOM(ICE_INN,24,16) ROOM(FURRIER,16,16) \
    ROOM(HUT,16,16) ROOM(WITCH,16,16) ROOM(CRYPT,24,16) ROOM(LAVA_SMITH,16,16) \
    ROOM(GOLD_INN,24,16) ROOM(GOLD_BOWS,16,16) ROOM(OLD_TREE,24,24) ROOM(GOLD_SMITH,16,16) \
    ROOM(PALACE,24,24) ROOM(SAND_SMITH,16,16) ROOM(SAND_TEMPLE,24,24) ROOM(BAZAAR,24,16) \
    ROOM(SAND_INN,24,16) ROOM(PYRAMID,24,24) \
    ROOM(DEEP_INN,24,16) ROOM(DEEP_SMITH,16,16) ROOM(LOST_TEMPLE,24,24) ROOM(JUNGLE_SHOP,16,16) \
    ROOM(SMOKE_SHOP,16,16) ROOM(EMBER_SHOP,16,16) ROOM(BELLS,16,16) ROOM(SALTS,16,16) ROOM(PRISMS,16,16) \
    ROOM(DEN,16,16) ROOM(GOLDBUTT,24,24)
#define ROOM(name,w,h) ROOM_##name,
enum { ROOM_LIST(ROOM) ROOM_COUNT };
#undef ROOM
enum {
    REGION_WIDTH=4032, OUTDOOR_DEPTH=2304, // A plan.h elrendezésének négy és félszerese
    HOME_WIDTH=304,
    REALM_X=320, REALM_DEPTH=152, REALM_TWO=168, REALM_THREE=336, DEEP_DEPTH=176,
    REALM_WIDTH=160, ABYSS_X=496, ABYSS_WIDTH=144, ABYSS_DEPTH=176,
    ROOM_TOP=OUTDOOR_DEPTH+8, ROOMS_ACROSS=15,
    HALL_TOP=ROOM_TOP+(ROOM_COUNT+ROOMS_ACROSS-1)/ROOMS_ACROSS*32,
    HALL_Z=HALL_TOP+12, HALL_DOOR=HALL_TOP+21, WORLD_END=HALL_TOP+24,
    HALL_COUNT=12, HALL_GATE=12 // Az első csarnok kapuja a gates[] tömbben
};
#define ROOM_LEFT(k) (32*((k)%ROOMS_ACROSS))
#define ROOM_NORTH(k) (ROOM_TOP+32*((k)/ROOMS_ACROSS))
#define ROOM(name,w,h) name##_X=ROOM_LEFT(ROOM_##name)+(w)/2, name##_Z=ROOM_NORTH(ROOM_##name)+(h)-2,
enum { ROOM_LIST(ROOM) ROOM_DOORS_END }; // Az ajtók helye: TAVERN_X, TAVERN_Z...
#undef ROOM
#define IN_ROOM(name,dx,dz) ROOM_LEFT(ROOM_##name)+(dx), ROOM_NORTH(ROOM_##name)+(dz)
int room_index(int x,int z); // ROOM_..., kint és csarnokban -1

typedef struct { int x,z,w,h; } Area;
Area area_at(int x,int z); // A szoba, csarnok vagy világ, amelyikben a hely van
int realm(int x,int z);    // 0: otthon, 1: Túlfüst, 2: Hamutál, 3: Alvilág, 4: Tengerfenék. Szobában 0.
enum { REALM_HOME, REALM_SMOKE, REALM_EMBER, REALM_DEEP, REALM_ABYSS };

// Települések: ott az alsó kijelző az egész hely térképét mutatja.
typedef struct { int16_t x,z,w,h; const char *name; } Settlement;
extern const Settlement *const settlements; // A világ mezőin
extern const int settlement_count;
// A főváros falai közt nincs vad: ami oda esne, a nyugati kapu előtti rétre kerül.
void hunting_ground(int *x,int *z);
const Settlement *settlement_at(int x,int z); // NULL: vadon
void regions_init(void);
extern int boss_home_x,boss_home_y; // A Bányarém fekhelye, 1/16 mező // A plan_init előtt kell a kapuk helye, utána a világbeli helyek
Area plan_area_at(int x,int z); // Ugyanaz, mint az area_at, az elrendezés mezőin (plan.h)
int continent(int x,int z);     // 1: zöld nyugat, 2: tüzes kelet, 3: jeges észak, 0: sziget, tenger vagy más világ

enum { PASS_DOOR, PASS_FERRY, PASS_HALL, PASS_SMOKE, PASS_EMBER, PASS_CAVE };
typedef struct {
    int x,z,tx,tz;
    const char *label;
    uint8_t kind;
    uint8_t need; // A főszál ennyi leadott feladata után nyílik
} Passage;
extern const Passage *const gates;
extern const int gate_count;
const Passage *near_gate(int x,int z);
bool indoor(int z);
bool in_hall(int z);
int inner_x(int x);          // A csarnok közepe
int inner_gate(int x,int z); // A szoba vagy a csarnok külső kapuja
int story_need(int x,int z); // A főszál ennyi leadott feladata után járható be a táj
#define SOUTH 176          // Otthon innen délre kezdődnek a sötét tájak
#define FAR_SOUTH 320      // Innen délre pedig az Aranyerdő, a sivatag és a dzsungel
const char *waypoint(int x,int z,int *tx,int *tz);
int dungeon(int area); // 0: nem dungeon, különben 1-től a csarnok sorszáma
int habitat(int x,int z);
// A vidékek, ahogy a habitat() adja. Innen felfelé a csarnokok.
enum { GREEN, COAST, FIRE, ICE, GROVE, TOWN, CAVERN, SEA, LAIR, SWAMP, GRAVES, GEESE,
       DARKWOOD, LAVAFIELD, BLACK_ICE, DREAM, ASHTRAY,
       GOLDWOOD, DESERT, JUNGLE, DEPTHS, ABYSS, HARTWOOD, AMBER, STORMPEAK, FIRST_HALL };
bool sanctuary(int area);

// A hely fénye, ködje és részecskéi.
enum { MOOD_CLEAR, MOOD_FIRE, MOOD_ICE, MOOD_NIGHT, MOOD_LAVA, MOOD_BLACK, MOOD_SMOKE,
       MOOD_ASHTRAY, MOOD_GOLD, MOOD_DESERT, MOOD_JUNGLE, MOOD_DEEP, MOOD_ABYSS, MOOD_ROOM, MOOD_CAVE, MOODS };
int mood(int x,int z);
#endif
