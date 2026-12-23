// Útkereső a térképekhez: a járható mezőkön, hidakon, réveken, portálokon és
// barlangokon át vezető legrövidebb út. A céltól visszafelé árad szét,
// képkockánként keveset lépve, és a saját helyről bármikor kiolvasható.

#ifndef ROUTE_H
#define ROUTE_H

#include <stdbool.h>
#include <stdint.h>

#include "regions.h"

typedef struct { int16_t x, z; bool jump; } RoutePoint; // jump: ide kapun át érkezett

void route_init(void); // A world_init után
// Képkockánként: honnan hova. Szobából a kijáratig, szobába a bejáratáig visz.
void route_update(int x, int z, int tx, int tz);
void route_stop(void);
// Az út mezői a játékostól a cél felé. 0: még nincs kész, vagy nem vezet oda út.
int route_trace(int x, int z, RoutePoint *out, int max);
const Passage *route_gate(void); // Az első kapu a legutóbb kiolvasott úton, vagy NULL

#endif
