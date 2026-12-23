// A világ elrendezése 8x8 mezős darabokból. A földrészek alakját a shape adja, a kézzel
// rajzolt helyek (drawing) ezeken kapnak új helyet, köztük vadon nő, utak, folyók és új
// helyszínek. Ebből nyújtja szét a land a bejárható világot. A szobák és a csarnokok
// változatlanok.

#ifndef PLAN_H
#define PLAN_H

#include "world.h"

enum { PLAN_WIDTH = 896, PLAN_DEPTH = 512 };
enum { SMOKE_CX = 72, EMBER_CZ = 20, DEEP_CX = 72, DEEP_CZ = 41, ABYSS_CX = 92 }; // Az idegen világok sarkai, darabban
#define PLAN_END (WORLD_END - OUTDOOR_DEPTH + PLAN_DEPTH)

void plan_init(void);
static inline uint32_t plan_hash(int x, int z)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)z * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

GroundId plan_ground(int x, int z);
char plan_letter(int x, int z);
PropId plan_prop_of(char letter);
const char *plan_name(int x, int z);
char plan_piece(int cx, int cz);  // A 8x8-as darab betűje
GroundId plan_base(int cx, int cz);
int plan_hills(int cx, int cz);   // 0-6
bool plan_deep(int cx, int cz);   // Alvilág és Tengerfenék: barlang, a rajza marad
bool plan_dry(int cx, int cz);    // Szárazföld. A folyós és a tavacskás darab is az.
int plan_pools(int cx, int cz);   // Ennyi mezője víz vagy láva a 64-ből, ha szárazföld
bool plan_burning(int cx, int cz); // A tenger és a tavai lávából vannak
bool plan_place(int cx, int cz);  // Egyetlen rajzból való hely

// Átváltás a rajz (a content/ táblázatai, regions.c) és az elrendezés mezői közt. A
// vadonban csak a táj egyezik, a kézi rajzokon mezőre pontos.
void plan_new(int ox, int oz, int *x, int *z);
void plan_old(int x, int z, int *ox, int *oz);

// Kézi rajz, ami egyben, kétszeres méretben áll a világban. NULL: nincs ott.
typedef struct { int16_t x, z, w, h; } PlanBlock;
const PlanBlock *plan_block(int cx, int cz);

// Egyetlen 8x8-as helyszín a vadonban, szintén kétszeres méretben.
enum { PLAN_WILD, PLAN_SITE, PLAN_INN, PLAN_STRONGHOLD };
int plan_site(int cx, int cz);
int plan_rise(int cx, int cz);   // Ennyi mezővel emelkedik a táj fölé
int plan_roads(int cx, int cz);  // Főút iránya, ugyanígy
int plan_rivers(int cx, int cz);
int plan_land(int cx, int cz);   // LandId, lásd shape.h
int plan_trails(int cx, int cz); // Ösvény iránya: É 1, K 2, D 4, Ny 8
int plan_zone(int cx, int cz);   // Résztáj, 1-től. 0: nincs
// A résztáj neve és ura: melyik faj, hányan egy táborban. NULL: nincs több résztáj.
const char *plan_zone_lord(int zone, int *kind, int *min, int *max);

// Az átjárók a rajz mezőin, lásd regions.c.
typedef struct { int16_t x, z; } PlanSpot;
extern PlanSpot plan_gates[];
extern const int plan_gate_count;

#endif
