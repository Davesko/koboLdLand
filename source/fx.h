// Fixpontos számolás: 20.12-es számok, FX_ONE = 1,0. A szög 32768 = teljes kör.

#ifndef FX_H
#define FX_H

#include <stdint.h>

#define FX_ONE 4096
#define FX(n) ((int32_t)((n) * FX_ONE)) // Csak fordítási idejű állandóra

static inline int32_t fx_mul(int32_t a, int32_t b)
{
    return (int32_t)(((int64_t)a * b) >> 12);
}

static inline int fx_clamp(int value, int min, int max)
{
    return value < min ? min : value > max ? max : value;
}

uint32_t fx_sqrt_int(uint32_t value);     // Egész szám gyöke
int32_t fx_length(int32_t x, int32_t z);  // Vízszintes hossz
int16_t fx_heading(int32_t x, int32_t z); // Ebbe az irányba néző szög

#endif
