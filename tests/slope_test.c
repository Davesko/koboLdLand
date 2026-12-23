// A meredek hegyoldalra nem lehet felfutni, az utakon viszont mindenhová fel lehet jutni.

#include <assert.h>
#include <stdio.h>

#include "land.h"
#include "regions.h"
#include "slope.h"
#include "world.h"

#define RUN 340

// Egyenesen fut dx, dz felé, közben ugrál is. Visszaadja, mennyit emelkedett.
static int32_t run(int32_t *x, int32_t *z, int32_t dx, int32_t dz, int frames, bool jump)
{
    int32_t start = world_height(*x, *z), y = start, vy = 0;
    for (int f = 0; f < frames; f++)
    {
        int32_t from_x = *x, from_z = *z;
        assert(world_stream(*x, *z, 9) >= 0);
        *x += fx_mul(dx, RUN);
        *z += fx_mul(dz, RUN);
        slope_hold(x, z, from_x, from_z, y);
        int32_t floor = world_height(*x, *z);
        if (y <= floor + FX(0.2) && jump)
            vy = 430;
        y += vy;
        vy -= 22;
        if (y <= floor || (!jump && y > floor))
        {
            y = floor;
            vy = 0;
        }
    }
    return world_height(*x, *z) - start;
}

int main(void)
{
    world_init();
    int tried = 0, climbed = 0, walked = 0, stuck = 0;
    for (int k = 0; k < 40000; k++)
    {
        int cx = 60 + k * 7919 % (REGION_WIDTH - 120), cz = 60 + (int)(k * 104729u % (OUTDOOR_DEPTH - 120));
        // Olyan fal lába, ami legalább öt mezőn át meredek.
        int32_t low = land_height(cx, cz), up = land_height(cx + 6, cz) - low;
        bool wall = up > FX(6);
        for (int i = 0; i < 6 && wall; i += 2)
            wall = land_height(cx + i + 2, cz) - land_height(cx + i, cz) > 2 * FX(1.0);
        if (!wall || land_ground(cx, cz) == GROUND_WATER || tried >= 24)
            continue;
        for (int jump = 0; jump < 2; jump++)
        {
            int32_t x = cx * FX_ONE, z = cz * FX_ONE;
            while (world_stream(x, z, WORLD_ALL)) { }
            tried++;
            climbed += run(&x, &z, FX_ONE, 0, 240, jump) > up * 3 / 4 && x > (cx + 5) * FX_ONE;
        }
    }
    printf("Fal: %d, átjutott: %d\n", tried, climbed);
    assert(tried >= 10 && climbed * 5 <= tried); // Aki oldalt megkerüli, az feljuthat
    // Sík és lankás helyen nem akad el.
    for (int k = 0; k < 20000 && walked < 60; k++)
    {
        int cx = 60 + k * 7919 % (REGION_WIDTH - 120), cz = 60 + (int)(k * 104729u % (OUTDOOR_DEPTH - 120));
        bool paved = true;
        for (int i = 0; i <= 6 && paved; i++)
            paved = land_road(cx + i, cz) <= 1;
        if (!paved)
            continue;
        int32_t x = cx * FX_ONE, z = cz * FX_ONE, from = x;
        while (world_stream(x, z, WORLD_ALL)) { }
        run(&x, &z, FX_ONE, 0, 60, false);
        walked++;
        stuck += x - from < 4 * FX_ONE;
    }
    printf("Út: %d, elakadt: %d\n", walked, stuck);
    assert(walked > 3 && !stuck);
    puts("A meredek hegyoldalak próbája sikerült.");
}
