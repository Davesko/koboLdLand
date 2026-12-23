// Ajtók, portálok, révek és dungeonkapuk: jelük a világban és a belépés.

#ifndef DOORS_H
#define DOORS_H

#include "regions.h"

// Amelyik átjáróba a hős most belesétált, vagy NULL. A révhez és a dungeonokhoz
// gomb kell, azokba nem lehet véletlenül belelépni.
const Passage *doors_walked(int32_t x, int32_t z);
void doors_draw(int32_t x, int32_t z, int frame);

#endif
