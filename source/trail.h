// A követett cél útja a világban: a route.c nagytérképes útja az igazi út közepére
// simítva. Ebből lesznek az aranyszínű nyomok és a kanyarokban álló fényoszlop.

#ifndef TRAIL_H
#define TRAIL_H

#include <stdbool.h>
#include <stdint.h>

#include "regions.h"

typedef struct { int32_t x, z; } TrailPoint;
#define TRAIL_POINTS 32

void trail_reset(void);
// Képkockánként, a route_update után. tx, tz: a cél vagy az első kapu, mezőben.
void trail_update(int32_t x, int32_t z, int tx, int tz);
bool trail_leads(int tx, int tz); // Épp ide vezet, és kész az út
// Hol álljon az oszlop: a következő kanyarban, a végén a célnál. Hamis: nincs kész út.
bool trail_bend(int32_t *x, int32_t *z);
int trail_points(const TrailPoint **points); // A lábunktól előre, legfeljebb TRAIL_POINTS
int trail_far(void); // Az út hossza a célig vagy az első kapuig, mezőben. 0: nem tudni
const Passage *trail_gate(void); // Az első kapu az úton, vagy NULL
bool trail_ends(void);           // A kanyar, amit mutat, már maga a cél vagy a kapu

// A nyom jelei a talajon: egyenlő közönként, a világhoz rögzítve. shift: ennyivel előrébb.
typedef struct { int32_t x, z, dx, dz, far; } TrailMark; // dx, dz: az irány, FX_ONE hosszú. far: a lábunktól
int trail_marks(TrailMark *out, int max, int32_t gap, int32_t shift);

#endif
