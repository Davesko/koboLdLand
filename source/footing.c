#include "footing.h"

#include <stdlib.h>
#include <string.h>

#include "baked.h"
#include "bridges.h"
#include "fx.h"
#include "slope.h"
#include "world.h"

#define SLOTS 64 // Egy 8 x 8-as négyzet darab
#define BODY  FX(0.25)

typedef struct { int16_t cx, cz; uint16_t rows[16], steep[16]; } Patch; // 1-es bit: ott nem lehet megállni. steep: mert meredek

static Patch *patches; // Az első kérésre foglalja le

void footing_reset(void)
{
    if (!patches)
        patches = malloc(SLOTS * sizeof(*patches));
    for (int i = 0; i < SLOTS && patches; i++)
        patches[i].cx = -1;
}

static bool loaded(int cx, int cz)
{
    for (int i = 0; i < 9; i++) // A lejtő és a nagy tárgyak miatt a szomszéd is kell
        if (!world_chunk(cx + i % 3 - 1, cz + i / 3 - 1))
            return false;
    return true;
}

static Patch *slot(int cx, int cz) { return &patches[(cz & 7) * 8 + (cx & 7)]; }

static const Patch *patch(int cx, int cz)
{
    if (!patches)
        footing_reset();
    if (!patches)
        return NULL;
    Patch *p = slot(cx, cz);
    if (p->cx == cx && p->cz == cz)
        return p;
    if (!loaded(cx, cz))
        return NULL;
    p->cx = cx;
    p->cz = cz;
    world_stamp(cx, cz, BODY, p->rows);
    memset(p->steep, 0, sizeof(p->steep));
    bool pit = baked_pit_in(cx * 8, cz * 8, 8);
    for (int i = 0; i < 256; i++)
    {
        int32_t x = cx * FX(8) + (i & 15) * FX(0.5) + FX(0.25), z = cz * FX(8) + (i >> 4) * FX(0.5) + FX(0.25);
        if (p->rows[i >> 4] >> (i & 15) & 1)
            continue;
        if (bridges_rail(x, z))
            p->rows[i >> 4] |= 1 << (i & 15);
        else if (slope_steep(x, z) && !(pit && baked_pit(x >> 12, z >> 12))) // A gödörből ki lehet kapaszkodni
        {
            p->rows[i >> 4] |= 1 << (i & 15);
            p->steep[i >> 4] |= 1 << (i & 15);
        }
    }
    return p;
}

void footing_update(int32_t x, int32_t z)
{
    // Csigavonalban a legközelebbi hiányzó darab.
    int cx = x >> 15, cz = z >> 15;
    for (int reach = 0; reach <= 3; reach++)
        for (int b = -reach; b <= reach; b++)
            for (int a = -reach; a <= reach; a += abs(b) == reach ? 1 : 2 * reach)
            {
                const Patch *p = patches ? slot(cx + a, cz + b) : NULL;
                if (p && (p->cx != cx + a || p->cz != cz + b) && patch(cx + a, cz + b))
                    return;
            }
}

bool footing_ready(int32_t x, int32_t z) { return patch(x >> 15, z >> 15) != NULL; }

bool footing_steep(int hx, int hz)
{
    const Patch *p = patch(hx >> 4, hz >> 4);
    return p && p->steep[hz & 15] >> (hx & 15) & 1;
}

bool footing_open(int hx, int hz)
{
    const Patch *p = patch(hx >> 4, hz >> 4);
    return !p || !(p->rows[hz & 15] >> (hx & 15) & 1);
}

// Nyolcad mezőnyi ráhagyással: a rács széle és a tárgy széle ennyivel eltérhet.
static bool fits(int32_t x, int32_t z)
{
    int ax = (x - FX(0.125)) >> 11, bx = (x + FX(0.125)) >> 11, az = (z - FX(0.125)) >> 11, bz = (z + FX(0.125)) >> 11;
    return footing_open(ax, az) && (ax == bx || footing_open(bx, az)) && (az == bz || (footing_open(ax, bz) && (ax == bx || footing_open(bx, bz))));
}

bool footing_clear(int32_t ax, int32_t az, int32_t bx, int32_t bz)
{
    int32_t dx = bx - ax, dz = bz - az;
    int steps = fx_length(dx, dz) / FX(0.25) + 1;
    // Meredek oldalból lecsúszik, onnan csak a szomszédig lát, és az sem lehet feljebb.
    if (!footing_open(ax >> 11, az >> 11) && slope_steep(ax, az) && (steps > 4 || world_height(bx, bz) > world_height(ax, az)))
        return false;
    for (int i = 1; i <= steps; i++)
        if (!fits(ax + dx * i / steps, az + dz * i / steps))
            return false;
    return true;
}

bool footing_gather(int hx, int hz, int side)
{
    for (int cz = hz >> 4; cz <= (hz + side - 1) >> 4; cz++)
        for (int cx = hx >> 4; cx <= (hx + side - 1) >> 4; cx++)
        {
            const Patch *p = patches ? slot(cx, cz) : NULL;
            if (p && (p->cx != cx || p->cz != cz) && patch(cx, cz))
                return false;
        }
    return true;
}
