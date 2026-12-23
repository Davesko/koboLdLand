// A déli földrészek, az Alvilág és a Tengerfenék tárgyai. Dobozokból, mint a landmarks.

#ifndef WILDS_H
#define WILDS_H

#include "world.h"

// A mátrix a tárgy mezőjének közepén áll. Hamis, ha a tárgy nem ide tartozik.
bool wilds_draw(PropId prop, int x, int z, int seed, int frame, bool simple);
// Egy darab összes barlangfala. A mátrix a darab északnyugati sarkán áll.
void wilds_walls(const Chunk *chunk, int32_t eye_x, int32_t eye_z);

#endif
