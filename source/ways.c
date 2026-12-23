#include "ways.h"

#include <stdlib.h>
#include <string.h>

#include "fx.h"
#include "plan.h"

#define GRID_W (PLAN_WIDTH / 8)
#define GRID_D (PLAN_DEPTH / 8)
#define FINE   32   // A tárolt pontok egy mezőn belüli finomsága
#define REACH  5    // Ennyi tervrajzmezőre ér el egy szakasz hatása
#define BENDS  5    // Egy ív ennyi egyenes szakaszból áll
#define WAY_MAX  9000
#define SEEN_MAX 60000 // A first 16 bites

typedef struct
{
    int16_t x, z, dx, dz; // Kezdőpont és irány, 1/32 mező
    uint8_t kind, width;  // Fél szélesség, 1/16 világmező
    uint8_t rise0, rise1; // 1/8 mező
} Way;

static Way list[WAY_MAX];
static uint16_t first[GRID_D * GRID_W + 1]; // Darabonként a seen tömb része
static uint16_t seen[SEEN_MAX];
static int count;

typedef struct { int u, v; } Point; // 1/256 mező

static bool paved(int x, int z)
{
    GroundId g = plan_ground(x, z);
    return g == GROUND_PATH || g == GROUND_BRIDGE;
}

static void add(Point a, Point b, int kind, int width, int rise0, int rise1)
{
    if (count == WAY_MAX)
        return;
    list[count++] = (Way){ a.u * FINE / 256, a.v * FINE / 256, (b.u - a.u) * FINE / 256, (b.v - a.v) * FINE / 256,
                           kind, width, rise0, rise1 };
}

static const int8_t way[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };

// A darab k oldalán átmenő út helye az oldal mentén, 1/256 mezőben, vagy -1.
static int crossing(int cx, int cz, int k, int kind)
{
    int ax = cx + way[k][0], az = cz + way[k][1];
    if (ax < 0 || az < 0 || ax >= GRID_W || az >= GRID_D || plan_deep(cx, cz) || plan_deep(ax, az))
        return -1;
    const PlanBlock *block = plan_block(cx, cz);
    if (block && block == plan_block(ax, az))
        return -1;
    int low = -1, high = -1;
    for (int i = 0; i < 8 && kind == WAY_RIVER; i++)
    {
        int x = cx * 8 + (k == 1 ? 7 : k == 3 ? 0 : i), z = cz * 8 + (k == 2 ? 7 : k == 0 ? 0 : i);
        bool here = plan_ground(x, z) == GROUND_WATER && plan_ground(x + way[k][0], z + way[k][1]) == GROUND_WATER;
        if (here && low < 0)
            low = i;
        if (here && (high < 0 || high == i - 1))
            high = i;
    }
    if (kind == WAY_RIVER && !plan_river(cx, cz) && !plan_river(ax, az))
        return -1;
    if (kind == WAY_TRAIL)
    {
        if (!(plan_trails(cx, cz) >> k & 1) || crossing(cx, cz, k, WAY_ROAD) >= 0)
            return -1;
        low = 3;
        high = 4;
    }
    if (kind == WAY_ROAD)
    {
        if (!(plan_roads(cx, cz) >> k & 1))
            return -1;
        // A rajz felőli oldal mondja meg a helyét, a vadonban középen van.
        const bool here = block || plan_site(cx, cz), there = plan_block(ax, az) || plan_site(ax, az);
        low = high = -1;
        for (int i = 0; i < 8 && (here || there); i++)
        {
            int x = cx * 8 + (k == 1 ? 7 : k == 3 ? 0 : i), z = cz * 8 + (k == 2 ? 7 : k == 0 ? 0 : i);
            if (!(here ? paved(x, z) : paved(x + way[k][0], z + way[k][1])))
                continue;
            low = low < 0 ? i : low;
            high = high < 0 || high == i - 1 ? i : high;
        }
        if (low < 0)
        {
            low = 3;
            high = 4;
        }
    }
    if (low < 0)
        return -1;
    bool drawn = block || plan_site(cx, cz) || plan_block(ax, az) || plan_site(ax, az);
    int middle = (low + high + 1) * 128;
    // A kézi rajznál pontosan illeszkedik, a vadonban szabadon kanyarog.
    if (plan_block(cx, cz) || plan_block(ax, az))
        return middle;
    int ex = cx * 2 + way[k][0], ez = cz * 2 + way[k][1]; // Az oldalé, mindkét darabról ugyanaz
    int swing = drawn ? 300 : !plan_dry(cx, cz) || !plan_dry(ax, az) ? 160 : 640;
    return middle + (int)(plan_hash(ex + 700 * kind, ez + 31) % (2 * swing)) - swing;
}

static Point side(int cx, int cz, int k, int at, int in)
{
    int u = cx * 2048, v = cz * 2048;
    if (k & 1)
        return (Point){ u + (k == 1 ? 2048 - in : in), v + at };
    return (Point){ u + at, v + (k == 2 ? 2048 - in : in) };
}

static void piece(int cx, int cz, int kind, void (*place)(int, int, int, int, int *, int *))
{
    bool drawn = plan_block(cx, cz) || plan_site(cx, cz);
    int at[4], ends = 0, rise[4];
    Point control[4], node = { 0, 0 };
    int width = kind == WAY_ROAD ? 38 : kind == WAY_TRAIL ? 20 : 0;
    for (int k = 0; k < 4; k++)
    {
        at[k] = crossing(cx, cz, k, kind);
        if (at[k] < 0)
            continue;
        control[k] = side(cx, cz, k, at[k], 760);
        rise[k] = (plan_rise(cx, cz) + plan_rise(cx + way[k][0], cz + way[k][1])) * 4;
        node.u += control[k].u;
        node.v += control[k].v;
        ends++;
    }
    if (!ends)
        return;
    node.u /= ends;
    node.v /= ends;
    if (ends == 1 && !drawn)
        node = (Point){ cx * 2048 + 1024, cz * 2048 + 1024 };
    for (int k = 0; k < 4; k++)
    {
        if (at[k] < 0)
            continue;
        Point from = side(cx, cz, k, at[k], 0);
        int end = plan_rise(cx, cz) * 8, broad = width;
        if (drawn)
        {
            // A rajz széléig egyenes, onnan a rajz betűi folytatják.
            Point inner = side(cx, cz, k, kind == WAY_TRAIL ? 1024 : at[k], 0), on;
            place(cx, cz, inner.u - (k == 1), inner.v - (k == 2), &on.u, &on.v);
            add(from, on, kind, broad ? broad : 100, rise[k], end);
            continue;
        }
        Point last = from;
        for (int i = 1; i <= BENDS; i++)
        {
            int t = i * 256 / BENDS, r = 256 - t;
            Point p = { (from.u / 16 * (r * r / 16) + control[k].u / 16 * (2 * r * t / 16) + node.u / 16 * (t * t / 16)) / 256,
                        (from.v / 16 * (r * r / 16) + control[k].v / 16 * (2 * r * t / 16) + node.v / 16 * (t * t / 16)) / 256 };
            if (kind == WAY_RIVER)
                broad = 84 + plan_hash(cx * 5 + i, cz * 5 + k) % 56;
            add(last, p, kind, broad, rise[k] + (end - rise[k]) * (i - 1) / BENDS, rise[k] + (end - rise[k]) * i / BENDS);
            last = p;
        }
    }
}

void ways_init(void (*place)(int, int, int, int, int *, int *))
{
    static uint16_t fill[GRID_D * GRID_W];
    count = 0;
    for (int cz = 0; cz < GRID_D; cz++)
        for (int cx = 0; cx < GRID_W; cx++)
            for (int kind = 0; kind < WAY_KINDS; kind++)
                piece(cx, cz, kind, place);
    // Kétszer megy végig: előbb számol, aztán tölt.
    memset(first, 0, sizeof(first));
    for (int pass = 0; pass < 2; pass++)
    {
        for (int i = 0; i < count; i++)
        {
            const Way *w = &list[i];
            int ax = w->x, bx = w->x + w->dx, az = w->z, bz = w->z + w->dz, r = REACH * FINE;
            int x0 = ((ax < bx ? ax : bx) - r) / (8 * FINE), x1 = ((ax > bx ? ax : bx) + r) / (8 * FINE);
            int z0 = ((az < bz ? az : bz) - r) / (8 * FINE), z1 = ((az > bz ? az : bz) + r) / (8 * FINE);
            for (int z = z0 < 0 ? 0 : z0; z <= z1 && z < GRID_D; z++)
                for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < GRID_W; x++)
                {
                    int c = z * GRID_W + x;
                    if (!pass)
                        first[c + 1]++;
                    else if (first[c] + fill[c] < SEEN_MAX)
                        seen[first[c] + fill[c]++] = i;
                }
        }
        if (!pass)
        {
            for (int c = 0; c < GRID_D * GRID_W; c++)
                first[c + 1] += first[c];
            memset(fill, 0, sizeof(fill));
        }
    }
}

void ways_near(int u, int v, WayNear *out)
{
    int cx = u >> 11, cz = v >> 11;
    for (int k = 0; k < WAY_KINDS; k++)
        out->far[k] = WAY_FAR;
    out->rise = 0;
    if ((unsigned)cx >= GRID_W || (unsigned)cz >= GRID_D)
        return;
    int x = u * FINE / 256, z = v * FINE / 256;
    int32_t best[WAY_KINDS] = { 1 << 30, 1 << 30, 1 << 30 };
    for (int i = first[cz * GRID_W + cx]; i < SEEN_MAX && i < first[cz * GRID_W + cx + 1]; i++)
    {
        const Way *w = &list[seen[i]];
        int px = x - w->x, pz = z - w->z, dot = px * w->dx + pz * w->dz, len = w->dx * w->dx + w->dz * w->dz, t = 0;
        if (dot > 0 && len)
        {
            t = dot >= len ? 256 : len > 1 << 22 ? dot / (len >> 8) : dot * 256 / len;
            px -= w->dx * t >> 8;
            pz -= w->dz * t >> 8;
        }
        int32_t d = px * px + pz * pz;
        if (d >= best[w->kind])
            continue;
        best[w->kind] = d;
        out->width[w->kind] = w->width * 16;
        if (w->kind == WAY_TRAIL)
            out->rise = (w->rise0 * 256 + (w->rise1 - w->rise0) * t) * 2; // 1/8 mezőből 20.12
    }
    for (int k = 0; k < WAY_KINDS; k++)
        if (best[k] < 170 * 170)
            out->far[k] = fx_sqrt_int(best[k] * 64) * 9 / 2; // 1/32 tervrajzmezőből 1/256 világmező
}
