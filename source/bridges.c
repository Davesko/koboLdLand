#include "bridges.h"

#include <stdlib.h>

#include "baked.h"
#include "fx.h"

#define RAIL FX(0.55) // Ekkora ugrással már át lehet lépni a korláton
#define BODY FX(0.3)

static BridgeSpan spans[BRIDGE_MAX];
static int count;
static bool chosen;

void bridges_use(const Bridge *all, int number)
{
    count = number;
    chosen = true;
    for (int i = 0; i < count; i++)
    {
        const Bridge *b = &all[i];
        BridgeSpan *s = &spans[i];
        int32_t dx = (b->x1 - b->x0) * 256, dz = (b->z1 - b->z0) * 256;
        s->x = b->x0 * 256;
        s->z = b->z0 * 256;
        s->length = fx_length(dx, dz);
        s->ux = (int64_t)dx * FX_ONE / s->length;
        s->uz = (int64_t)dz * FX_ONE / s->length;
        s->y0 = b->y0 * 16;
        s->y1 = b->y1 * 16;
        s->half = b->half * 256;
        s->arch = (b->arch & 63) * 256;
        s->shore0 = !(b->arch & 64);
        s->shore1 = !(b->arch & 128);
    }
}

void bridges_init(void)
{
    if (!chosen)
        bridges_use(baked()->bridges, baked()->bridge_count);
}
int bridges_count(void) { return count; }
const BridgeSpan *bridges_span(int i) { return &spans[i]; }

const BridgeSpan *bridges_at(int32_t x, int32_t z, int32_t margin, int32_t slack, int32_t *along, int32_t *side)
{
    for (int i = 0; i < count; i++)
    {
        const BridgeSpan *s = &spans[i];
        int32_t dx = x - s->x, dz = z - s->z, far = s->length + s->half + margin;
        if (dx > far || dx < -far || dz > far || dz < -far)
            continue;
        int32_t a = fx_mul(dx, s->ux) + fx_mul(dz, s->uz), b = fx_mul(dz, s->ux) - fx_mul(dx, s->uz);
        if (a < -slack || a > s->length + slack || abs(b) > s->half + margin)
            continue;
        *along = a;
        *side = b;
        return s;
    }
    return NULL;
}

bool bridges_rail(int32_t x, int32_t z)
{
    int32_t along, side;
    const BridgeSpan *s = bridges_at(x, z, FX(0.35), 0, &along, &side);
    return s && abs(side) > s->half - FX(0.2);
}

int bridges_ramp(int x, int z, int32_t *level)
{
    int most = 0;
    for (int i = 0; i < count; i++)
    {
        const BridgeSpan *s = &spans[i];
        int32_t dx = x * FX_ONE - s->x, dz = z * FX_ONE - s->z, far = s->length + FX(9);
        if (dx > far || dx < -far || dz > far || dz < -far)
            continue;
        int32_t a = fx_mul(dx, s->ux) + fx_mul(dz, s->uz), out = abs(fx_mul(dz, s->ux) - fx_mul(dx, s->uz)) - s->half - FX(1.8);
        bool end = a > s->length / 2;
        if (!(end ? s->shore1 : s->shore0))
            continue;
        a = end ? a - s->length : -a;
        if (a < -FX(2) || a > FX(6.5) || out > FX(4))
            continue;
        int near = 256 - fx_clamp((a - FX(2)) / 72, 0, 256), beside = 256 - fx_clamp(out / 64, 0, 256);
        if (near * beside >> 8 <= most)
            continue;
        most = near * beside >> 8;
        *level = end ? s->y1 : s->y0;
    }
    return most;
}

int32_t bridges_deck(int32_t x, int32_t z, int32_t none)
{
    // A mezők a pálya végén ferdén is vágódhatnak: egy mezőnyivel túl is a végének a magassága.
    int32_t along, side;
    const BridgeSpan *s = bridges_at(x, z, FX(1.5), FX(1.5), &along, &side);
    return s ? bridges_height(s, along) : none;
}

int32_t bridges_height(const BridgeSpan *s, int32_t along)
{
    int32_t t = (int64_t)fx_clamp(along, 0, s->length) * FX_ONE / s->length;
    return s->y0 + fx_mul(s->y1 - s->y0, t) + fx_mul(s->arch, fx_mul(t, FX_ONE - t) * 4);
}

bool bridges_over(int x, int z)
{
    int32_t along, side;
    return bridges_at(x * FX_ONE + FX_ONE / 2, z * FX_ONE + FX_ONE / 2, FX(0.7), 0, &along, &side) != NULL;
}

bool bridges_beside(int x, int z)
{
    int32_t along, side;
    return bridges_at(x * FX_ONE + FX_ONE / 2, z * FX_ONE + FX_ONE / 2, FX(6), 0, &along, &side) != NULL;
}

void bridges_hold(int32_t *x, int32_t *z, int32_t from_x, int32_t from_z, int32_t y)
{
    int32_t along, side;
    const BridgeSpan *s = bridges_at(from_x, from_z, 0, 0, &along, &side);
    if (!s)
        return;
    int32_t deck = bridges_height(s, along);
    if (y < deck - FX(0.5) || y > deck + RAIL)
        return; // Alatta úszik, vagy épp átugorja
    int32_t dx = *x - s->x, dz = *z - s->z, out = fx_mul(dz, s->ux) - fx_mul(dx, s->uz), edge = s->half - BODY;
    int32_t back = out > edge ? edge - out : out < -edge ? -edge - out : 0;
    *x -= fx_mul(back, s->uz);
    *z += fx_mul(back, s->ux);
}
