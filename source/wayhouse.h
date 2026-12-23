// A pihenőhelyek a játékos felől: a fogadós és a reptetőmester alakja, a kínálatuk,
// az út a madár hátán, és hogy hova tér magához, aki elesett.

#ifndef WAYHOUSE_H
#define WAYHOUSE_H

#include "camera.h"
#include "hero.h"

bool wayhouse_offer(const Hero *hero); // Itt lehet szólni valakihez
const char *wayhouse_hint(const Hero *hero); // Vagy NULL
void wayhouse_open(Hero *hero);
void wayhouse_push_out(int32_t *x, int32_t *z);
void wayhouse_draw(int32_t x, int32_t z, int frame);

bool wayhouse_flying(void);
void wayhouse_stop(void);
// Repülés közben a hero_update helyett. Hova érkezett: a pihenőhely, útközben -1.
int wayhouse_fly(Hero *hero);

#endif
