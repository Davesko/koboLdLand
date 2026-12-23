#define GFX_LISTS
#include "signs.h"

#include <nds.h>
#include <stdio.h>
#include <stdlib.h>

#include "gfx.h"
#include "regions.h"
#include "world.h"

// A két legközelebbi település ugyanazon a földrészen.
static void nearest(int x, int z, int found[2])
{
    int best[2] = { 1 << 30, 1 << 30 }, here = continent(x, z), far = realm(x, z);
    found[0] = found[1] = -1;
    for (int i = 0; i < settlement_count; i++)
    {
        const Settlement *s = &settlements[i];
        int cx = s->x + s->w / 2, cz = s->z + s->h / 2, dx = (cx - x) / 8, dz = (cz - z) / 8, d = dx * dx + dz * dz;
        if (d >= best[1] || realm(cx, cz) != far || continent(cx, cz) != here)
            continue;
        int k = d < best[0] ? 0 : 1;
        if (!k)
        {
            best[1] = best[0];
            found[1] = found[0];
        }
        best[k] = d;
        found[k] = i;
    }
}

static int way_to(int x, int z, const Settlement *s)
{
    return fx_heading((s->x + s->w / 2 - x) * 64, (s->z + s->h / 2 - z) * 64) & 32767;
}

void signs_draw(int x, int z, bool simple)
{
    static const rgb wood = RGB15(27, 20, 13);
    gfx_box(&(Box){ 0, -4, 0, 2, 52, 2, 30, TILE_BARK, TILE_BARK, TILE_BARK }, wood);
    int to[2];
    nearest(x, z, to);
    for (int i = 0; i < 2; i++)
    {
        if (to[i] < 0)
            continue;
        glPushMatrix();
        glRotateYi(way_to(x, z, &settlements[to[i]]));
        // A nyíl hegye a +z irányba mutat.
        gfx_box(&(Box){ 0, 36 - i * 13, 9, 2, 9, 13, 32, TILE_PLANKS, TILE_PLANKS, TILE_PLANKS }, WHITE);
        if (!simple)
            gfx_box(&(Box){ 0, 38 - i * 13, 24, 2, 5, 4, 32, TILE_PLANKS, TILE_PLANKS, TILE_PLANKS }, WHITE);
        glPopMatrix(1);
    }
}

const char *signs_read(int32_t x, int32_t z)
{
    static const char *const winds[8] = { "dél", "délkelet", "kelet", "északkelet", "észak", "északnyugat", "nyugat", "délnyugat" };
    static char text[96];
    int cx = x >> 12, cz = z >> 12, to[2];
    for (int i = 0; i < 25; i++)
    {
        int sx = cx + i % 5 - 2, sz = cz + i / 5 - 2;
        if (world_prop(sx, sz) != PROP_SIGNPOST)
            continue;
        nearest(sx, sz, to);
        if (to[0] < 0)
            return NULL;
        const Settlement *a = &settlements[to[0]], *b = to[1] < 0 ? NULL : &settlements[to[1]];
        int n = snprintf(text, sizeof(text), "%s: %s", a->name, winds[(way_to(sx, sz, a) + 2048) >> 12 & 7]);
        if (b)
            snprintf(text + n, sizeof(text) - n, ", %s: %s", b->name, winds[(way_to(sx, sz, b) + 2048) >> 12 & 7]);
        return text;
    }
    return NULL;
}
