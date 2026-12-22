// Véletlenszámok. Az állapot a hívóé, így a gazda konzol sorozata nem keveredik
// mással, és ugyanabból a magból mindig ugyanaz jön ki.

#ifndef RNG_H
#define RNG_H

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    uint32_t state;
} Rng;

void rng_init(Rng *rng, uint32_t seed);
uint32_t rng_next(Rng *rng);
int rng_range(Rng *rng, int min, int max); // Mindkét határ beleértve
bool rng_chance(Rng *rng, int chance, int out_of);

#endif
