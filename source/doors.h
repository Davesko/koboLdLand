// Ajtók, portálok, révek és dungeonkapuk: jelük a világban és a belépés.

#ifndef DOORS_H
#define DOORS_H

#include "regions.h"

// Az átjáró, ahová innen be lehet lépni, vagy NULL, ha nincs, vagy ha egy lakó
// közelebb áll nála. Magától senkit nem visz át: az A gomb vagy a térkép alatti
// szalag érintése kell hozzá.
const Passage *doors_here(int32_t x, int32_t z);
void doors_draw(int32_t x, int32_t z, int frame);

#endif
