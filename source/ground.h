// Körök és sávok a talajra simulva: előjelek, lökéshullámok, célzás.

#ifndef GROUND_H
#define GROUND_H

#include <nds.h>

// Világkoordináták, a sugarak is fixpontosak. lift: ennyivel a talaj fölött.
void ground_ring(int32_t x, int32_t z, int32_t inner, int32_t outer, int32_t lift, rgb color);
void ground_strip(int x0, int x1, int y0, int y1, int32_t lift, rgb color); // 1/16 mező
// Lapos nyílhegy a dx, dz irányba (FX_ONE hosszú).
void ground_arrow(int32_t x, int32_t z, int32_t dx, int32_t dz, int32_t size, int32_t lift, rgb color);
// Átlátszó korong növekvő belsővel és éles szegéllyel. done: 0-256.
void ground_warning(int32_t x, int32_t z, int32_t radius, int done, rgb color);

#endif
