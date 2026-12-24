// A meredek hegyoldalra nem lehet felfutni, az utakon viszont mindenhová fel lehet jutni.

#include <assert.h>
#include <stdio.h>

#include "baked.h"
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
        world_push_out(x, z, FX(0.25));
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

// A gödör legmélyebb szabad pontjáról indul, és valamelyik irányba ki kell jutnia.
static bool climbs_out(const Pit *p)
{
    int32_t best = INT32_MAX, low_x = 0, low_z = 0;
    while (world_stream((p->x + p->w / 2) * FX_ONE, (p->z + p->h / 2) * FX_ONE, WORLD_ALL)) { }
    for (int cz = p->z; cz < p->z + p->h; cz++)
        for (int cx = p->x; cx < p->x + p->w; cx++)
        {
            int32_t x = cx * FX_ONE + FX_ONE / 2, z = cz * FX_ONE + FX_ONE / 2, h = world_height(x, z);
            if (h >= best || !world_chunk(cx >> 3, cz >> 3) || !world_free(x, z, FX(0.25)))
                continue;
            best = h;
            low_x = x;
            low_z = z;
        }
    for (int way = 0; way < 16 && best < INT32_MAX; way++)
    {
        int32_t x = low_x, z = low_z;
        while (world_stream(x, z, WORLD_ALL)) { }
        for (int leg = 0; leg < 12; leg++)
        {
            // 16 irány körben, és kicsit kígyózik: a fát kikerüli.
            static const int16_t wave[16] = { 0, 1567, 2896, 3784, 4096, 3784, 2896, 1567, 0, -1567, -2896, -3784, -4096, -3784, -2896, -1567 };
            int turn = way + leg % 3 - 1;
            run(&x, &z, wave[turn & 15], wave[(turn + 4) & 15], 60, false);
            if (!baked_pit(x >> 12, z >> 12))
                return true;
        }
    }
    return best == INT32_MAX;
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
    int pits = 0, closed = 0;
    for (const Pit *p = baked()->pits; pits < PIT_MAX && p->w; p++, pits++)
        if (!climbs_out(p))
        {
            printf("Nem lehet kimászni: %d %d (%d x %d)\n", p->x, p->z, p->w, p->h);
            closed++;
        }
    printf("Gödör: %d, zárva: %d\n", pits, closed);
    assert(pits && !closed);
    puts("A meredek hegyoldalak próbája sikerült.");
}
