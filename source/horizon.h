// A látóhatár: a messzi hegyek igazi körvonala. Körbenéz a tájon, irányonként a
// legmagasabb csúcsot keresi, és képkockánként csak egy irányt számol újra.

#ifndef HORIZON_H
#define HORIZON_H

#include "camera.h"
#include "gfx.h"

void horizon_update(int32_t x, int32_t y, int32_t z); // Kint, minden képkockában
// A sky hívja, a kamerához tolt mátrixszal. radius: ilyen messze kerül, GPU egységben.
void horizon_draw(const Camera *camera, int32_t radius, rgb haze, rgb color);

#endif
