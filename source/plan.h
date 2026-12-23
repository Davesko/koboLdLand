// A világ tervrajza: a content/ kézzel rajzolt térképe, a saját kis rácsán.
// Egy darabja 8x8 mező. Ebből nyújtja szét a land modul a bejárható világot, a
// szobákat és a csarnokokat pedig változatlanul adja vissza.

#ifndef PLAN_H
#define PLAN_H

#include "world.h"

enum { PLAN_WIDTH = 640, PLAN_DEPTH = 512, PLAN_FAR_SOUTH = 320 };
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
bool plan_river(int cx, int cz);
int plan_pools(int cx, int cz);   // Ennyi mezője víz vagy láva a 64-ből, ha szárazföld
bool plan_burning(int cx, int cz); // A tenger és a tavai lávából vannak
bool plan_place(int cx, int cz);  // Egyetlen rajzból való hely

// Kézi rajz, ami egyben, kétszeres méretben áll a világban. NULL: nincs ott.
typedef struct { int16_t x, z, w, h; } PlanBlock;
const PlanBlock *plan_block(int cx, int cz);

// Egyetlen 8x8-as helyszín a vadonban, szintén kétszeres méretben.
enum { PLAN_WILD, PLAN_SITE, PLAN_INN, PLAN_STRONGHOLD };
int plan_site(int cx, int cz);
int plan_rise(int cx, int cz);   // Ennyi mezővel emelkedik a táj fölé
int plan_roads(int cx, int cz);  // Főút iránya, ugyanígy
int plan_trails(int cx, int cz); // Ösvény iránya: É 1, K 2, D 4, Ny 8
int plan_zone(int cx, int cz);   // Résztáj, 1-től. 0: nincs

// Az átjárók a tervrajz mezőin, lásd regions.c.
typedef struct { int16_t x, z; } PlanSpot;
extern PlanSpot plan_gates[];
extern const int plan_gate_count;

#endif
