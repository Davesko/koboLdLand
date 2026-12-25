#include "land.h"

#include <stdlib.h>
#include <string.h>

#include "bridges.h"
#include "noise.h"
#include "plan.h"
#include "regions.h"
#include "shape.h"
#include "ways.h"

#define ONE   256  // Egy tervrajzmező
#define SHORE 2048 // Efölött szárazföld, lásd Rough és shape.h

// --- A nagy formák -----------------------------------------------------------

// A földrészek alakja, a hegyláncok és az elhajlás lassan változik: elég minden
// nyolcadik mezőre kiszámolni, köztük egyenletes az átmenet.
#define COARSE 8
#define MEMORY 32 // Kettő hatványa
typedef struct
{
    int16_t x, z;
    bool ready;
    int16_t land;      // 0-4096, SHORE a partvonal
    int16_t hills;     // 0-96
    int16_t pools;     // 0-4096: mennyi tavacska vagy lávató van errefelé
    int16_t river;     // A határfolyó távolsága, 1/256 világmező
    int32_t u, v;      // Hely a tervrajzon, 1/256 mező, a kézi rajzok nélkül
} Rough;
static Rough memory[MEMORY][MEMORY];

// Kanyargás: a világ egésze gyűrött, így a rajz egyenes sorai sehol sem látszanak.
static void sheet(int x, int z, int *u, int *v)
{
    int edge_x = clamp(x < REGION_WIDTH - x ? x : REGION_WIDTH - x, 0, 256), edge_z = clamp(z < OUTDOOR_DEPTH - z ? z : OUTDOOR_DEPTH - z, 0, 256);
    int calm = edge_x < edge_z ? edge_x : edge_z;
    int big_u = (noise(x + 5003, z + 911, 400) - FX_ONE / 2) * 5000 >> 12, big_v = (noise(x + 911, z + 7003, 400) - FX_ONE / 2) * 5000 >> 12;
    int low_u = (noise(x + 3001, z + 211, 140) - FX_ONE / 2) * 900 >> 12, low_v = (noise(x + 411, z + 3301, 140) - FX_ONE / 2) * 900 >> 12;
    *u = x * 512 / 9 + (big_u + low_u) * calm / 256;
    *v = z * 512 / 9 + (big_v + low_v) * calm / 256;
}

static void rough_make(Rough *r, int x, int z)
{
    int u, v;
    r->x = x;
    r->z = z;
    r->ready = true;
    x *= COARSE;
    z *= COARSE;
    sheet(x, z, &u, &v);
    r->u = u;
    r->v = v;
    // Lekerekített átlag a kilenc legközelebbi darabból: így nem marad sarok.
    int cx = floor_div(u, 2048), cz = floor_div(v, 2048), fu = (u - cx * 2048) / 32, fv = (v - cz * 2048) / 32;
    int wx[3] = { (64 - fu) * (64 - fu), 4096 + 128 * fu - 2 * fu * fu, fu * fu };
    int wz[3] = { (64 - fv) * (64 - fv), 4096 + 128 * fv - 2 * fv * fv, fv * fv };
    int land = 0, hills = 0, pools = 0;
    bool deep = plan_deep(cx, cz);
    for (int k = 0; k < 9; k++)
    {
        int a = cx + k % 3 - 1, b = cz + k / 3 - 1, w = (wx[k % 3] >> 3) * (wz[k / 3] >> 3) >> 8; // Összesen 4096
        hills += w * plan_hills(a, b);
        pools += w * plan_pools(a, b);
    }
    Shape form = { 6000, 0, 0, SHAPE_FAR };
    if (!deep)
        form = shape_at(clamp(u, 0, PLAN_WIDTH * ONE - 1), clamp(v, 0, PLAN_DEPTH * ONE - 1));
    land = form.land;
    r->river = form.river;
    // A világ széle mindig tenger.
    int rim = x < z ? x : z, far_x = REGION_WIDTH - x, far_z = OUTDOOR_DEPTH - z;
    rim = rim < far_x ? rim : far_x;
    rim = rim < far_z ? rim : far_z;
    if (rim < 40)
        land -= (40 - rim) * 90;
    r->land = clamp(land, -4000, 8000);
    // A lánc hol csúcsokba szökik, hol hágóvá szelídül.
    hills = (hills >> 8) * (1200 + noise_turned(x + 510, z + 77, 85) * 5 / 4) >> 12;
    hills = hills > form.hills ? hills : form.hills;
    r->hills = clamp(hills, 0, 96); // Hatos dombosság: 96
    r->pools = pools >> 6;
}

static const Rough *rough_at(int x, int z)
{
    Rough *r = &memory[z & (MEMORY - 1)][x & (MEMORY - 1)];
    if (!r->ready || r->x != x || r->z != z)
        rough_make(r, x, z);
    return r;
}

typedef struct
{
    int u, v;       // Hely a gyűrött síkon
    int land, hills, pools, river;
    int away;       // 0: a kézi rajz szélén, 256: a szabad vadonban
    bool core;      // Kézi rajzon áll
    bool ring;      // A rajz körüli sávban
    int px, pz;     // A tervrajz mezője. A sávban a rajz legközelebbi széle.
    WayNear ways;
} Spot;

// --- Kézi rajzok -------------------------------------------------------------

// Minden kézi rajz merev, kétszeres négyzet a gyűrött világban: itt a közepe.
static PlanSpot middles[PLAN_DEPTH / 8][PLAN_WIDTH / 8];
static uint8_t lakes[PLAN_DEPTH / 8][PLAN_WIDTH / 8]; // Egydarabos helyszín, aminek vize van

static bool water(GroundId g) { return g == GROUND_WATER || g == GROUND_BRIDGE; }

static bool frame_at(int cx, int cz, PlanBlock *out, PlanSpot *middle)
{
    if ((unsigned)cx >= PLAN_WIDTH / 8 || (unsigned)cz >= PLAN_DEPTH / 8)
        return false;
    const PlanBlock *block = plan_block(cx, cz);
    if (block)
        *out = *block;
    else if (plan_site(cx, cz))
        *out = (PlanBlock){ cx * 8, cz * 8, 8, 8 };
    else
        return false;
    *middle = middles[out->z >> 3][out->x >> 3];
    return true;
}

static void unsheet(int u, int v, int *x, int *z)
{
    int hx = u * 9 / 32, hz = v * 9 / 32; // 1/16 mező
    for (int i = 0; i < 24; i++)
    {
        int a, b;
        sheet(clamp(hx >> 4, 0, REGION_WIDTH - 1), clamp(hz >> 4, 0, OUTDOOR_DEPTH - 1), &a, &b);
        if (abs(u - a) < 60 && abs(v - b) < 60)
            break;
        hx += (u - a) * 9 / 40;
        hz += (v - b) * 9 / 40;
    }
    *x = clamp(hx >> 4, 0, REGION_WIDTH - 1);
    *z = clamp(hz >> 4, 0, OUTDOOR_DEPTH - 1);
}

// A rajz egy pontja a gyűrött síkon.
static void frame_place(int cx, int cz, int u, int v, int *su, int *sv)
{
    PlanBlock b;
    PlanSpot m;
    *su = u;
    *sv = v;
    if (frame_at(cx, cz, &b, &m))
        sheet(m.x + (2 * u - (2 * b.x + b.w) * ONE) / ONE, m.z + (2 * v - (2 * b.z + b.h) * ONE) / ONE, su, sv);
}

void land_init(void)
{
    for (int cz = 0; cz < PLAN_DEPTH / 8; cz++)
        for (int cx = 0; cx < PLAN_WIDTH / 8; cx++)
        {
            PlanBlock b;
            PlanSpot m;
            int x, z;
            lakes[cz][cx] = false;
            for (int i = 0; i < 64 && plan_site(cx, cz) && !plan_block(cx, cz); i++)
            {
                GroundId g = plan_ground(cx * 8 + i % 8, cz * 8 + i / 8);
                lakes[cz][cx] |= water(g) || g == GROUND_LAVA;
            }
            if (!frame_at(cx, cz, &b, &m) || b.x != cx * 8 || b.z != cz * 8)
                continue;
            unsheet((2 * b.x + b.w) * ONE / 2, (2 * b.z + b.h) * ONE / 2, &x, &z);
            middles[cz][cx] = (PlanSpot){ x, z };
        }
    memset(memory, 0, sizeof(memory));
    ways_init(frame_place);
}

static bool paved(GroundId g) { return g == GROUND_PATH || g == GROUND_BRIDGE; }

// hx, hz: fél mezőben, a mező közepe 2x+1, a sarka 2x.
static void locate(int hx, int hz, Spot *s)
{
    int gx = hx / (2 * COARSE), gz = hz / (2 * COARSE), fx = hx - gx * 2 * COARSE, fz = hz - gz * 2 * COARSE;
    const Rough *a = rough_at(gx, gz), *b = rough_at(gx + 1, gz), *c = rough_at(gx, gz + 1), *d = rough_at(gx + 1, gz + 1);
    int wa = (16 - fx) * (16 - fz), wb = fx * (16 - fz), wc = (16 - fx) * fz, wd = fx * fz;
    #define MIX(field) ((a->field * wa + b->field * wb + c->field * wc + d->field * wd) >> 8)
    s->u = clamp(MIX(u), 0, PLAN_WIDTH * ONE - 1);
    s->v = clamp(MIX(v), 0, PLAN_DEPTH * ONE - 1);
    s->land = MIX(land);
    s->hills = MIX(hills);
    s->pools = MIX(pools);
    s->river = MIX(river);
    #undef MIX
    s->core = s->ring = false;
    s->away = 256;
    s->px = s->u >> 8;
    s->pz = s->v >> 8;
    PlanBlock f;
    PlanSpot m;
    if (!frame_at(s->u >> 11, s->v >> 11, &f, &m))
        return;
    int dx = hx - 2 * m.x, dz = hz - 2 * m.z, ax = abs(dx), az = abs(dz);
    int u = (2 * f.x + f.w) * ONE / 2 + dx * 64, v = (2 * f.z + f.h) * ONE / 2 + dz * 64;
    s->px = clamp(u >> 8, f.x, f.x + f.w - 1);
    s->pz = clamp(v >> 8, f.z, f.z + f.h - 1);
    if (dx >= -2 * f.w && dx < 2 * f.w && dz >= -2 * f.h && dz < 2 * f.h)
    {
        s->core = true;
        s->away = 0;
        s->u = u;
        s->v = v;
        return;
    }
    // Kerekded átmenet: a rajz sarkánál 0, a darab széle előtt 256.
    s->ring = true;
    int far = fx_sqrt_int((uint32_t)((ax * 128 / f.w) * (ax * 128 / f.w) + (az * 128 / f.h) * (az * 128 / f.h)));
    int side = clamp((ax * 128 / f.w > az * 128 / f.h ? ax * 128 / f.w : az * 128 / f.h) - 256, 0, 999);
    s->away = clamp(side < 24 ? side * (far - 256) / 24 : far - 256, 0, 256);
}

// A tavak, folyók és a tenger közös mércéje: ennyire szárazföld a hely. SHORE alatt víz.
// A közelben az utak és a kézi rajzok szárazon tartják a talajt.
static int dryness(Spot *s, int x, int z, bool *pool)
{
    ways_near(s->u, s->v, &s->ways);
    int land = s->land + ((noise(x + 2300, z + 17, 29) - FX_ONE / 2) * 5 + (noise(x + 1301, z, 11) - FX_ONE / 2) * 2) / 10;
    int road = s->ways.far[WAY_ROAD] < s->ways.far[WAY_TRAIL] ? s->ways.far[WAY_ROAD] : s->ways.far[WAY_TRAIL];
    if (s->land > 1200 && road < 14 * 256)
        land += (14 * 256 - road) * clamp(s->land - 1200, 0, 1000) / 2600;
    if (s->ring && s->away < 256)
    {
        bool wet = water(plan_ground(s->px, s->pz));
        int edge = wet ? SHORE - 700 : SHORE + 1500;
        if (!wet || land > edge)
            land = edge + (land - edge) * s->away / 256;
    }
    *pool = false;
    if (s->pools > 60 && land > SHORE)
    {
        // Tavacskák és lávatavak: ahol a zaj egy szint alá süllyed.
        int level = 300 + s->pools * 5 / 4 - clamp(14 * 256 - road, 0, 9999) / 2;
        int deep = (noise_turned(x + 90, z + 4400, 24) * 3 + noise_turned(x + 7, z + 300, 9)) / 4 - level;
        int there = SHORE + deep * 2 + (256 - s->away) * 8;
        if (there < land)
        {
            land = there;
            *pool = true;
        }
    }
    int stream = s->ways.far[WAY_RIVER] - s->ways.width[WAY_RIVER] + (noise(x + 440, z + 900, 13) - FX_ONE / 2) / 4;
    if (s->ways.far[WAY_RIVER] < WAY_FAR && SHORE + stream < land)
        land = SHORE + stream;
    // A két tájat elválasztó széles folyó.
    stream = s->river - 1900 + (noise(x + 440, z + 900, 13) - FX_ONE / 2) / 4 + (256 - s->away) * 20;
    if (s->river < WAY_FAR && SHORE + stream < land)
        land = SHORE + stream;
    return land;
}

// Melyik darab növényei és talaja jutnak ide: foltos, szabálytalan határokkal.
static void patch(int u, int v, int x, int z, int *px, int *pz)
{
    u += ((noise_turned(x + 77, z + 40, 29) - FX_ONE / 2) * 1900 + (noise_turned(x + 15, z + 640, 8) - FX_ONE / 2) * 600) >> 12;
    v += ((noise_turned(x + 900, z + 5, 29) - FX_ONE / 2) * 1900 + (noise_turned(x + 415, z + 60, 8) - FX_ONE / 2) * 600) >> 12;
    int cx = u >> 11, cz = v >> 11, best = 1 << 30;
    *px = clamp(cx, 0, PLAN_WIDTH / 8 - 1);
    *pz = clamp(cz, 0, PLAN_DEPTH / 8 - 1);
    for (int b = cz - 1; b <= cz + 1; b++)
        for (int a = cx - 1; a <= cx + 1; a++)
        {
            if (!plan_dry(a, b) || plan_block(a, b) || plan_deep(a, b))
                continue;
            uint32_t h = plan_hash(a + 300, b + 900);
            int dx = (a * 2048 + 300 + (int)(h % 1450) - u) >> 3, dz = (b * 2048 + 300 + (int)(h / 1450 % 1450) - v) >> 3;
            int d = dx * dx + dz * dz;
            if (d < best)
            {
                best = d;
                *px = a;
                *pz = b;
            }
        }
}

static GroundId deep_ground(Spot *s, int x, int z)
{
    int u = clamp(s->u + ((noise(x + 1301, z, 9) - FX_ONE / 2) * 340 >> 12), 0, PLAN_WIDTH * ONE - 1);
    int v = clamp(s->v + ((noise(x, z + 1709, 9) - FX_ONE / 2) * 340 >> 12), 0, PLAN_DEPTH * ONE - 1);
    if (!s->ring)
    {
        s->px = u >> 8;
        s->pz = v >> 8;
    }
    return plan_ground(s->px, s->pz);
}

static GroundId ground_of(Spot *s, int x, int z)
{
    int cx = s->u >> 11, cz = s->v >> 11, px, pz;
    if (plan_deep(cx, cz))
    {
        s->ways = (WayNear){ { WAY_FAR, WAY_FAR, WAY_FAR }, { 0 }, 0 };
        return s->core ? plan_ground(s->px, s->pz) : deep_ground(s, x, z);
    }
    if (s->core)
    {
        GroundId g = plan_ground(s->px, s->pz);
        s->ways = (WayNear){ { g == GROUND_PATH ? 0 : WAY_FAR, WAY_FAR, WAY_FAR }, { 0 }, 0 };
        if (plan_block(cx, cz) || g != plan_base(cx, cz))
            return g;
        // A helyszín füve a környékéé, nem látszik a négyzete.
        sheet(x, z, &s->u, &s->v);
        patch(s->u, s->v, x, z, &px, &pz);
        return plan_base(px, pz);
    }
    bool pool;
    int land = dryness(s, x, z, &pool);
    bool path = s->ways.far[WAY_ROAD] < s->ways.width[WAY_ROAD] + (noise(x, z, 7) >> 5) - 64
                || s->ways.far[WAY_TRAIL] < s->ways.width[WAY_TRAIL];
    if (s->ways.far[WAY_ROAD] < 7 * 256 || s->ways.far[WAY_TRAIL] < 7 * 256)
    {
        if (bridges_over(x, z))
            return GROUND_BRIDGE;
        // Tócsán, keskeny éren híd nélkül, töltésen megy át az út.
        if (land < SHORE)
            path = !bridges_beside(x, z) && (s->ways.far[WAY_ROAD] < s->ways.width[WAY_ROAD] || s->ways.far[WAY_TRAIL] < s->ways.width[WAY_TRAIL]);
    }
    if (path)
        return GROUND_PATH;
    if (land < SHORE)
    {
        cx = clamp(cx, 0, PLAN_WIDTH / 8 - 1);
        cz = clamp(cz, 0, PLAN_DEPTH / 8 - 1);
        bool burning = pool ? plan_burning(cx, cz) : cx >= SMOKE_CX && cz >= EMBER_CZ; // A Hamutál lávatengerben áll
        return burning ? GROUND_LAVA : GROUND_WATER;
    }
    patch(s->u, s->v, x, z, &px, &pz);
    GroundId base = plan_base(px, pz);
    if (s->ring && s->away < 128 + (int)(plan_hash(x, z) & 63) && plan_block(cx, cz))
        base = plan_base(cx, cz);
    base = base == GROUND_PATH ? GROUND_MOSS : base;
    // Homokos part, hol széles, hol egészen elvész. A hófödte és a hamus vidéké köves.
    int beach = 60 + (noise(x + 640, z + 130, 58) - FX(0.3)) / 6;
    if (!pool && land - SHORE < beach && s->ways.far[WAY_RIVER] - s->ways.width[WAY_RIVER] > 9 * 256)
        return base == GROUND_SNOW ? GROUND_SNOW : base == GROUND_ASH || base == GROUND_ROCK ? GROUND_ROCK : GROUND_SAND;
    // A magas hegyoldal kopár.
    if (s->hills > 52 && base != GROUND_SNOW && base != GROUND_ROCK && s->hills + (noise(x + 12, z + 45, 19) >> 7) - 16 > 62
        && s->ways.far[WAY_ROAD] > 9 * 256)
        return GROUND_ROCK;
    return base;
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

// Az aljnövényzet vidékenként: nyolc egyforma esély. Rönk és tuskó csak erdőben van.
static PropId undergrowth(int land, GroundId ground, uint32_t pick, bool woods)
{
    static const uint8_t green[8] = { PROP_BUSH, PROP_FERN, PROP_FLOWERS, PROP_FLOWERS, PROP_FERN, PROP_FERN, PROP_PEBBLES, PROP_BUSH };
    static const uint8_t moss[8] = { PROP_FERN, PROP_MUSHROOM, PROP_PEBBLES, PROP_FERN, PROP_BUSH, PROP_FLOWERS, PROP_MUSHROOM, PROP_FERN };
    static const uint8_t ash[8] = { PROP_PEBBLES, PROP_THORNS, PROP_PEBBLES, PROP_BOULDER, PROP_PEBBLES, PROP_THORNS, PROP_THORNS, PROP_PEBBLES };
    static const uint8_t snow[8] = { PROP_PEBBLES, PROP_BUSH, PROP_ICICLES, PROP_PEBBLES, PROP_ICICLES, PROP_PEBBLES, PROP_BUSH, PROP_ICICLES };
    static const uint8_t sand[8] = { PROP_PEBBLES, PROP_THORNS, PROP_THORNS, PROP_PEBBLES, PROP_THORNS, PROP_BUSH, PROP_PEBBLES, PROP_PEBBLES };
    static const uint8_t cave[8] = { PROP_PEBBLES, PROP_MUSHROOM, PROP_PEBBLES, PROP_FERN, PROP_PEBBLES, PROP_GLOW_SHROOM, PROP_FERN, PROP_PEBBLES };
    static const uint8_t reef[8] = { PROP_KELP, PROP_PEBBLES, PROP_CORAL, PROP_REEDS, PROP_KELP, PROP_PEBBLES, PROP_CORAL, PROP_KELP };
    static const uint8_t dream[8] = { PROP_FERN, PROP_MUSHROOM, PROP_PEBBLES, PROP_FLOWERS, PROP_GLOW_SHROOM, PROP_FERN, PROP_PEBBLES, PROP_FLOWERS };
    if (woods && (pick >> 3) % 9 == 0)
        return pick >> 7 & 1 ? PROP_LOG : PROP_STUMP;
    pick &= 7;
    if (land == LAND_SMOKE)
        return dream[pick];
    if (land == LAND_ABYSS)
        return reef[pick];
    if (land == LAND_DEEP)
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
        int a, b;
        patch(s->u + (int)(h >> 8 & 1023) - 512, s->v + (int)(h >> 18 & 1023) - 512, x, z, &a, &b);
        uint32_t pick = plan_hash(gx, gz + 70000);
        for (int turn = 0; turn < 3; turn++, pick >>= 6)
        {
            if (turn && thick < FX(0.3) + turn * FX(0.18))
                break;
            PropId prop = plan_prop_of(plan_letter(a * 8 + (pick & 7), b * 8 + (pick >> 3 & 7)));
            if (natural(prop))
                return variety(prop, ground, h >> 26, plan_land(a, b) == LAND_JUNGLE);
        }
    }
    gx = x / 2;
    gz = z / 2;
    h = plan_hash(gx + 9000, gz + 30000);
    if (x - gx * 2 == (int)(h & 1) && z - gz * 2 == (int)(h >> 1 & 1) && road > 760
        && (int)(h >> 4 & 4095) < 500 + noise(x + 90, z + 700, 13) / 3)
    {
        // Erdő: ahol a környék betűi közt sok a fa.
        int a, b, trees = 0;
        patch(s->u, s->v, x, z, &a, &b);
        for (int k = 0; k < 16; k++)
        {
            PropId prop = plan_prop_of(plan_letter(a * 8 + k % 4 * 2, b * 8 + k / 4 * 2));
            trees += prop == PROP_TREE || prop == PROP_GOLD_TREE || prop == PROP_DEAD_TREE;
        }
        return undergrowth(plan_land(s->u >> 11, s->v >> 11), ground, h >> 20, trees > 2);
    }
    return PROP_NONE;
}

// Ahol út vagy ösvény érkezik egy rajzhoz, ott a kerítésen, falon, bozóton rés van.
static bool gateway(int cx, int cz, int x, int z)
{
    PlanBlock b;
    PlanSpot m;
    int bits = plan_roads(cx, cz) | plan_trails(cx, cz);
    if (!bits || !frame_at(cx, cz, &b, &m))
        return false;
    // A darab közepe a világban, a rajz kétszeres.
    int dx = x - (m.x - b.w + 2 * (cx * 8 + 4 - b.x)), dz = z - (m.z - b.h + 2 * (cz * 8 + 4 - b.z));
    return (bits & 1 && dz < -3 && abs(dx) < 3) || (bits & 2 && dx > 2 && abs(dz) < 3)
           || (bits & 4 && dz > 2 && abs(dx) < 3) || (bits & 8 && dx < -3 && abs(dz) < 3);
}

LandCell land_cell(int x, int z)
{
    if ((unsigned)x >= REGION_WIDTH || (unsigned)z >= OUTDOOR_DEPTH)
        return (LandCell){ GROUND_WATER, PROP_NONE };
    Spot s;
    locate(2 * x + 1, 2 * z + 1, &s);
    int u = s.u, v = s.v;
    LandCell out = { ground_of(&s, x, z), PROP_NONE };
    bool deep = plan_deep(u >> 11, v >> 11);
    PropId drawn = s.core || deep ? plan_prop_of(plan_letter(s.px, s.pz)) : PROP_NONE;
    if (s.core)
    {
        // A kétszeres rajzon minden tárgy a négy mezője közül az elsőn áll.
        if (drawn == PROP_CAVE_WALL || (!(u & 128) && !(v & 128)))
            out.prop = drawn;
        if ((natural(out.prop) || out.prop == PROP_FENCE || out.prop == PROP_WALL || out.prop == PROP_BARREL) && gateway(u >> 11, v >> 11, x, z))
            out.prop = PROP_NONE;
        return out;
    }
    if (drawn == PROP_CAVE_WALL)
    {
        out.prop = drawn;
        return out;
    }
    if (out.ground == GROUND_WATER || out.ground == GROUND_LAVA || out.ground == GROUND_BRIDGE || out.ground == GROUND_PATH)
        return out;
    // Lámpás a főút mellett, a kanyarokat kísérve.
    int road = s.ways.far[WAY_ROAD];
    if (road >= 900 && road < 1156 && (x * 5 + z * 3) % 13 == 0 && plan_hash(x / 9, z / 9) % 4 == 0)
    {
        // Lámpás helyett néhol útjelző, kereszteződésben gyakran.
        int ways = plan_roads(u >> 11, v >> 11);
        bool cross = (ways & 1) + (ways >> 1 & 1) + (ways >> 2 & 1) + (ways >> 3 & 1) > 2;
        out.prop = plan_hash(x / 9 + 5, z / 9) % (cross ? 2 : 7) == 0 ? PROP_SIGNPOST : PROP_LAMP;
        return out;
    }
    if (s.ways.far[WAY_TRAIL] < road)
        road = s.ways.far[WAY_TRAIL] + 300; // Az ösvényhez közelebb nő a fű
    out.prop = flora(&s, x, z, out.ground, road);
    return out;
}

GroundId land_ground(int x, int z)
{
    if ((unsigned)x >= REGION_WIDTH || (unsigned)z >= OUTDOOR_DEPTH)
        return GROUND_WATER;
    Spot s;
    locate(2 * x + 1, 2 * z + 1, &s);
    return ground_of(&s, x, z);
}

int land_road(int x, int z)
{
    if ((unsigned)x >= REGION_WIDTH || (unsigned)z >= OUTDOOR_DEPTH)
        return 99;
    Spot s;
    int best = 99;
    locate(2 * x + 1, 2 * z + 1, &s);
    bool deep = plan_deep(s.u >> 11, s.v >> 11);
    if (!deep && !s.core)
    {
        ways_near(s.u, s.v, &s.ways);
        for (int k = WAY_ROAD; k <= WAY_TRAIL; k++)
            if (s.ways.far[k] < WAY_FAR && s.ways.far[k] >> 8 < best)
                best = s.ways.far[k] >> 8;
    }
    if (s.core || s.ring || deep)
        for (int dz = -3; dz <= 3; dz++)
            for (int dx = -3; dx <= 3; dx++)
                if (paved(plan_ground(s.px + dx, s.pz + dz)))
                {
                    int a = abs(dx), b = abs(dz), d = (a > b ? a + b / 2 : b + a / 2) * (deep && !s.core ? 9 : 4) / 2;
                    if (d < best)
                        best = d;
                }
    return best;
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

#define SHOULDER 200  // Az útpálya szélén túl ennyi még vízszintes, 1/256 mező
#define VERGE    2560 // Innen ennyi alatt simul a tájba

static int32_t terrain(int x, int z)
{
    if ((unsigned)x >= REGION_WIDTH || (unsigned)z >= OUTDOOR_DEPTH)
        return 0;
    Spot s;
    locate(2 * x, 2 * z, &s);
    int cx = s.u >> 11, cz = s.v >> 11;
    if (plan_deep(cx, cz))
        return s.core ? 0 : noise(x + 3000, z + 700, 40) / 2 / 256 * s.away;
    bool block = plan_block(cx, cz) != NULL;
    int32_t own = 0, base = noise(x + 3000, z + 700, 110) * 9;
    if (block)
    {
        int ox, oz;
        plan_old(s.px, s.pz, &ox, &oz);
        own = relief(ox * ONE + (s.core ? s.u & 255 : 128), oz * ONE + (s.core ? s.v & 255 : 128));
    }
    else if (s.core || s.ring)
    {
        // A helyszín talpa vízszintes, a környéke hozzá simul.
        PlanSpot m = middles[cz][cx];
        own = plan_rise(cx, cz) * FX_ONE;
        if (plan_dry(cx, cz))
            own += noise(m.x + 3000, m.z + 700, 110) * 9 + (s.hills > 26 ? (s.hills - 26) * 500 : 0);
        if (lakes[cz][cx]) // A tó partja lapos: magasan egy meredek falú gödör volna
            own = FX(0.6);
    }
    if (s.core)
        return own;
    bool pool;
    int margin = dryness(&s, x, z, &pool) - SHORE;
    // Van, ahol a part lankás, máshol sziklafal szakad a tengerbe.
    int cliff = pool ? 0 : clamp((noise(x + 8100, z + 2200, 90) - FX(0.52)) >> 2, 0, 256);
    int flat = clamp(margin * 256 / (620 - cliff), 0, 256);
    int soft = (512 - flat) * flat >> 8;
    int32_t wild = 0;
    if (s.hills > 2)
    {
        int32_t big = noise_turned(x + 300, z + 900, 36), small = noise(x, z, 9);
        wild = (small * 3 / 2 + fx_mul(big, big) * 6) * (s.hills < 48 ? s.hills : 48) / 48;
        if (s.hills > 26)
        {
            // Hegység: éles gerincek, meredek falak.
            int32_t r = noise_turned(x + 7000, z + 100, 62) * 2 - FX_ONE, ridge = FX_ONE - abs(r);
            wild += (fx_mul(ridge, ridge) * 21 + noise_turned(x, z + 4000, 21) * 9) * (s.hills - 26) / 60;
        }
        if (s.hills > 34 && wild > FX(3))
        {
            // Sziklapadok: lankás tetők, köztük meredek falak.
            int32_t step = FX(5), part = wild % step, floor = wild - part;
            int32_t shelf = part < FX(2.5) ? part / 2 : FX(1.25) + (part - FX(2.5)) * 3 / 2;
            wild += (floor + shelf - wild) / 256 * clamp((s.hills - 34) * 12, 0, 256);
        }
    }
    // Az út völgyben fut: a hegy tőle távolodva emelkedik.
    int road = s.ways.far[WAY_ROAD], slope = clamp(road - 900, 0, 5120);
    slope = slope * 3 / 2 - slope * (slope / 16) / 640; // Eleinte meredekebb
    wild = wild / 5120 * slope;
    wild = wild / 256 * s.away;
    // A víz felé a hegy lassan lejt: különben a fala egyetlen mezőn szakadna le.
    int inland = clamp(margin * 256 / 1800, 0, 256);
    wild = wild / 256 * ((512 - inland) * inland >> 8);
    int32_t height = (base + wild) / 256 * soft + cliff * 48 * (flat > 64 ? 64 : flat) / 64;
    height = height / 256 * s.away + own / 256 * (256 - s.away);
    if (s.ways.far[WAY_TRAIL] < 3300)
    {
        // Az ösvény egyenletesen emelkedik, a hegyoldalba vágva.
        int t = clamp((s.ways.far[WAY_TRAIL] - 420) * 256 / 2880, 0, 256);
        t = 256 - (256 - t) * clamp(s.away * 6, 0, 256) / 256; // A kézi rajz széle marad
        int32_t path = (base / 256 * soft) + s.ways.rise;
        height = path + (height - path) / 256 * t;
    }
    // Az utak magassága előre ki van egyenlítve: sehol sem meredek, és a hidak végén pont
    // akkora, mint a híd. A táj két oldalt simul hozzá.
    int32_t level;
    int off = ways_level(s.u, s.v, &level);
    if (off < SHOULDER + VERGE)
    {
        int t = clamp((off - SHOULDER) * 256 / VERGE, 0, 256);
        t = 256 - (256 - t) * clamp(s.away * 6, 0, 256) / 256; // A kézi rajz széle marad
        t = (768 - 2 * t) * t / 256 * t >> 8;
        height = level + (height - level) / 256 * t;
    }
    return height;
}

int32_t land_height(int x, int z)
{
    int32_t height = terrain(x, z), level;
    if ((unsigned)z >= OUTDOOR_DEPTH)
        return height;
    int near = bridges_ramp(x, z, &level);
    return near ? height + (level - height) / 256 * near : height;
}

bool land_sheet(int hx, int hz, int *u, int *v)
{
    Spot s;
    int gx = hx / (2 * COARSE), gz = hz / (2 * COARSE), fx = hx - gx * 2 * COARSE, fz = hz - gz * 2 * COARSE;
    const Rough *a = rough_at(gx, gz), *b = rough_at(gx + 1, gz), *c = rough_at(gx, gz + 1), *d = rough_at(gx + 1, gz + 1);
    int wa = (16 - fx) * (16 - fz), wb = fx * (16 - fz), wc = (16 - fx) * fz, wd = fx * fz;
    *u = (a->u * wa + b->u * wb + c->u * wc + d->u * wd) >> 8;
    *v = (a->v * wa + b->v * wb + c->v * wc + d->v * wd) >> 8;
    locate(hx, hz, &s);
    return s.core;
}

bool land_wet(int x, int z)
{
    Spot s;
    bool pool;
    if ((unsigned)x >= REGION_WIDTH || (unsigned)z >= OUTDOOR_DEPTH)
        return true;
    locate(2 * x + 1, 2 * z + 1, &s);
    if (s.core || plan_deep(s.u >> 11, s.v >> 11))
        return s.core && (water(plan_ground(s.px, s.pz)) || plan_ground(s.px, s.pz) == GROUND_LAVA);
    return dryness(&s, x, z, &pool) < SHORE;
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
    land_to_layout(x, z, px, pz);
    plan_old(*px, *pz, px, pz);
}

void land_to_layout(int x, int z, int *px, int *pz)
{
    Spot s;
    PlanBlock b;
    PlanSpot m;
    locate(2 * clamp(x, 0, REGION_WIDTH - 1) + 1, 2 * clamp(z, 0, OUTDOOR_DEPTH - 1) + 1, &s);
    *px = s.px;
    *pz = s.pz;
    if (s.core || !frame_at(s.u >> 11, s.v >> 11, &b, &m))
        return;
    // A rajz körüli sáv már a szomszéd darabé.
    int dx = abs(x - m.x) * 128 / b.w, dz = abs(z - m.z) * 128 / b.h;
    if (dx > dz)
        *px = x < m.x ? b.x - 1 : b.x + b.w;
    else
        *pz = z < m.z ? b.z - 1 : b.z + b.h;
    *px = clamp(*px, 0, PLAN_WIDTH - 1);
    *pz = clamp(*pz, 0, PLAN_DEPTH - 1);
}

void land_from_plan(int px, int pz, int *x, int *z)
{
    if (pz >= PLAN_DEPTH)
    {
        *x = px;
        *z = pz >= OUTDOOR_DEPTH ? pz : pz - PLAN_DEPTH + OUTDOOR_DEPTH;
        return;
    }
    plan_new(px, pz, &px, &pz);
    land_from_layout(px, pz, x, z);
}

void land_from_layout(int px, int pz, int *x, int *z)
{
    PlanBlock b;
    PlanSpot m;
    if (frame_at(px >> 3, pz >> 3, &b, &m))
    {
        *x = m.x - b.w + 2 * (px - b.x);
        *z = m.z - b.h + 2 * (pz - b.z);
        return;
    }
    unsheet(px * ONE + 128, pz * ONE + 128, x, z);
}
