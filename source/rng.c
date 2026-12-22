#include "rng.h"

void rng_init(Rng *rng, uint32_t seed)
{
    // A xorshift nulla állapotból soha nem mozdulna ki.
    rng->state = seed ? seed : 0x6B6F6231;
}

uint32_t rng_next(Rng *rng)
{
    uint32_t x = rng->state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng->state = x;
    return x;
}

int rng_range(Rng *rng, int min, int max)
{
    // Szorzás osztás helyett: az ARM9-ben nincs osztó utasítás.
    uint32_t span = (uint32_t)(max - min) + 1;
    return min + (int)(((uint64_t)rng_next(rng) * span) >> 32);
}

bool rng_chance(Rng *rng, int chance, int out_of)
{
    return rng_range(rng, 1, out_of) <= chance;
}
