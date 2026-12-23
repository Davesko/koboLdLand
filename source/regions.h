#ifndef REGIONS_H
#define REGIONS_H
#include <stdbool.h>
#include <stdint.h>
// A kültér alatt a szobák sora van, legalul a dungeonök csarnokai.
enum {
    REGION_WIDTH=288, OUTDOOR_DEPTH=192,
    ROOM_Z=212, ROOM_SPOT=213, ROOM_DOOR=214,
    HALL_TOP=232, HALL_Z=244, HALL_DOOR=253, WORLD_END=256,
    HALL_COUNT=9, HALL_GATE=12 // Az első csarnok kapuja a gates[] tömbben
};
typedef struct {
    int x,z,tx,tz;
    const char *label;
} Passage;
extern const Passage gates[];
extern const int gate_count;
const Passage *near_gate(int x,int z);
bool indoor(int z);
bool in_hall(int z);
int inner_x(int x,int z);   // A szoba vagy a csarnok közepe
int inner_z(int z);
int inner_gate(int x,int z); // A szoba vagy a csarnok külső kapuja
int hall_players(int hall); // 0-tól számozva: legalább ennyien kellenek hozzá
const char *waypoint(int x,int z,int *tx,int *tz);
int dungeon(int area); // 0: nem dungeon, különben 1-től a csarnok sorszáma
int habitat(int x,int z);
int resident(int area,int slot);
// A vidékek, ahogy a habitat() adja. Innen felfelé a csarnokok.
enum { GREEN, COAST, FIRE, ICE, GROVE, TOWN, CAVERN, SEA, LAIR, SWAMP, GRAVES, GEESE, FIRST_HALL };
bool sanctuary(int area);
#endif
