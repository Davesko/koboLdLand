// Lapos jelek a földön: körök, sávok, oszlopok. A helyet a hívó mátrixa adja,
// a távolságok hálózati egységben értendők, 16 egy mező.

#ifndef FLOOR_DRAW_H
#define FLOOR_DRAW_H

#include "gfx.h"

#define FLOOR_SOLID (POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(5) | POLY_FOG)
#define FLOOR_FLAT(alpha, id) (POLY_ALPHA(alpha) | POLY_CULL_NONE | POLY_ID(id) | POLY_FOG)
#define FLOOR_STEP 128 // Egy egység a GPU koordinátáiban

void floor_point(int x, int z, int lift);
void floor_ring(int x, int z, int inner, int outer, int lift, rgb color);
void floor_area(int x0, int z0, int x1, int z1, int lift, rgb color);
void floor_pillar(int x, int z, int height, int size, int tile, rgb color);

#endif
