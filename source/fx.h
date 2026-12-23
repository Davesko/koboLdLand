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

// Biztosan messzebb van-e, mint range. Gyökvonás nélkül, ezért a hosszú listákat
// előbb ezzel érdemes szűrni. A ráhagyás az fx_length kerekítése.
static inline int fx_beyond(int32_t dx, int32_t dz, int32_t range)
{
    range += 64;
    return dx > range || dx < -range || dz > range || dz < -range;
}

// Mennyit kell fordulni from-ból to felé a rövidebb úton, -16384..16383. A nyers
// különbség int16_t-ben tárolva egy teljes kört is jelenthet, ezért kell ez.
static inline int fx_turn(int from, int to)
{
    return ((to - from + 16384) & 32767) - 16384;
}

uint32_t fx_sqrt_int(uint32_t value);     // Egész szám gyöke
int32_t fx_length(int32_t x, int32_t z);  // Vízszintes hossz
int16_t fx_heading(int32_t x, int32_t z); // Ebbe az irányba néző szög

// Két pont távolságának négyzete, világpixelben. A világ akkora, hogy átlósan már
// túlcsordulna: a nagyon messzi egyszerűen nagyon messzi.
static inline int fx_span2(int x, int y, int a, int b)
{
    int dx = x - a, dy = y - b;
    if (dx > 30000 || dx < -30000 || dy > 30000 || dy < -30000)
        return 0x7fffffff;
    return dx * dx + dy * dy;
}

#endif
