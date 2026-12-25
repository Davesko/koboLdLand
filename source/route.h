// Útkereső a térképekhez: a járható mezőkön, hidakon, réveken, portálokon és
// barlangokon át vezető legrövidebb út. A céltól visszafelé árad szét,
// képkockánként keveset lépve, és a saját helyről bármikor kiolvasható.

#ifndef ROUTE_H
#define ROUTE_H

#include <stdbool.h>
#include <stdint.h>

#include "regions.h"

typedef struct { int16_t x, z; bool jump; } RoutePoint; // jump: ide kapun át érkezett

#define ROUTE_LINKS 48 // Ennyi szabadtéri átjáró fér el. A route_test szól, ha már kevés.

void route_init(void); // A world_init után
// Képkockánként: honnan hova. Szobából a kijáratig, szobába a bejáratáig visz.
void route_update(int x, int z, int tx, int tz);
void route_stop(void);
bool route_widen(void); // Ahonnan nem járható a legközelebbi út: messzebbre is számol. Hamis, ha már kész.
// Az út mezői a játékostól a cél felé. 0: még nincs kész, vagy nem vezet oda út.
int route_trace(int x, int z, RoutePoint *out, int max);
int route_far(int x, int z); // Hány mező az út a célig, vagy az első kapuig. 0: nincs út
int route_cost(int x, int z); // Mennyire van innen a cél, a route_update mércéjével. -1: nem tudni
const Passage *route_gate(void); // Az első kapu a legutóbb kiolvasott úton, vagy NULL

#endif
