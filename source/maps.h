// Kincses térképek: egy szint és egy mag. A magból jön, melyik csarnokba visz,
// ki az ura, kik az őrei, mik a feladatai és mi a különös szabálya. Az alaprajz
// a csarnoké marad. A térkép csak a győzelemkor fogy el, és újabbat ad.
// A lapok a játékosnál vannak, a gazda csak a megnyitottat ismeri (GradeView).

#ifndef MAPS_H
#define MAPS_H

#include <stdbool.h>
#include <stdint.h>

#include "grades.h"

#define MAP_MAX   6   // Ennyi lap fér el
#define MAP_FIRST 35  // Ettől a szinttől hull, és a legkisebb szintje is ennyi
#define MAP_LAST  60  // LEVEL_MAX felett az ellenfelek fokozatot kapnak
#define MAP_REACH 10  // Ennyivel lehet a játékos szintje felett
#define MAP_LIVE  128 // GradeView.grade: térképes menet, az alsó hét bit a szint
#define MAP_DONE  128 // HAUL_MAP n: egy bejárt térkép után jött, a régi lap elfogy

typedef struct
{
    uint8_t level, seed; // level 0: üres hely
} TreasureMap;

typedef struct
{
    TreasureMap list[MAP_MAX];
    uint8_t spare[4];
} Maps;
_Static_assert(sizeof(Maps) == 16, "A Maps mérete a mentés része");

struct NetParty;

// Mit rejt a mag
int map_hall(int seed);  // 0-tól
int map_lord(int seed);  // Melyik csarnok ura, 0-tól
int map_boss(int seed);  // MOB_
int map_guard(int seed, int wave, int i); // MOB_, i: 0-2
int map_goal(int seed, int wave);         // GOAL_
int map_rule(int seed);
void map_name(int seed, char *out, int size);

// A saját lapjaim
extern Maps maps_mine;
void maps_clean(Maps *m);
int maps_count(void);
// Új lap. A magot addig keresi, amíg nyitott csarnokba visz. Hamis: tele van jobbakkal.
bool maps_add(int level, uint32_t random, bool (*open)(int hall));
void maps_see(const GradeView *g); // Képkockánként: melyik menetben vagyok
void maps_done(void);              // Az utolsó menet lapja elfogy

// A gazdánál
bool map_live(const GradeView *g);
int map_level(const GradeView *g);
int map_power(const GradeView *g); // LEVEL_MAX feletti rész, fokozatként számít
bool map_allowed(int player_level, int level);
int maps_level(const struct NetParty *p, bool boss);
void maps_lord(struct NetParty *p, int x, int z); // A térkép ura, a főboss helyén
void maps_guard(struct NetParty *p, int slot, int x, int z); // Az úr segítője
void maps_loot(struct NetParty *p, int i, int j);            // Legyőztek valakit: térkép és ráadás

#endif
