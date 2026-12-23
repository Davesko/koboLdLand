// A hátasok és a kísérők modelljei dobozokból.

#ifndef BEASTS_H
#define BEASTS_H

#include <nds.h>
#include <stdbool.h>

bool beast_floats(int pet); // Lebeg vagy repül, nem a földön jár
// animal: PET_BYTE, vagy hátas, vagy kísérő. moving: 0-31, stride: a lépés szöge.
void beast_draw(int animal, int32_t x, int32_t y, int32_t z, int16_t yaw, int16_t stride,
                int moving, bool aloft, int frame);

#endif
