// Füst, láng, szikrák és varázslatok.

#ifndef EFFECTS_H
#define EFFECTS_H

#include <nds.h>

void effects_init(void);
void effects_update(int32_t x, int32_t z, int frame); // A közeli tárgyak is füstölnek
void effects_draw(void);

void effects_puff(int32_t x, int32_t y, int32_t z);              // Varázsfüst
void effects_burst(int32_t x, int32_t y, int32_t z, rgb color); // Szétszálló szikrák
void effects_trail(int32_t x, int32_t y, int32_t z, rgb color, int size); // Lövedék csóvája
void effects_fire(int32_t x, int32_t y, int32_t z, int32_t area, int count);
void effects_cloud(int32_t x, int32_t y, int32_t z, int32_t area, int count, rgb color);
void effects_rise(int32_t x, int32_t y, int32_t z, int32_t area, int count, rgb color);
void effects_dust(int32_t x, int32_t y, int32_t z);

#endif
