// A bejárható nagy világ a tervrajzból (plan) számolva, mezőnként, menet közben.
//
// A rajz csak azt mondja meg, melyik táj merre van. A partok, a hegyláncok és a
// tájhatárok sima mezőkből jönnek, az utak és a folyók görbék (ways). A települések
// és a helyszínek kétszeres méretben állnak bennük. Ugyanarra a mezőre mindig
// ugyanazt adja, minden gépen.

#ifndef LAND_H
#define LAND_H

#include "world.h"

#define LAND_BLOCK 36 // Egy 8x8-as darab ennyi mező széles kint

typedef struct
{
    uint8_t ground, prop;
} LandCell;

void land_init(void); // A plan_init után
LandCell land_cell(int x, int z);          // Csak kültér
GroundId land_ground(int x, int z);
// Egy mezősarok magassága. A hosszú lejtők, a hegyek és az utak völgyei.
int32_t land_height(int x, int z);

// Átváltás a rajz (content/, regions.c) mezője és a világé között. A szobák és a csarnokok csak
// lejjebb csúsznak. A kész világbeli belső helyet a from_plan békén hagyja.
void land_to_plan(int x, int z, int *px, int *pz);
void land_from_plan(int px, int pz, int *x, int *z);
// Ugyanez az elrendezés mezőivel, lásd plan.h. Csak kültér.
void land_to_layout(int x, int z, int *px, int *pz);
void land_from_layout(int px, int pz, int *x, int *z);
#define LAND_FIX(spot) do { int fix_x, fix_z; land_from_plan((spot).x, (spot).z, &fix_x, &fix_z); \
                            (spot).x = fix_x; (spot).z = fix_z; } while (0)

// Milyen messze van az út vagy ösvény közepe, mezőben. 99: a közelben nincs.
int land_road(int x, int z);

// A make bake segédei. A gyűrött sík pontja fél mezőben mért helyen, 1/256 tervrajzmező.
// Igaz, ha a hely kézi rajzon áll.
bool land_sheet(int hx, int hz, int *u, int *v);
bool land_wet(int x, int z); // Víz vagy láva volna itt, ha nem menne arra út vagy híd

#endif
