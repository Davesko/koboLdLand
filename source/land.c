#include "land.h"

#include <stdlib.h>
#include <string.h>

#include "plan.h"
#include "regions.h"

#define ONE  256      // Egy tervrajzmező
#define ROAD 640      // Az út fél szélessége, 1/256 világmező
#define PATH 300      // Az ösvényé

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
    int32_t a = plan_hash(gx, gz) & 4095, b = plan_hash(gx + 1, gz) & 4095;
    int32_t c = plan_hash(gx, gz + 1) & 4095, d = plan_hash(gx + 1, gz + 1) & 4095;
    int32_t top = a + fx_mul(b - a, tx);
    int32_t bottom = c + fx_mul(d - c, tx);
    return top + fx_mul(bottom - top, tz);
}

static inline int clamp(int v, int low, int high) { return v < low ? low : v > high ? high : v; }

typedef struct
{
    int u, v;      // Hely a tervrajzon, 1/256 mező
    int away;      // 0: kétszeres rajzon belül, 256: már a szabad vadonban
    int scale;     // Egy tervrajzmező ennyi világmező, 1/256
    bool core;     // Kézi rajzon áll
    bool edge;     // A rajz szélén kívül: a széle nyúlik tovább
    int px, pz;    // A tervrajz mezője. edge esetén a rajz szélső mezője.
    bool ring;     // A rajz és a vadon közti sávban
    int ring_u, ring_v; // A rajz legközelebbi széle
    int ox, oz;    // edge esetén a szélső mező melletti külső mező
} Spot;

// Kézi rajz a darab alatt: egy egész település vagy egyetlen helyszín.
static bool frame_at(int cx, int cz, PlanBlock *out)
{
    const PlanBlock *block = plan_block(cx, cz);
    if (block)
        *out = *block;
    else if (plan_site(cx, cz))
        *out = (PlanBlock){ cx * 8, cz * 8, 8, 8 };
    else
        return false;
    return true;
}

static int lerp(int a, int b, int t) { return a + (b - a) * t / 256; }

// Kanyargás: lassú és gyors hullám, a tervrajz 1/256 mezőjében.
static int bend(int x, int z, int axis)
{
    int32_t n = (noise(x + axis * 5003, z + 911, 130) - FX_ONE / 2) * 1500
              + (noise(x + axis * 3001, z + 211, 47) - FX_ONE / 2) * 600;
    return n >> 12;
}

// hx, hz: fél mezőben, a mező közepe 2x+1, a sarka 2x.
static void locate(int hx, int hz, Spot *s)
{
    PlanBlock b;
    int cx = clamp(hx / (2 * LAND_BLOCK), 0, PLAN_WIDTH / 8 - 1), cz = clamp(hz / (2 * LAND_BLOCK), 0, PLAN_DEPTH / 8 - 1);
    int bend_x = 0, bend_z = 0;
    s->core = s->edge = s->ring = false;
    s->away = 256;
    s->scale = 1152;
    s->u = hx * 256 / 9;
    s->v = hz * 256 / 9;
    if (frame_at(cx, cz, &b))
    {
        int dx = hx - 9 * b.x - 9 * b.w / 2, dz = hz - 9 * b.z - 9 * b.h / 2;
        int ax = abs(dx), az = abs(dz);
        int mid_u = (2 * b.x + b.w) * ONE / 2, mid_v = (2 * b.z + b.h) * ONE / 2;
        if (ax < 2 * b.w && az < 2 * b.h)
        {
            *s = (Spot){ mid_u + dx * 64, mid_v + dz * 64, 0, 512, true, false };
            s->px = s->ox = s->u >> 8;
            s->pz = s->oz = s->v >> 8;
            return;
        }
        int sx = clamp((ax - 2 * b.w) * 512 / (5 * b.w), 0, 256), sz = clamp((az - 2 * b.h) * 512 / (5 * b.h), 0, 256);
        int inner_u = ax < 2 * b.w ? dx * 64 : dx < 0 ? -b.w * 128 : b.w * 128 - 1;
        int inner_v = az < 2 * b.h ? dz * 64 : dz < 0 ? -b.h * 128 : b.h * 128 - 1;
        s->away = sx > sz ? sx : sz;
        s->scale = lerp(512, 1152, s->away);
        bend_x = bend(hx >> 1, hz >> 1, 0) * s->away / 256;
        bend_z = bend(hx >> 1, hz >> 1, 1) * s->away / 256;
        s->ring = true;
        // Kifelé hajolhat a szomszédba, befelé a rajz szélénél megáll.
        if (sx >= sz)
        {
            s->u = mid_u + inner_u;
            s->ring_u = s->u;
            s->ring_v = mid_v + inner_v;
            s->v = mid_v + lerp(inner_v, dz * 256 / 9, sx);
            if ((dx < 0) != (bend_x < 0))
                bend_x = 0;
        }
        else
        {
            s->v = mid_v + inner_v;
            s->ring_u = mid_u + inner_u;
            s->ring_v = s->v;
            s->u = mid_u + lerp(inner_u, dx * 256 / 9, sz);
            if ((dz < 0) != (bend_z < 0))
                bend_z = 0;
        }
    }
    else
    {
        bend_x = bend(hx >> 1, hz >> 1, 0);
        bend_z = bend(hx >> 1, hz >> 1, 1);
    }
    s->u = clamp(s->u + bend_x, 0, PLAN_WIDTH * ONE - 1);
    s->v = clamp(s->v + bend_z, 0, PLAN_DEPTH * ONE - 1);
}

static void settle(Spot *s)
{
    PlanBlock b;
    s->px = s->ox = s->u >> 8;
    s->pz = s->oz = s->v >> 8;
    if (s->core || !frame_at(s->px >> 3, s->pz >> 3, &b))
        return;
    // Kézi rajzra hajlott: a legközelebbi széle számít.
    int west = s->px - b.x, east = b.x + b.w - 1 - s->px, north = s->pz - b.z, south = b.z + b.h - 1 - s->pz;
    int side = west < east ? west : east, updown = north < south ? north : south;
    s->edge = true;
    if (side <= updown)
    {
        s->px = west < east ? b.x : b.x + b.w - 1;
        s->ox = west < east ? b.x - 1 : b.x + b.w;
        s->u = west < east ? b.x * ONE : (b.x + b.w) * ONE - 1;
    }
    else
    {
        s->pz = north < south ? b.z : b.z + b.h - 1;
        s->oz = north < south ? b.z - 1 : b.z + b.h;
        s->v = north < south ? b.z * ONE : (b.z + b.h) * ONE - 1;
    }
}

static bool water(GroundId g) { return g == GROUND_WATER || g == GROUND_BRIDGE; }
static bool paved(GroundId g) { return g == GROUND_PATH || g == GROUND_BRIDGE; }

// Az út a tervrajzon két mező széles, kint túl széles volna: a közepétől mért
// távolságot adja, 1/256 világmezőben. Tér közepén és kereszteződésben 0.
static int road_offset(const Spot *s)
{
    int best = 1 << 20;
    for (int axis = 0; axis < 2; axis++)
    {
        int dx = !axis, dz = axis, low = 0, high = 0;
        while (low < 4 && paved(plan_ground(s->px - dx * (low + 1), s->pz - dz * (low + 1)))) low++;
        while (high < 4 && paved(plan_ground(s->px + dx * (high + 1), s->pz + dz * (high + 1)))) high++;
        if (low + high >= 4)
            continue;
        int at = axis ? s->v - s->pz * ONE : s->u - s->px * ONE;
        int off = abs(at - (high - low + 1) * ONE / 2) * s->scale / 256;
        if (off < best)
            best = off;
    }
    return best == 1 << 20 ? 0 : best;
}

// Az ösvény a darab közepétől a szomszéd felé tart. 1/256 világmező.
static int trail_offset(const Spot *s, int *rise)
{
    int cx = s->u >> 11, cz = s->v >> 11, bits = plan_trails(cx, cz), best = 1 << 20;
    if (!bits)
        return best;
    static const int8_t way[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
    int u = (s->u & 2047) - 1024, v = (s->v & 2047) - 1024, here = plan_rise(cx, cz);
    for (int k = 0; k < 4; k++)
    {
        if (!(bits >> k & 1))
            continue;
        int along = clamp(u * way[k][0] + v * way[k][1], 0, 1024);
        int side = abs(u * way[k][1]) + abs(v * way[k][0]);
        int back = u * way[k][0] + v * way[k][1];
        if (back < 0)
            side = side > -back ? side - back / 2 : -back + side / 2;
        side = side * s->scale / 256;
        if (side >= best)
            continue;
        best = side;
        if (rise)
        {
            int there = plan_rise(cx + way[k][0], cz + way[k][1]);
            *rise = (here * 2048 + (there - here) * along) * 2; // 20.12
        }
    }
    return best;
}

// Rojtos partok és tájhatárok: ettől nem látszik a darabok négyzetrácsa.
static void ragged(const Spot *s, int x, int z, int *u, int *v)
{
    int away = s->edge ? 0 : s->away;
    *u = clamp(s->u + ((((noise(x + 1301, z, 6) - FX_ONE / 2) * 200 + (noise(x + 2300, z + 17, 26) - FX_ONE / 2) * 1000) >> 12) * away >> 8), 0, PLAN_WIDTH * ONE - 1);
    *v = clamp(s->v + ((((noise(x, z + 1709, 6) - FX_ONE / 2) * 200 + (noise(x + 31, z + 2900, 26) - FX_ONE / 2) * 1000) >> 12) * away >> 8), 0, PLAN_DEPTH * ONE - 1);
}

static GroundId ground_of(Spot *s, int x, int z, int *road)
{
    *road = 1 << 20;
    if (s->core)
    {
        settle(s);
        GroundId g = plan_ground(s->px, s->pz);
        *road = g == GROUND_PATH ? 0 : 1 << 20;
        return g;
    }
    settle(s);
    Spot rough = *s;
    ragged(s, x, z, &rough.u, &rough.v);
    if (!s->edge)
        settle(&rough);
    if (s->edge || rough.edge)
        rough = *s;
    int trail = trail_offset(s, NULL);
    GroundId g = plan_ground(s->px, s->pz);
    if (paved(g))
    {
        *road = road_offset(s);
        if (*road < ROAD)
            return g;
    }
    GroundId wild = plan_ground(rough.px, rough.pz);
    if (!s->edge && plan_coast(rough.px, rough.pz))
        wild = GROUND_WATER;
    if (g == GROUND_BRIDGE || wild == GROUND_BRIDGE)
        return GROUND_WATER;
    if (trail < *road)
        *road = trail;
    if (wild == GROUND_WATER)
        return trail < PATH ? GROUND_BRIDGE : wild;
    if (trail < PATH)
        return GROUND_PATH;
    if (wild == GROUND_LAVA)
        return wild;
    // A tájak közti átmenet foltos: a szomszéd talaja messze benyúlik.
    int near_u = rough.u + ((noise(x + 77, z + 40, 17) - FX_ONE / 2) * 1100 >> 12);
    int near_v = rough.v + ((noise(x + 900, z + 5, 17) - FX_ONE / 2) * 1100 >> 12);
    int a = clamp(near_u >> 11, 0, PLAN_WIDTH / 8 - 1), b = clamp(near_v >> 11, 0, PLAN_DEPTH / 8 - 1);
    char letter = plan_piece(a, b);
    if (letter && strchr("lnzbwq;", letter))
    {
        a = s->px >> 3;
        b = s->pz >> 3;
    }
    GroundId base = plan_base(a, b);
    return base == GROUND_PATH ? GROUND_MOSS : base;
}

// --- Növények és sziklák -----------------------------------------------------

static bool natural(PropId prop)
{
    switch (prop)
    {
        case PROP_TREE: case PROP_MUSHROOM: case PROP_BIG_MUSHROOM: case PROP_ROCK: case PROP_DEAD_TREE:
        case PROP_EYE_FLOWER: case PROP_RIBS: case PROP_SPIRE: case PROP_VENT: case PROP_BUTT: case PROP_DRIFT:
        case PROP_PALM: case PROP_CACTUS: case PROP_GOLD_TREE: case PROP_GLOW_SHROOM: case PROP_STALAGMITE:
        case PROP_TRAP_FLOWER: case PROP_CORAL: case PROP_KELP: case PROP_CRYSTAL: case PROP_GRAVE:
            return true;
        default:
            return false;
    }
}

// Egy betű többféle fát és sziklát jelent, a vidék és a hely szerint.
static PropId variety(PropId prop, GroundId ground, uint32_t pick, bool jungle)
{
    pick &= 63;
    if (prop == PROP_TREE)
    {
        if (jungle)
            return pick < 6 ? PROP_ELDER_TREE : pick < 30 ? PROP_MANGROVE : pick < 42 ? PROP_BIRCH : PROP_TREE;
        if (ground == GROUND_SNOW)
            return pick < 38 ? PROP_PINE : pick < 46 ? PROP_DEAD_TREE : pick < 48 ? PROP_ELDER_TREE : PROP_TREE;
        return pick < 2 ? PROP_ELDER_TREE : pick < 16 ? PROP_PINE : pick < 27 ? PROP_BIRCH : PROP_TREE;
    }
    if (prop == PROP_GOLD_TREE)
        return pick < 2 ? PROP_ELDER_TREE : pick < 14 ? PROP_BIRCH : pick < 18 ? PROP_PINE : prop;
    if (prop == PROP_DEAD_TREE)
        return pick < 12 ? PROP_PINE : pick < 14 ? PROP_ELDER_TREE : prop;
    if (prop == PROP_PALM || prop == PROP_CACTUS)
        return pick < 8 ? PROP_BOULDER : pick < 14 ? PROP_BUSH : prop;
    if (prop == PROP_ROCK)
        return pick < 20 ? PROP_BOULDER : pick < 30 ? PROP_CRAG : prop;
    return prop;
}

// Az aljnövényzet vidékenként: nyolc egyforma esély.
static PropId undergrowth(int px, int pz, GroundId ground, uint32_t pick)
{
    static const uint8_t green[8] = { PROP_BUSH, PROP_FERN, PROP_FLOWERS, PROP_LOG, PROP_STUMP, PROP_FERN, PROP_PEBBLES, PROP_BUSH };
    static const uint8_t moss[8] = { PROP_FERN, PROP_MUSHROOM, PROP_LOG, PROP_FERN, PROP_BUSH, PROP_STUMP, PROP_REEDS, PROP_FERN };
    static const uint8_t ash[8] = { PROP_PEBBLES, PROP_STUMP, PROP_PEBBLES, PROP_LOG, PROP_PEBBLES, PROP_THORNS, PROP_THORNS, PROP_PEBBLES };
    static const uint8_t snow[8] = { PROP_PEBBLES, PROP_BUSH, PROP_LOG, PROP_STUMP, PROP_ICICLES, PROP_PEBBLES, PROP_BUSH, PROP_ICICLES };
    static const uint8_t sand[8] = { PROP_PEBBLES, PROP_THORNS, PROP_REEDS, PROP_PEBBLES, PROP_THORNS, PROP_BUSH, PROP_PEBBLES, PROP_LOG };
    static const uint8_t cave[8] = { PROP_PEBBLES, PROP_MUSHROOM, PROP_PEBBLES, PROP_FERN, PROP_PEBBLES, PROP_STUMP, PROP_FERN, PROP_PEBBLES };
    static const uint8_t reef[8] = { PROP_KELP, PROP_PEBBLES, PROP_CORAL, PROP_REEDS, PROP_KELP, PROP_PEBBLES, PROP_CORAL, PROP_KELP };
    pick &= 7;
    if (px >= 488)
        return reef[pick];
    if (px >= 312 && pz >= 330)
        return cave[pick];
    switch (ground)
    {
        case GROUND_GRASS: return green[pick];
        case GROUND_MOSS: return moss[pick];
        case GROUND_ASH: case GROUND_ROCK: return ash[pick];
        case GROUND_SNOW: return snow[pick];
        case GROUND_SAND: return sand[pick];
        default: return PROP_NONE;
    }
}

static PropId flora(const Spot *s, int x, int z, GroundId ground, int road)
{
    int gx = x / 3, gz = z / 3;
    uint32_t h = plan_hash(gx + 40000, gz);
    if (x - gx * 3 == (int)(h % 3) && z - gz * 3 == (int)((h >> 4) % 3) && road > 1000)
    {
        // Sűrűk és tisztások váltják egymást.
        int32_t thick = noise(x + 500, z + 60, 23);
        // A határon a két táj növényei keverednek.
        int a = clamp((s->u + (int)(h >> 8 & 1023) - 512) >> 11, 0, PLAN_WIDTH / 8 - 1);
        int b = clamp((s->v + (int)(h >> 18 & 1023) - 512) >> 11, 0, PLAN_DEPTH / 8 - 1);
        if (plan_block(a, b) || plan_site(a, b))
        {
            a = s->ox >> 3;
            b = s->oz >> 3;
        }
        uint32_t pick = plan_hash(gx, gz + 70000);
        for (int turn = 0; turn < 3; turn++, pick >>= 6)
        {
            if (turn && thick < FX(0.3) + turn * FX(0.18))
                break;
            PropId prop = plan_prop_of(plan_letter(a * 8 + (pick & 7), b * 8 + (pick >> 3 & 7)));
            if (natural(prop))
                return variety(prop, ground, h >> 26, plan_piece(a, b) != 'f' && a >= 28 && a < 40 && b >= 40);
        }
    }
    gx = x / 2;
    gz = z / 2;
    h = plan_hash(gx + 9000, gz + 30000);
    if (x - gx * 2 == (int)(h & 1) && z - gz * 2 == (int)(h >> 1 & 1) && road > 760
        && (int)(h >> 4 & 4095) < 500 + noise(x + 90, z + 700, 13) / 3)
        return undergrowth(s->px, s->pz, ground, h >> 20);
    return PROP_NONE;
}

LandCell land_cell(int x, int z)
{
    if ((unsigned)x >= REGION_WIDTH || (unsigned)z >= OUTDOOR_DEPTH)
        return (LandCell){ GROUND_WATER, PROP_NONE };
    Spot s;
    int road;
    locate(2 * x + 1, 2 * z + 1, &s);
    LandCell out = { ground_of(&s, x, z, &road), PROP_NONE };
    if (s.core)
    {
        char letter = plan_letter(s.px, s.pz);
        PropId prop = plan_prop_of(letter);
        // A kétszeres rajzon minden tárgy a négy mezője közül az elsőn áll.
        if (prop == PROP_CAVE_WALL || (!(s.u & 128) && !(s.v & 128)))
            out.prop = prop;
        return out;
    }
    if (plan_prop_of(plan_letter(s.px, s.pz)) == PROP_CAVE_WALL)
    {
        out.prop = PROP_CAVE_WALL;
        return out;
    }
    if (out.ground == GROUND_WATER || out.ground == GROUND_LAVA || out.ground == GROUND_BRIDGE || out.ground == GROUND_PATH)
        return out;
    // Lámpás a főút mellett, a kanyarokat kísérve.
    if (road >= 900 && road < 1156 && road != 1 << 20 && !plan_trails(s.px >> 3, s.pz >> 3) && (x * 5 + z * 3) % 13 == 0
        && plan_hash(x / 9, z / 9) % 4 == 0)
    {
        out.prop = PROP_LAMP;
        return out;
    }
    out.prop = flora(&s, x, z, out.ground, road);
    return out;
}

GroundId land_ground(int x, int z)
{
    if ((unsigned)x >= REGION_WIDTH || (unsigned)z >= OUTDOOR_DEPTH)
        return GROUND_WATER;
    Spot s;
    int road;
    locate(2 * x + 1, 2 * z + 1, &s);
    return ground_of(&s, x, z, &road);
}

int land_road(int x, int z)
{
    if ((unsigned)x >= REGION_WIDTH || (unsigned)z >= OUTDOOR_DEPTH)
        return 99;
    Spot s;
    locate(2 * x + 1, 2 * z + 1, &s);
    settle(&s);
    int best = trail_offset(&s, NULL) >> 8;
    for (int dz = -2; dz <= 2; dz++)
        for (int dx = -2; dx <= 2; dx++)
            if (paved(plan_ground(s.px + dx, s.pz + dz)))
            {
                int a = abs((s.px + dx) * ONE + 128 - s.u), b = abs((s.pz + dz) * ONE + 128 - s.v);
                int d = ((a > b ? a + b / 2 : b + a / 2) * s.scale >> 16) - 2;
                if (d < best)
                    best = d < 0 ? 0 : d;
            }
    return best > 99 ? 99 : best;
}

// --- Magasság ----------------------------------------------------------------

// A kézi rajzok saját domborzata, tervrajzmezőn. Alap nélkül 0.
static int32_t relief(int u, int v)
{
    int x = u >> 8, z = v >> 8;
    if (x >= 94 && x <= 122 && z >= 222 && z <= 298)
    {
        // Két fennsík, köztük lejtős út a csúcsra.
        int north = z < 260 ? 224 : 264, d = abs(u - 108 * ONE - 128) + abs(v - (north + 7) * ONE - 128);
        return clamp(13 * ONE - d, 0, 9 * ONE) * (north == 224 ? 11 : 15);
    }
    // Lapos felsőváros, széles rámpa a külső városrészek felé.
    int dx = abs(u - 72 * ONE - 128), dz = abs(v - 48 * ONE - 128), edge = dx > dz ? dx : dz;
    return clamp(29 * ONE - edge, 0, 13 * ONE) * 7;
}

// Négy darab közös sarkának dombossága, 0-24. Település és nyílt víz mellett sík.
static int corner_hills(int cx, int cz)
{
    int hills = 0;
    for (int z = cz - 1; z <= cz; z++)
        for (int x = cx - 1; x <= cx; x++)
        {
            char letter = plan_piece(x, z);
            if (plan_block(x, z) || letter == 'l' || letter == ';')
                return 0;
            hills += plan_site(x, z) ? 2 : plan_hills(x, z);
        }
    return hills;
}

// A táj vízhez és úthoz lapul: a két legkisebb távolság a tervrajzon, 1/256 mező.
static void around(const Spot *s, int u, int v, int *wet, int *road)
{
    *wet = *road = 640;
    for (int dz = -3; dz <= 3; dz++)
        for (int dx = -3; dx <= 3; dx++)
        {
            int px = s->px + dx, pz = s->pz + dz;
            GroundId g = plan_ground(px, pz);
            bool lake = water(g) || g == GROUND_LAVA || plan_coast(px, pz);
            if (!lake && g != GROUND_PATH)
                continue;
            int at_u = lake ? u : s->u, at_v = lake ? v : s->v;
            int a = at_u < px * ONE ? px * ONE - at_u : at_u - (px + 1) * ONE, b = at_v < pz * ONE ? pz * ONE - at_v : at_v - (pz + 1) * ONE;
            a = a < 0 ? 0 : a;
            b = b < 0 ? 0 : b;
            int d = a > b ? a + b * 3 / 8 : b + a * 3 / 8;
            int *best = lake ? wet : road;
            if (d < *best)
                *best = d;
        }
}

int32_t land_height(int x, int z)
{
    if ((unsigned)x >= REGION_WIDTH || (unsigned)z >= OUTDOOR_DEPTH)
        return 0;
    Spot s;
    locate(2 * x, 2 * z, &s);
    settle(&s);
    int home_u = s.ring ? s.ring_u : s.u, home_v = s.ring ? s.ring_v : s.v;
    int cx = home_u >> 11, cz = home_v >> 11;
    bool block = plan_block(cx, cz) != NULL;
    int32_t own = (s.core || s.ring) && block ? relief(home_u, home_v) : 0;
    if (s.core && block)
        return own;
    int wet, road, ragged_u, ragged_v;
    ragged(&s, x, z, &ragged_u, &ragged_v);
    around(&s, ragged_u, ragged_v, &wet, &road);
    int flat = clamp(wet, 0, 512);
    // Széles völgyek és hátak: az utak ezeken futnak.
    int32_t base = noise(x + 3000, z + 700, 96) * (s.px >= 312 && s.pz >= 330 ? 1 : 8);
    if (s.ring && block)
        base = base / 256 * s.away;
    else if (s.core || s.ring)
    {
        // A helyszín talpa vízszintes, a környéke hozzá simul.
        int mid_x = cx * LAND_BLOCK + LAND_BLOCK / 2, mid_z = cz * LAND_BLOCK + LAND_BLOCK / 2;
        int32_t level = noise(mid_x + 3000, mid_z + 700, 96) * 8;
        own = plan_rise(cx, cz) * FX_ONE;
        base = level + (base - level) / 256 * (s.core ? 0 : s.away);
        if (s.core)
            return own + base / 512 * flat;
    }
    int fu = s.u & 2047, fv = s.v & 2047, mx = s.u >> 11, mz = s.v >> 11;
    int north = corner_hills(mx, mz) * (2048 - fu) + corner_hills(mx + 1, mz) * fu;
    int south = corner_hills(mx, mz + 1) * (2048 - fu) + corner_hills(mx + 1, mz + 1) * fu;
    int hills = ((north >> 5) * (2048 - fv) + (south >> 5) * fv) >> 15; // Egy egység 1/4 domb: 0-96
    int32_t wild = 0;
    if (hills)
    {
        int32_t big = noise(x + 300, z + 900, 34), small = noise(x, z, 9);
        wild = (small * 3 / 2 + fx_mul(big, big) * 6) * (hills < 48 ? hills : 48) / 48;
        if (hills > 26)
        {
            // Hegység: éles gerincek, meredek falak.
            int32_t r = noise(x + 7000, z + 100, 58) * 2 - FX_ONE, ridge = FX_ONE - abs(r);
            wild += (fx_mul(ridge, ridge) * 27 + noise(x, z + 4000, 21) * 7) * (hills - 26) / 60;
        }
    }
    if (hills > 30 && wild > FX(3))
    {
        // Sziklapadok: lankás tetők, köztük függőleges falak.
        int32_t step = FX(5), part = wild % step, floor = wild - part;
        int32_t cliff = part < FX(3) ? part / 3 : part < FX(4) ? FX(1) + (part - FX(3)) * 3 : FX(4) + (part - FX(4));
        int t = clamp((hills - 30) * 16, 0, 256);
        wild += (floor + cliff - wild) / 256 * t;
    }
    // Az út völgyben fut: a hegy tőle távolodva emelkedik.
    int slope = clamp(road - 130, 0, 400);
    wild = wild / 400 * slope;
    wild = wild / 512 * flat;
    wild = wild / 256 * s.away;
    base = base / 512 * flat;
    int32_t height = base + wild, rise = 0;
    height += own / 256 * (256 - s.away);
    int trail = trail_offset(&s, &rise);
    if (trail < 1500)
    {
        // Az ösvény egyenletesen emelkedik, a hegyoldalba vágva.
        int t = clamp((trail - 420) * 256 / 1080, 0, 256);
        int32_t path = base + rise;
        height = path + (height - path) / 256 * t;
    }
    return height;
}

// --- Átváltás ----------------------------------------------------------------

void land_to_plan(int x, int z, int *px, int *pz)
{
    if (z >= OUTDOOR_DEPTH)
    {
        *px = x;
        *pz = z - OUTDOOR_DEPTH + PLAN_DEPTH;
        return;
    }
    Spot s;
    locate(2 * clamp(x, 0, REGION_WIDTH - 1) + 1, 2 * clamp(z, 0, OUTDOOR_DEPTH - 1) + 1, &s);
    settle(&s);
    *px = clamp(s.ox, 0, PLAN_WIDTH - 1);
    *pz = clamp(s.oz, 0, PLAN_DEPTH - 1);
}

void land_from_plan(int px, int pz, int *x, int *z)
{
    PlanBlock b;
    if (pz >= PLAN_DEPTH)
    {
        *x = px;
        *z = pz >= OUTDOOR_DEPTH ? pz : pz - PLAN_DEPTH + OUTDOOR_DEPTH;
        return;
    }
    if (frame_at(px >> 3, pz >> 3, &b))
    {
        *x = (9 * b.x + 5 * b.w / 2) / 2 + 2 * (px - b.x);
        *z = (9 * b.z + 5 * b.h / 2) / 2 + 2 * (pz - b.z);
        return;
    }
    // A kanyargást közelítéssel fordítja vissza.
    int want_u = px * ONE + 128, want_v = pz * ONE + 128, hx = px * 9 + 4, hz = pz * 9 + 4;
    for (int i = 0; i < 10; i++)
    {
        Spot s;
        locate(clamp(hx, 0, 2 * REGION_WIDTH - 1), clamp(hz, 0, 2 * OUTDOOR_DEPTH - 1), &s);
        hx += (want_u - s.u) * 9 / 320;
        hz += (want_v - s.v) * 9 / 320;
    }
    *x = clamp(hx, 0, 2 * REGION_WIDTH - 1) / 2;
    *z = clamp(hz, 0, 2 * OUTDOOR_DEPTH - 1) / 2;
}
