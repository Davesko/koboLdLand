// Utak és folyók nyomvonala darabról darabra. Az út a könnyebb terepet keresi, ezért
// kanyarog, és szívesen torkollik egy meglévőbe. A folyó a legközelebbi tengerig fut.

#ifndef ROADS_H
#define ROADS_H

#include <stdint.h>

#include "plan.h"

#define ROADS_W (PLAN_WIDTH / 8)
#define ROADS_D (PLAN_DEPTH / 8)
#define ROAD_NODES 90
#define ROAD_EXITS 16
// Egy darab nehézsége: 1-60. Folyón csak keresztben megy út, kézi rajzra csak a kapujáig.
enum { ROAD_RIVER = 64, ROAD_SEA = 254, ROAD_FRAME = 255 };

typedef struct
{
    int16_t cell[ROAD_EXITS]; // A kézi rajz szélső darabjai, ahonnan út indul
    uint8_t way[ROAD_EXITS];  // É 0, K 1, D 2, Ny 3
    int exits;
} RoadNode;

// A link bitjei: É 1, K 2, D 4, Ny 8.
void roads_build(uint8_t link[ROADS_D][ROADS_W], const uint8_t cost[ROADS_D][ROADS_W], const RoadNode *nodes, int count);
void roads_river(uint8_t link[ROADS_D][ROADS_W], const uint8_t cost[ROADS_D][ROADS_W], int from, int salt);

#endif
