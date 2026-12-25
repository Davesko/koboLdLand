// Hova lehet gyalog eljutni. Csak a saját gépen fut: a make bake és a walk_test használja.

#ifndef WALK_H
#define WALK_H

#include <stdbool.h>

#include "baked.h"

// A főváros teréről indulva bejárja az egész világot, a játék ütközésével és lejtőivel.
// A world_init után kell. Pár másodperc.
// Ha marad gödör, ahonnan nincs kiút, a pits végéhez írja, és újra bejárja a világot,
// amíg van ilyen. Visszaadja, hányat talált. pits: PIT_MAX elem, a végén üresek.
// real: a rács után az igazi mozgással is keres csapdát, lásd escape.h. Ez fél perc.
int walk_init(Pit *pits, bool real);
bool walk_reach(int x, int z); // Mezőben: oda is és onnan vissza is van út, repülés nélkül

#endif
