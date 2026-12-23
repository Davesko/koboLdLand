#ifndef REGIONS_H
#define REGIONS_H
#include <stdbool.h>
#include <stdint.h>
// A világ egyetlen nagy rács. Bal oldalon az otthoni kontinensek, jobb oldalon
// egymás alatt a két portálvilág, a kültér alatt a szobák, legalul a csarnokok.
enum {
    REGION_WIDTH=480, OUTDOOR_DEPTH=320, HOME_WIDTH=304,
    REALM_X=320, REALM_DEPTH=152, REALM_TWO=168,
    ROOM_TOP=328,
    HALL_TOP=360, HALL_Z=372, HALL_DOOR=381, WORLD_END=384,
    HALL_COUNT=9, HALL_GATE=12 // Az első csarnok kapuja a gates[] tömbben
};

// ROOM(név, szélesség, magasság). A k. szoba bal felső sarka 32*k, ROOM_TOP,
// a rajza a places.def-ben van. Az ajtaja a déli fal közepén áll.
#define ROOM_LIST(ROOM) \
    ROOM(TAVERN,24,16) ROOM(FORGE,24,16) ROOM(OBSERVATORY,16,16) ROOM(MINE,24,24) \
    ROOM(OFFICE,16,16) ROOM(VELVET,24,16) ROOM(TOBACCO,16,16) ROOM(GUILD,16,16) \
    ROOM(SMITHY,16,16) ROOM(CATHEDRAL,24,24) ROOM(CASINO,24,16) ROOM(ARCHIVE,24,16) \
    ROOM(SEWER,24,24) ROOM(BALLROOM,24,16) ROOM(SHIPBAR,16,16)
#define ROOM(name,w,h) ROOM_##name,
enum { ROOM_LIST(ROOM) ROOM_COUNT };
#undef ROOM
#define ROOM(name,w,h) name##_X=32*ROOM_##name+(w)/2, name##_Z=ROOM_TOP+(h)-2,
enum { ROOM_LIST(ROOM) ROOM_DOORS_END }; // Az ajtók helye: TAVERN_X, TAVERN_Z...
#undef ROOM
#define IN_ROOM(name,dx,dz) 32*ROOM_##name+(dx), ROOM_TOP+(dz)

typedef struct { int x,z,w,h; } Area;
Area area_at(int x,int z); // A szoba, csarnok vagy világ, amelyikben a hely van
int realm(int x,int z);    // 0: otthon, 1: Túlfüst, 2: Hamutál. Szobában 0.
enum { REALM_HOME, REALM_SMOKE, REALM_EMBER };

// Települések: ott az alsó kijelző az egész hely térképét mutatja.
typedef struct { int16_t x,z,w,h; const char *name; } Settlement;
extern const Settlement settlements[];
extern const int settlement_count;
const Settlement *settlement_at(int x,int z); // NULL: vadon

enum { PASS_DOOR, PASS_FERRY, PASS_HALL, PASS_SMOKE, PASS_EMBER };
typedef struct {
    int x,z,tx,tz;
    const char *label;
    uint8_t kind;
    uint8_t need; // A főszál ennyi leadott feladata után nyílik
} Passage;
extern const Passage gates[];
extern const int gate_count;
const Passage *near_gate(int x,int z);
bool indoor(int z);
bool in_hall(int z);
int inner_x(int x);          // A csarnok közepe
int inner_gate(int x,int z); // A szoba vagy a csarnok külső kapuja
int hall_players(int hall);  // 0-tól számozva: legalább ennyien kellenek hozzá
int story_need(int x,int z); // A főszál ennyi leadott feladata után járható be a táj
#define SOUTH 176          // Otthon innen délre kezdődnek a sötét tájak
const char *waypoint(int x,int z,int *tx,int *tz);
int dungeon(int area); // 0: nem dungeon, különben 1-től a csarnok sorszáma
int habitat(int x,int z);
int resident(int area,int slot);
// A vidékek, ahogy a habitat() adja. Innen felfelé a csarnokok.
enum { GREEN, COAST, FIRE, ICE, GROVE, TOWN, CAVERN, SEA, LAIR, SWAMP, GRAVES, GEESE,
       DARKWOOD, LAVAFIELD, BLACK_ICE, DREAM, ASHTRAY, FIRST_HALL };
bool sanctuary(int area);

// A hely fénye, ködje és részecskéi.
enum { MOOD_CLEAR, MOOD_FIRE, MOOD_ICE, MOOD_NIGHT, MOOD_LAVA, MOOD_BLACK, MOOD_SMOKE,
       MOOD_ASHTRAY, MOOD_ROOM, MOOD_CAVE, MOODS };
int mood(int x,int z);
#endif
