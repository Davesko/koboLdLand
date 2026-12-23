// A nagy világ úthálózata. A rajz útjai rácsban futnak: innen csak az marad, hogy mi
// mivel van összekötve. Az új út a két vége közt a könnyebb terepet keresi.

#ifndef ROADS_H
#define ROADS_H

#include <stdint.h>

#include "plan.h"

#define ROADS_W (PLAN_WIDTH / 8)
#define ROADS_D (PLAN_DEPTH / 8)
enum { ROAD_FRAME = 255, ROAD_RIVER = 128 }; // Kézi rajz, csak a széléig jön út. Folyó: csak keresztben.

// link: É 1, K 2, D 4, Ny 8 bitek, be a rajzé, ki az új. cost: 1-127 egy darab nehézsége.
void roads_build(uint8_t link[ROADS_D][ROADS_W], const uint8_t cost[ROADS_D][ROADS_W]);

#endif
