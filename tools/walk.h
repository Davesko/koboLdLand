// Hova lehet gyalog eljutni. Csak a saját gépen fut: a make bake és a walk_test használja.

#ifndef WALK_H
#define WALK_H

#include <stdbool.h>

// A főváros teréről indulva bejárja az egész világot, a játék ütközésével és lejtőivel.
// A world_init után kell. Pár másodperc.
void walk_init(void);
bool walk_reach(int x, int z); // Mezőben: oda is és onnan vissza is van út, repülés nélkül

#endif
