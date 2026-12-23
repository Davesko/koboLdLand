// Merre nézzen és hol álljon, aki kilépett egy ajtón: az ajtó legyen mögötte.

#ifndef ARRIVE_H
#define ARRIVE_H

#include <stdint.h>

// A megérkezés mezője az átjáró szerint. Ha elfér, pár mezővel arrébb teszi, hogy
// a kamera ne a falba szoruljon. A visszaadott szög az, amerre a hős nézzen.
// A környéknek betöltve kell lennie (world_stream).
int16_t arrive_facing(int *x, int *z);

#endif
