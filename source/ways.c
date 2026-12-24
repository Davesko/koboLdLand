#include "ways.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "baked.h"
#include "fx.h"
#include "plan.h"

#define GRID_W (PLAN_WIDTH / 8)
#define GRID_D (PLAN_DEPTH / 8)
#define FINE   32   // A tárolt pontok egy mezőn belüli finomsága
#define REACH  5    // Ennyi tervrajzmezőre ér el egy szakasz hatása
#define BENDS  5    // Egy ív ennyi egyenes szakaszból áll
#define WAY_MAX  WAY_PIECES

typedef struct
{
    int16_t x, z, dx, dz; // Kezdőpont és irány, 1/32 mező
    uint8_t kind, width;  // Fél szélesség, 1/16 világmező
    uint8_t rise0, rise1; // 1/8 mező
} Way;

// A nagy táblák a DSi 16 MB-jában, a halomban vannak: a program saját 3,5 MB-jába nem férnek.
static Way *list;
static uint16_t *seen;
static int first[GRID_D * GRID_W + 1]; // Darabonként a seen tömb része
static int count;
static const uint8_t (*levels)[2]; // NULL: még nincsenek kiszámolva
static bool chosen;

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

static bool frame(int cx, int cz) { return plan_block(cx, cz) || plan_site(cx, cz); }

static int links(int cx, int cz, int kind)
{
    if (plan_deep(cx, cz))
        return 0;
    return kind == WAY_RIVER ? plan_rivers(cx, cz) : kind == WAY_ROAD ? plan_roads(cx, cz) : plan_trails(cx, cz) & ~plan_roads(cx, cz);
}

// Minden darabban egy csomópont: az út a szomszédos csomópontok felezőpontjain megy
// át, köztük a csomópont felé hajlik. Így sehol nincs benne törés.
typedef struct { int16_t u, v; } Knot; // 1/32 mező
static Knot (*nodes)[GRID_D][GRID_W]; // Csak az építés idejére

// Ahol az út a kézi rajz k oldalán kilép, a darab külső szélén.
static Point gate(int cx, int cz, int k, int kind, int in)
{
    int low = -1, high = -1, u = cx * 2048, v = cz * 2048;
    for (int i = 0; i < 8 && kind == WAY_ROAD; i++)
    {
        if (!paved(cx * 8 + (k == 1 ? 7 : k == 3 ? 0 : i), cz * 8 + (k == 2 ? 7 : k == 0 ? 0 : i)))
            continue;
        low = low < 0 ? i : low;
        high = high < 0 || high == i - 1 ? i : high;
    }
    int at = low < 0 ? 1024 : (low + high + 1) * 128;
    if (k & 1)
        return (Point){ u + (k == 1 ? 2048 - in : in), v + at };
    return (Point){ u + at, v + (k == 2 ? 2048 - in : in) };
}

static Point node_of(int kind, int cx, int cz)
{
    return (Point){ nodes[kind][cz][cx].u * (256 / FINE), nodes[kind][cz][cx].v * (256 / FINE) };
}

// A szomszéd felé eső végpont, amin mindkét darab íve átmegy.
static Point meet(int kind, int cx, int cz, int k)
{
    int ax = cx + way[k][0], az = cz + way[k][1];
    if (frame(cx, cz))
        return gate(cx, cz, k, kind, 0);
    if (frame(ax, az))
        return gate(ax, az, (k + 2) & 3, kind, 0);
    Point a = node_of(kind, cx, cz), b = node_of(kind, ax, az);
    return (Point){ (a.u + b.u) / 2, (a.v + b.v) / 2 };
}

static void place_nodes(int kind)
{
    for (int turn = 0; turn < 7; turn++)
        for (int cz = 0; cz < GRID_D; cz++)
            for (int cx = 0; cx < GRID_W; cx++)
            {
                int bits = links(cx, cz, kind), ends = 0, u = 0, v = 0;
                if (!bits)
                    continue;
                int mid_u = cx * 2048 + 1024, mid_v = cz * 2048 + 1024;
                Point old = node_of(kind, cx, cz), to = { mid_u, mid_v };
                if (turn)
                {
                    // Kisimul: a két szomszédja közé húzódik, de a darabjában marad.
                    for (int k = 0; k < 4; k++)
                    {
                        if (!(bits >> k & 1))
                            continue;
                        Point p = meet(kind, cx, cz, k);
                        u += p.u;
                        v += p.v;
                        ends++;
                    }
                    to = ends > 1 ? (Point){ (u / ends * 3 + old.u) / 4, (v / ends * 3 + old.v) / 4 } : old;
                }
                if (turn == 0 || turn == 5)
                {
                    int swing = plan_dry(cx, cz) ? turn ? 520 : 700 : 100;
                    to.u += (int)(plan_hash(cx + 700 * kind, cz + turn) % (2 * swing)) - swing;
                    to.v += (int)(plan_hash(cx + 90, cz + 700 * kind + turn) % (2 * swing)) - swing;
                }
                if (kind == WAY_TRAIL && plan_roads(cx, cz))
                {
                    // Az ösvény az út ívébe torkollik.
                    Point r = node_of(WAY_ROAD, cx, cz);
                    int road = plan_roads(cx, cz), n = 0;
                    u = v = 0;
                    for (int k = 0; k < 4; k++)
                        if (road >> k & 1)
                        {
                            Point p = meet(WAY_ROAD, cx, cz, k);
                            u += p.u;
                            v += p.v;
                            n++;
                        }
                    to = n == 2 ? (Point){ (u / 2 + r.u) / 2, (v / 2 + r.v) / 2 } : r;
                }
                nodes[kind][cz][cx].u = fx_clamp(to.u, mid_u - 940, mid_u + 940) / (256 / FINE);
                nodes[kind][cz][cx].v = fx_clamp(to.v, mid_v - 940, mid_v + 940) / (256 / FINE);
            }
}

static void curve(Point a, Point c, Point b, int kind, int width, int rise0, int rise1, int salt)
{
    Point last = a;
    for (int i = 1; i <= BENDS; i++)
    {
        int t = i * 256 / BENDS, r = 256 - t;
        Point p = { (a.u / 16 * (r * r / 16) + c.u / 16 * (2 * r * t / 16) + b.u / 16 * (t * t / 16)) / 256,
                    (a.v / 16 * (r * r / 16) + c.v / 16 * (2 * r * t / 16) + b.v / 16 * (t * t / 16)) / 256 };
        if (kind == WAY_RIVER)
            width = 84 + plan_hash(salt + i, 5) % 56;
        add(last, i == BENDS ? b : p, kind, width, rise0 + (rise1 - rise0) * (i - 1) / BENDS, rise0 + (rise1 - rise0) * i / BENDS);
        last = p;
    }
}

static void piece(int cx, int cz, int kind, void (*place)(int, int, int, int, int *, int *))
{
    int bits = links(cx, cz, kind), width = kind == WAY_ROAD ? 38 : kind == WAY_TRAIL ? 20 : 110, own = plan_rise(cx, cz) * 8;
    int side[4], ends = 0;
    for (int k = 0; k < 4; k++)
        if (bits >> k & 1)
            side[ends++] = k;
    if (!ends)
        return;
    if (frame(cx, cz))
    {
        // A rajz széléig egyenes, onnan a rajz betűi folytatják.
        for (int i = 0; i < ends; i++)
        {
            int k = side[i], there = plan_rise(cx + way[k][0], cz + way[k][1]) * 8;
            Point inner = gate(cx, cz, k, kind, 1), on;
            place(cx, cz, inner.u, inner.v, &on.u, &on.v);
            add(meet(kind, cx, cz, k), on, kind, width, (own + there) / 2, own);
        }
        return;
    }
    Point node = node_of(kind, cx, cz);
    #define RISE(k) ((own + plan_rise(cx + way[k][0], cz + way[k][1]) * 8) / 2)
    if (ends == 2)
    {
        curve(meet(kind, cx, cz, side[0]), node, meet(kind, cx, cz, side[1]), kind, width, RISE(side[0]), RISE(side[1]), cx * 97 + cz);
        return;
    }
    for (int i = 0; i < ends; i++)
        add(meet(kind, cx, cz, side[i]), node, kind, width, RISE(side[i]), own);
    #undef RISE
}

void ways_init(void (*place)(int, int, int, int, int *, int *))
{
    free(list);
    free(seen);
    seen = NULL;
    count = 0;
    memset(first, 0, sizeof(first));
    list = malloc(WAY_MAX * sizeof(*list));
    nodes = calloc(WAY_KINDS, sizeof(*nodes));
    uint16_t *fill = calloc(GRID_D * GRID_W, sizeof(*fill));
    if (!list || !nodes || !fill)
    {
        // Kevés a memória (DS mód): út nélkül is járható a világ.
        free(nodes);
        free(fill);
        return;
    }
    place_nodes(WAY_ROAD);
    place_nodes(WAY_TRAIL);
    place_nodes(WAY_RIVER);
    for (int cz = 0; cz < GRID_D; cz++)
        for (int cx = 0; cx < GRID_W; cx++)
            for (int kind = 0; kind < WAY_KINDS; kind++)
                piece(cx, cz, kind, place);
    // Kétszer megy végig: előbb számol, aztán tölt.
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
                    else
                        seen[first[c] + fill[c]++] = i;
                }
        }
        if (!pass)
        {
            for (int c = 0; c < GRID_D * GRID_W; c++)
                first[c + 1] += first[c];
            seen = malloc((first[GRID_D * GRID_W] + 1) * sizeof(*seen));
            if (!seen)
            {
                memset(first, 0, sizeof(first));
                break;
            }
        }
    }
    free(nodes);
    free(fill);
    if (!chosen)
        levels = count == baked()->level_count ? baked()->levels : NULL;
    Way *fit = realloc(list, (count + 1) * sizeof(*list));
    list = fit ? fit : list;
}

int ways_count(void) { return count; }

WayPiece ways_piece(int i)
{
    const Way *w = &list[i];
    return (WayPiece){ w->x * (256 / FINE), w->z * (256 / FINE), (w->x + w->dx) * (256 / FINE), (w->z + w->dz) * (256 / FINE), w->width * 16, w->kind };
}

void ways_use(const uint8_t (*to)[2], int number)
{
    levels = number == count ? to : NULL;
    chosen = true;
}

// Az x, z ponttól a szakasz távolságának négyzete, 1/32 mező. t: hol van rajta a legközelebbi pont, 0-256.
static int32_t apart(const Way *w, int x, int z, int *t)
{
    int px = x - w->x, pz = z - w->z, dot = px * w->dx + pz * w->dz, len = w->dx * w->dx + w->dz * w->dz;
    *t = 0;
    if (dot > 0 && len)
    {
        *t = dot >= len ? 256 : len > 1 << 22 ? dot / (len >> 8) : dot * 256 / len;
        px -= w->dx * *t >> 8;
        pz -= w->dz * *t >> 8;
    }
    return px * px + pz * pz;
}

static int nominal(int32_t d) { return fx_sqrt_int(d * 64) * 9 / 2; } // 1/32 tervrajzmezőből 1/256 világmező

int ways_level(int u, int v, int32_t *level)
{
    enum { MOST = 24, REACHED = 120 * 120, SOFT = 5 * 5 };
    int cx = u >> 11, cz = v >> 11, number = 0, edge = WAY_FAR;
    if (!levels || (unsigned)cx >= GRID_W || (unsigned)cz >= GRID_D)
        return WAY_FAR;
    int x = u * FINE / 256, z = v * FINE / 256;
    int32_t best = REACHED;
    struct { int32_t d, h; } near[MOST];
    for (int i = first[cz * GRID_W + cx]; i < first[cz * GRID_W + cx + 1]; i++)
    {
        const Way *w = &list[seen[i]];
        int t;
        if (w->kind == WAY_RIVER)
            continue;
        int32_t d = apart(w, x, z, &t);
        if (d >= REACHED)
            continue;
        int off = nominal(d) - w->width * 16;
        edge = off < edge ? off : edge;
        best = d < best ? d : best;
        if (number < MOST)
        {
            near[number].d = d;
            near[number++].h = levels[seen[i]][0] * 256 + (levels[seen[i]][1] - levels[seen[i]][0]) * t;
        }
    }
    // A közeliek súlyozott átlaga: elágazásnál és két út közt sem törik meg.
    int32_t sum = 0, weight = 0, limit = best * 2 + SOFT;
    for (int i = 0; i < number; i++)
        if (near[i].d < limit)
        {
            int32_t part = (limit - near[i].d) * 64 / limit + 1;
            part *= part;
            sum += near[i].h * (part >> 4 ? part >> 4 : 1);
            weight += part >> 4 ? part >> 4 : 1;
        }
    if (!weight)
        return WAY_FAR;
    *level = sum / weight * 2; // 1/8 * 1/256 mezőből 20.12
    return edge;
}

void ways_near(int u, int v, WayNear *out)
{
    int cx = u >> 11, cz = v >> 11;
    for (int k = 0; k < WAY_KINDS; k++)
    {
        out->far[k] = WAY_FAR;
        out->width[k] = 0;
    }
    out->rise = 0;
    if ((unsigned)cx >= GRID_W || (unsigned)cz >= GRID_D)
        return;
    int x = u * FINE / 256, z = v * FINE / 256;
    int32_t best[WAY_KINDS] = { 1 << 30, 1 << 30, 1 << 30 };
    for (int i = first[cz * GRID_W + cx]; i < first[cz * GRID_W + cx + 1]; i++)
    {
        const Way *w = &list[seen[i]];
        int t;
        int32_t d = apart(w, x, z, &t);
        if (d >= best[w->kind])
            continue;
        best[w->kind] = d;
        out->width[w->kind] = w->width * 16;
        if (w->kind == WAY_TRAIL)
            out->rise = (w->rise0 * 256 + (w->rise1 - w->rise0) * t) * 2; // 1/8 mezőből 20.12
    }
    for (int k = 0; k < WAY_KINDS; k++)
        if (best[k] < 170 * 170)
            out->far[k] = nominal(best[k]);
}
