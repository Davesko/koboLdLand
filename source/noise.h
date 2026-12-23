// Sima, ismételhető zaj a tájhoz. Beépítve gyors: a hullámhossz fordításkor ismert.

#ifndef NOISE_H
#define NOISE_H

#include <stdbool.h>
#include <stdint.h>

#include "fx.h"

static inline uint32_t noise_hash(int x, int z)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)z * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

static inline __attribute__((always_inline)) int floor_div(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

// Sima zaj 0 és FX_ONE között, wave mező hosszú hullámokkal. Beépítve a fordító az
// állandó wave osztásait szorzásra cseréli: a DS-en lassú az osztás.
static inline __attribute__((always_inline)) int32_t noise(int x, int z, int wave)
{
    int gx = floor_div(x, wave), gz = floor_div(z, wave);
    int32_t tx = (x - gx * wave) * FX_ONE / wave, tz = (z - gz * wave) * FX_ONE / wave;
    tx = fx_mul(fx_mul(tx, tx), 3 * FX_ONE - 2 * tx);
    tz = fx_mul(fx_mul(tz, tz), 3 * FX_ONE - 2 * tz);
    int32_t a = noise_hash(gx, gz) & 4095, b = noise_hash(gx + 1, gz) & 4095;
    int32_t c = noise_hash(gx, gz + 1) & 4095, d = noise_hash(gx + 1, gz + 1) & 4095;
    int32_t top = a + fx_mul(b - a, tx);
    int32_t bottom = c + fx_mul(d - c, tx);
    return top + fx_mul(bottom - top, tz);
}

// Elforgatott zaj: a rácsa nem esik egybe a mezőkével, ezért nem ad négyzetes foltot.
static inline __attribute__((always_inline)) int32_t noise_turned(int x, int z, int wave)
{
    return noise((x * 13 + z * 8) >> 4, (z * 13 - x * 8) >> 4, wave);
}

static inline int clamp(int v, int low, int high) { return v < low ? low : v > high ? high : v; }
static inline int clamp_to(int v, int limit) { return clamp(v, -limit, limit); }

#endif
