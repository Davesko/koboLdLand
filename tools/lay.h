// Az utak magassága és a hidak helye. Csak a saját gépen fut, a make bake része.

#ifndef LAY_H
#define LAY_H

#include <stdbool.h>

#include "bridges.h"

// A world_init után, ways_use(NULL, 0) mellett. Úgy egyenget, hogy egyik út se legyen
// GRADE-nél meredekebb, de ahol lehet, a tájat kövesse. Visszaadja a szakaszok számát.
int lay_levels(unsigned char (*levels)[2], int max);
// A ways_use és egy újabb world_init után: hol megy víz fölött az út, és a rajzok hídjai.
int lay_bridges(Bridge *out, int max);
// Az i. útszakasz két vége a világban, mezőben. Hamis, ha az folyó. Előtte lay_gather.
int lay_gather(void); // Ennyi szakasz van
bool lay_piece(int i, double from[2], double to[2]);

#endif
