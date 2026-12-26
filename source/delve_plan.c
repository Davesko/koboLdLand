#include "delve_plan.h"

#include <stddef.h>
#include <stdlib.h>

#include "regions.h"

#define E  DELVE_ENTRY
#define P  DELVE_PACK
#define G  DELVE_GOAL
#define T  DELVE_TRAP
#define MI DELVE_MINI
#define MA DELVE_MAIN
#define S  DELVE_SECRET
#define ALL DELVE_ALL
#define CR  DELVE_CRACK

// { x, z, w, h, honnan, kanyar, fajta, kulcs, extra }. A 0. terem a bejárat, az ajtaja a regions.c-ben.
static const DelveRoom rooms[HALL_COUNT][DELVE_ROOMS] = {
    { // Spórakert: kanyargó kert
        { 40, 80, 16, 15, 0, 0, E, 0, 0 },        { 38, 58, 20, 16, 0, 0, P, 0, 2 },
        { 8, 57, 20, 18, 1, 0, G, 0, 1 },         { 8, 30, 20, 18, 2, 0, MI, 2, 0 },
        { 38, 32, 14, 14, 3, 0, T, 0, TRAP_SPIKES }, { 62, 25, 28, 28, 4, 0, MA, ALL, 0 },
        { 68, 62, 10, 8, 1, 0, S, CR, 0 },
    },
    { // Salakverem: kör a kohó körül
        { 8, 80, 16, 15, 0, 0, E, 0, 0 },         { 6, 54, 20, 18, 0, 0, P, 0, 1 },
        { 34, 58, 28, 10, 1, 0, T, 0, TRAP_BARREL }, { 70, 54, 20, 18, 2, 0, G, 0, 1 },
        { 70, 28, 20, 18, 3, 0, MI, 3, 0 },       { 42, 29, 18, 16, 4, 0, P, 0, 1 | PATROL | LOCKED },
        { 6, 12, 28, 28, 5, 1, MA, ALL, 0 },      { 46, 9, 10, 8, 5, 0, S, CR, 0 },
    },
    { // Dérkripta: főhajó két oldalkápolnával
        { 40, 81, 16, 14, 0, 0, E, 0, 0 },        { 38, 48, 20, 26, 0, 0, P, 0, 2 | LOCKED },
        { 66, 52, 20, 18, 1, 0, G, 0, 1 },        { 68, 24, 18, 18, 2, 0, MI, 2, 0 },
        { 12, 54, 14, 14, 1, 0, T, 0, TRAP_CRUMBLE }, { 8, 28, 18, 18, 4, 1, MI, 0, 0 },
        { 34, 10, 28, 28, 1, 0, MA, ALL, 0 },     { 12, 8, 10, 8, 5, 0, S, CR, 0 },
    },
    { // Mélyharang: csigavonalban lefelé, középen a harang
        { 6, 80, 16, 15, 0, 0, E, 0, 0 },         { 32, 78, 20, 16, 0, 0, P, 0, 1 | PATROL },
        { 70, 74, 20, 18, 1, 0, G, 0, 1 },        { 72, 44, 18, 18, 2, 0, MI, 2, 0 },
        { 74, 14, 14, 18, 3, 0, T, 0, TRAP_SPIKES }, { 42, 6, 20, 18, 4, 0, G, 0, 1 },
        { 8, 8, 18, 18, 5, 0, MI, 5, 0 },         { 6, 38, 18, 16, 6, 0, P, 0, 1 | LOCKED },
        { 34, 34, 28, 28, 7, 0, MA, ALL, 0 },     { 8, 62, 10, 8, 7, 0, S, CR, 0 },
    },
    { // Tűzkereszt: kereszt alakú templom
        { 40, 82, 16, 13, 0, 0, E, 0, 0 },        { 36, 50, 24, 20, 0, 0, P, 0, 2 | LOCKED },
        { 6, 50, 20, 18, 1, 0, G, 0, 1 },         { 9, 28, 14, 16, 2, 0, T, 2, TRAP_JETS },
        { 6, 4, 20, 18, 3, 0, MI, 0, 0 },         { 70, 50, 20, 18, 1, 0, G, 0, 1 },
        { 75, 27, 10, 18, 5, 0, T, 5, TRAP_BARREL }, { 70, 4, 20, 18, 6, 0, MI, 0, 0 },
        { 34, 8, 28, 28, 1, 0, MA, ALL, 0 },      { 74, 78, 10, 8, 5, 0, S, CR, 0 },
    },
    { // Holdtorony: cikcakkban a csúcsig
        { 72, 82, 16, 13, 0, 0, E, 0, 0 },        { 40, 76, 20, 16, 0, 0, P, 0, 1 | PATROL },
        { 6, 74, 20, 18, 1, 0, G, 0, 1 },         { 8, 48, 18, 16, 2, 0, P, 2, 1 },
        { 38, 48, 20, 18, 3, 0, MI, 0, 0 },       { 70, 50, 14, 16, 4, 0, T, 0, TRAP_CRUMBLE },
        { 68, 22, 20, 18, 5, 0, G, 0, 1 | LOCKED }, { 40, 24, 18, 16, 6, 0, MI, 6, 0 },
        { 4, 8, 28, 28, 7, 0, MA, ALL, 0 },       { 64, 4, 10, 8, 6, 0, S, CR, 0 },
    },
    { // Vámház: raktársor
        { 6, 80, 16, 15, 0, 0, E, 0, 0 },         { 4, 54, 22, 18, 0, 0, P, 0, 2 },
        { 34, 54, 20, 18, 1, 0, G, 0, 1 },        { 62, 54, 20, 18, 2, 0, MI, 2, 0 },
        { 65, 28, 14, 18, 3, 0, T, 0, TRAP_JETS }, { 62, 4, 20, 18, 4, 0, G, 0, 1 },
        { 34, 6, 18, 16, 5, 0, MI, 5, 0 },        { 2, 12, 28, 28, 6, 0, MA, ALL, 0 },
        { 35, 34, 18, 14, 2, 0, P, 0, 1 | LOCKED }, { 66, 80, 10, 8, 3, 0, S, CR, 0 },
    },
    { // Behajtóiroda: egyik ügyintézőtől a másikig
        { 74, 82, 16, 13, 0, 0, E, 0, 0 },        { 70, 56, 22, 18, 0, 0, P, 0, 2 },
        { 74, 34, 14, 14, 1, 0, T, 0, TRAP_JETS }, { 70, 8, 20, 18, 2, 0, G, 0, 1 },
        { 40, 8, 20, 18, 3, 0, MI, 3, 0 },        { 38, 34, 20, 18, 4, 0, P, 0, 1 | PATROL | LOCKED },
        { 38, 60, 20, 18, 5, 0, G, 0, 1 },        { 8, 66, 18, 18, 6, 0, MI, 6, 0 },
        { 10, 44, 14, 14, 7, 0, T, 0, TRAP_SPIKES }, { 4, 8, 28, 26, 8, 0, MA, ALL, 0 },
        { 43, 86, 10, 8, 6, 0, S, CR, 0 },
    },
    { // Záróra: a kocsma két szárnya, középen a pult
        { 40, 82, 16, 13, 0, 0, E, 0, 0 },        { 36, 62, 24, 16, 0, 0, P, 0, 2 },
        { 6, 60, 20, 18, 1, 0, G, 0, 1 },         { 6, 34, 20, 18, 2, 0, MI, 2, 0 },
        { 10, 10, 14, 16, 3, 0, T, 0, TRAP_CRUMBLE }, { 32, 6, 18, 16, 4, 0, P, 0, 2 | LOCKED },
        { 70, 60, 20, 18, 1, 0, G, 0, 1 },        { 74, 34, 12, 18, 6, 0, T, 6, TRAP_BARREL },
        { 70, 6, 20, 18, 7, 0, MI, 0, 0 },        { 34, 28, 28, 28, 1, 0, MA, ALL, 0 },
        { 56, 8, 8, 8, 5, 0, S, CR, 0 },
    },
    { // Visszhangakna: hosszú bányajárat
        { 6, 82, 16, 13, 0, 0, E, 0, 0 },         { 9, 52, 10, 24, 0, 0, T, 0, TRAP_BARREL },
        { 6, 28, 20, 18, 1, 0, P, 0, 2 },         { 6, 4, 20, 18, 2, 0, G, 0, 1 },
        { 34, 4, 18, 18, 3, 0, MI, 3, 0 },        { 34, 30, 18, 16, 4, 0, P, 0, 1 | PATROL },
        { 32, 54, 20, 18, 5, 0, G, 0, 1 },        { 34, 80, 16, 14, 6, 0, T, 6, TRAP_CRUMBLE },
        { 60, 76, 20, 18, 7, 0, MI, 0, 0 },       { 62, 40, 28, 28, 8, 1, MA, ALL, 0 },
        { 62, 6, 20, 16, 4, 0, P, 0, 2 | LOCKED }, { 68, 26, 8, 8, 10, 0, S, CR, 0 },
    },
    { // Sókatlan: kanyargó sópárlók
        { 74, 82, 16, 13, 0, 0, E, 0, 0 },        { 70, 56, 22, 18, 0, 0, P, 0, 2 },
        { 42, 54, 20, 18, 1, 0, G, 0, 1 },        { 40, 80, 22, 14, 2, 0, P, 2, 1 | PATROL },
        { 8, 76, 20, 18, 3, 0, MI, 0, 0 },        { 11, 52, 14, 16, 4, 0, T, 0, TRAP_SPIKES },
        { 6, 28, 20, 18, 5, 0, G, 0, 1 | LOCKED }, { 8, 2, 18, 18, 6, 0, MI, 6, 0 },
        { 34, 4, 20, 14, 7, 0, T, 0, TRAP_JETS }, { 62, 10, 28, 28, 8, 0, MA, ALL, 0 },
        { 40, 34, 10, 8, 6, 0, S, CR, 0 },
    },
    { // Törött Égbolt: két törött szárny, köztük az ég
        { 40, 82, 16, 13, 0, 0, E, 0, 0 },        { 38, 60, 20, 16, 0, 0, P, 0, 2 },
        { 10, 62, 16, 14, 1, 0, T, 0, TRAP_CRUMBLE }, { 6, 36, 20, 18, 2, 0, G, 0, 1 },
        { 6, 8, 20, 18, 3, 0, MI, 3, 0 },         { 72, 60, 14, 18, 1, 0, T, 0, TRAP_SPIKES },
        { 70, 34, 20, 18, 5, 0, G, 0, 1 },        { 70, 6, 20, 18, 6, 0, MI, 6, 0 },
        { 38, 40, 20, 14, 1, 0, P, ALL, 2 | LOCKED }, { 34, 4, 28, 28, 8, 0, MA, 0, 0 },
        { 13, 84, 10, 8, 2, 0, S, CR, 0 },
    },
};

typedef struct { uint8_t ground, path, pool, prop[3]; } Theme;
static const Theme themes[HALL_COUNT] = {
    { GROUND_MOSS, GROUND_GRASS, 0, { PROP_BIG_MUSHROOM, PROP_MUSHROOM, PROP_GLOW_SHROOM } },
    { GROUND_ROCK, GROUND_ASH, GROUND_LAVA, { PROP_ROCK, PROP_CAMPFIRE, PROP_ANVIL } },
    { GROUND_SNOW, GROUND_ROCK, 0, { PROP_GRAVE, PROP_BEACON, PROP_ICICLES } },
    { GROUND_SAND, GROUND_ROCK, GROUND_WATER, { PROP_CORAL, PROP_BARREL, PROP_GLOW_SHROOM } },
    { GROUND_ASH, GROUND_ROCK, GROUND_LAVA, { PROP_CAMPFIRE, PROP_SPIRE, PROP_COLUMN } },
    { GROUND_ROCK, GROUND_SNOW, 0, { PROP_CRYSTAL, PROP_COLUMN, PROP_LAMP } },
    { GROUND_SAND, GROUND_MOSS, 0, { PROP_BARREL, PROP_TABLE, PROP_BARREL } },
    { GROUND_ROCK, GROUND_SAND, 0, { PROP_BOARD, PROP_TABLE, PROP_BARREL } },
    { GROUND_ASH, GROUND_SAND, 0, { PROP_BARREL, PROP_STOOL, PROP_TABLE } },
    { GROUND_ROCK, GROUND_SAND, 0, { PROP_STALAGMITE, PROP_BEACON, PROP_ROCK } },
    { GROUND_SNOW, GROUND_SAND, GROUND_WATER, { PROP_CRYSTAL, PROP_STALAGMITE, PROP_TUB } },
    { GROUND_ASH, GROUND_SNOW, 0, { PROP_CRYSTAL, PROP_COLUMN, PROP_LAMP } },
};

static int open_hall = -1;
static unsigned open_gates, known_seen, known_done;

int delve_hall(int x, int z)
{
    if (!in_hall(z) || x < 0)
        return -1;
    int k = x / HALL_PITCH;
    return k < HALL_COUNT ? k : -1;
}

int delve_room_count(int hall)
{
    int n = 0;
    while (n < DELVE_ROOMS && rooms[hall][n].w)
        n++;
    return n;
}

const DelveRoom *delve_room(int hall, int room)
{
    return (unsigned)hall < HALL_COUNT && (unsigned)room < DELVE_ROOMS && rooms[hall][room].w ? &rooms[hall][room] : NULL;
}

int delve_trap(const DelveRoom *r) { return r->kind == DELVE_TRAP ? r->extra : TRAP_NONE; }

int delve_packs(const DelveRoom *r)
{
    return r->kind == DELVE_PACK || r->kind == DELVE_GOAL ? (r->extra & PACKS) + (r->extra & PATROL ? 1 : 0) : 0;
}

bool delve_has_chest(const DelveRoom *r)
{
    return r->kind == DELVE_SECRET || ((r->kind == DELVE_PACK || r->kind == DELVE_GOAL) && r->extra & LOCKED);
}

int delve_mini(int hall, int room)
{
    int n = 0;
    if (!delve_room(hall, room) || rooms[hall][room].kind != DELVE_MINI)
        return -1;
    for (int i = 0; i < room; i++)
        n += rooms[hall][i].kind == DELVE_MINI;
    return n;
}

int delve_minis(int hall)
{
    int n = 0;
    for (int i = 0; i < DELVE_ROOMS; i++)
        n += rooms[hall][i].w && rooms[hall][i].kind == DELVE_MINI;
    return n;
}

static bool within(const DelveRoom *r, int x, int z, int rim)
{
    return x >= r->x - rim && x < r->x + r->w + rim && z >= r->z - rim && z < r->z + r->h + rim;
}

static int mid_x(const DelveRoom *r) { return r->x + r->w / 2; }
static int mid_z(const DelveRoom *r) { return r->z + r->h / 2; }

static bool leg(int x, int z, int x0, int z0, int x1, int z1)
{
    int t;
    if (x0 > x1) t = x0, x0 = x1, x1 = t;
    if (z0 > z1) t = z0, z0 = z1, z1 = t;
    return x >= x0 - 2 && x < x1 + 2 && z >= z0 - 2 && z < z1 + 2;
}

static bool in_way(int hall, int room, int x, int z)
{
    if (!room)
        return false;
    const DelveRoom *r = &rooms[hall][room], *f = &rooms[hall][r->from];
    int ax = mid_x(f), az = mid_z(f), bx = mid_x(r), bz = mid_z(r);
    int cx = r->bend ? bx : ax, cz = r->bend ? az : bz;
    return leg(x, z, ax, az, cx, cz) || leg(x, z, cx, cz, bx, bz);
}

static int room_of(int hall, int x, int z)
{
    for (int i = 0; i < DELVE_ROOMS && rooms[hall][i].w; i++)
        if (within(&rooms[hall][i], x, z, 0))
            return i;
    return -1;
}

// Melyik terem folyosója. Zárt kapuk közül a kapujáé az első.
static int way_of(int hall, int x, int z)
{
    for (int i = 1; i < DELVE_ROOMS && rooms[hall][i].w; i++)
        if (in_way(hall, i, x, z))
            return i;
    return -1;
}

// A mező helye a dungeonön belül. Hamis: rajta kívül van.
static bool local_of(int x, int z, int *hall, int *lx, int *lz)
{
    *hall = delve_hall(x, z);
    *lx = x % HALL_PITCH;
    *lz = z - HALL_TOP;
    return *hall >= 0 && (unsigned)*lx < DELVE_SIZE && (unsigned)*lz < DELVE_SIZE;
}

int delve_room_at(int x, int z)
{
    int hall, lx, lz;
    return local_of(x, z, &hall, &lx, &lz) ? room_of(hall, lx, lz) : -1;
}

bool delve_seen(int x, int z, unsigned seen)
{
    int hall, lx, lz;
    if (!local_of(x, z, &hall, &lx, &lz))
        return false;
    int r = room_of(hall, lx, lz);
    if (r >= 0)
        return seen >> r & 1;
    // A bejárt teremből nyíló folyosó is látszik, a titkos teremé csak utólag.
    for (int i = 1; i < DELVE_ROOMS && rooms[hall][i].w; i++)
        if (in_way(hall, i, lx, lz) && (seen >> i & 1 || (seen >> rooms[hall][i].from & 1 && (rooms[hall][i].key != DELVE_CRACK || (hall == open_hall && open_gates >> i & 1)))))
            return true;
    return false;
}

// A nagy termek sarka le van vágva, vagy tó áll benne: mindegyik ura más teremben lakik.
static LandCell corner_cell(int hall, const DelveRoom *r, int x, int z, LandCell cell)
{
    static const uint8_t cuts[HALL_COUNT] = { 8, 5, 6, 9, 7, 10, 3, 4, 7, 9, 6, 10 };
    int dx = x - r->x < r->x + r->w - 1 - x ? x - r->x : r->x + r->w - 1 - x;
    int dz = z - r->z < r->z + r->h - 1 - z ? z - r->z : r->z + r->h - 1 - z, cut = cuts[hall];
    if (dx + dz < cut - 2 && !themes[hall].pool)
        return (LandCell){ cell.ground, PROP_CAVE_WALL };
    if (dx + dz < cut - 2)
        return (LandCell){ themes[hall].pool, PROP_NONE };
    // Oszlopok a sarkok előtt, a csapások és a trükkök helyein kívül.
    if (dx == dz && dx == (cut + 1) / 2 + 1 && dx < 5)
        cell.prop = themes[hall].prop[1];
    return cell;
}

LandCell delve_cell(int x, int z)
{
    int hall, lx, lz;
    LandCell rock = { GROUND_ROCK, PROP_CAVE_WALL };
    if (!local_of(x, z, &hall, &lx, &lz))
        return rock;
    const Theme *theme = &themes[hall];
    rock.ground = theme->ground;
    int k = room_of(hall, lx, lz);
    if (k < 0)
        return way_of(hall, lx, lz) >= 0 ? (LandCell){ theme->path, PROP_NONE } : rock;
    const DelveRoom *r = &rooms[hall][k];
    LandCell cell = { theme->ground, PROP_NONE };
    if (r->kind == DELVE_TRAP)
        cell.ground = theme->path;
    if (k == 0 && lz >= r->z + r->h - 6 && abs(lx - mid_x(r)) < 4)
        return cell;
    if (r->kind == DELVE_MAIN || r->kind == DELVE_MINI)
        cell = corner_cell(hall, r, lx, lz, cell);
    bool shaped = cell.prop || (r->kind != DELVE_TRAP && cell.ground != theme->ground);
    bool rim = lx == r->x || lz == r->z || lx == r->x + r->w - 1 || lz == r->z + r->h - 1;
    unsigned hash = (unsigned)(lx * 7919 + lz * 104729 + hall * 31) * 2654435761u >> 16;
    int gx, gz;
    delve_chest(hall, k, &gx, &gz);
    if (!shaped && rim && r->kind != DELVE_TRAP && hash % 6 == 0 && (abs(gx - x) > 1 || abs(gz - z) > 1))
        cell.prop = theme->prop[hash / 6 % 3], shaped = true;
    // A folyosó torka mindig szabad.
    for (int i = 1; shaped && i < DELVE_ROOMS && rooms[hall][i].w; i++)
        for (int n = 0; n < 9; n++)
            if ((i == k || rooms[hall][i].from == k) && in_way(hall, i, lx + n % 3 - 1, lz + n / 3 - 1))
                return (LandCell){ theme->ground, PROP_NONE };
    return cell;
}

void delve_center(int hall, int room, int *x, int *z)
{
    const DelveRoom *r = &rooms[hall][room];
    *x = hall * HALL_PITCH + mid_x(r);
    *z = HALL_TOP + mid_z(r);
}

void delve_bend(int hall, int room, int *x, int *z)
{
    const DelveRoom *r = &rooms[hall][room], *f = &rooms[hall][r->from];
    *x = hall * HALL_PITCH + mid_x(r->bend ? r : f);
    *z = HALL_TOP + mid_z(r->bend ? f : r);
}

// A folyosó utolsó szakasza a terem közepe felé tart: ahol a falát eléri, ott a kapu.
void delve_gate(int hall, int room, int *x, int *z, bool *across)
{
    const DelveRoom *r = &rooms[hall][room], *f = &rooms[hall][r->from];
    int ax = r->bend ? mid_x(r) : mid_x(f), az = r->bend ? mid_z(f) : mid_z(r);
    bool upright = r->bend || within(r, ax, az, 0); // Függőlegesen érkezik
    if (upright && !r->bend)
        az = mid_z(f);
    if (upright && r->bend && within(r, ax, az, 0)) // Végig vízszintes volt
        upright = false, ax = mid_x(f);
    *across = upright;
    if (upright)
    {
        *x = ax;
        *z = az > mid_z(r) ? r->z + r->h : r->z - 1;
    }
    else
    {
        *z = r->bend ? mid_z(f) : mid_z(r);
        *x = ax > mid_x(r) ? r->x + r->w : r->x - 1;
    }
    *x += hall * HALL_PITCH;
    *z += HALL_TOP;
}

void delve_chest(int hall, int room, int *x, int *z)
{
    const DelveRoom *r = &rooms[hall][room];
    bool secret = r->kind == DELVE_SECRET;
    *x = hall * HALL_PITCH + (secret ? mid_x(r) : r->x + r->w - 3);
    *z = HALL_TOP + (secret ? mid_z(r) : r->z + 2);
}

void delve_open(int hall, unsigned open)
{
    open_hall = hall;
    open_gates = open;
}

void delve_know(unsigned seen, unsigned done)
{
    known_seen = seen;
    known_done = done;
}

bool delve_dark(int x, int z)
{
    int hall = delve_hall(x, z);
    return hall >= 0 && !delve_seen(x, z, hall == open_hall ? known_seen : 1);
}

int delve_next(int hall)
{
    const DelveRoom *r;
    if (hall != open_hall)
        return -1;
    for (int i = 1; (r = delve_room(hall, i)); i++)
    {
        bool reach = true;
        for (int k = i; k; k = rooms[hall][k].from)
            reach &= !rooms[hall][k].key || open_gates >> k & 1;
        if (reach && !(known_done >> i & 1) && (r->kind == DELVE_GOAL || r->kind == DELVE_MINI || r->kind == DELVE_MAIN))
            return i;
    }
    return -1;
}

bool delve_fairy(int hall, int *x, int *z)
{
    const DelveRoom *r;
    for (int i = 0; (r = delve_room(hall, i)); i++)
        if (r->kind == DELVE_MAIN)
        {
            delve_center(hall, i, x, z);
            *x += 4; // A boss teteme mellett
            *z -= 3;
            return hall == open_hall && known_done >> i & 1;
        }
    return false;
}

bool delve_shut(int x, int z)
{
    int hall, lx, lz;
    if (!local_of(x, z, &hall, &lx, &lz) || hall != open_hall)
        return false;
    for (int i = 1; i < DELVE_ROOMS && rooms[hall][i].w; i++)
    {
        if (!rooms[hall][i].key || open_gates >> i & 1 || !within(&rooms[hall][i], lx, lz, 1))
            continue;
        int gx, gz;
        bool across;
        delve_gate(hall, i, &gx, &gz, &across);
        if (across ? z == gz && x >= gx - 2 && x < gx + 2 : x == gx && z >= gz - 2 && z < gz + 2)
            return true;
    }
    return false;
}

bool delve_clear(int x, int z, int to_x, int to_z)
{
    int dx = to_x - x, dz = to_z - z, far = abs(dx) > abs(dz) ? abs(dx) : abs(dz), steps = far / 10 + 1;
    for (int k = 1; k < steps; k++)
    {
        int cx = (x + dx * k / steps) >> 4, cz = (z + dz * k / steps) >> 4;
        if (world_prop(cx, cz) == PROP_CAVE_WALL || delve_shut(cx, cz))
            return false;
    }
    return true;
}

int trap_pain(int trap)
{
    static const uint8_t pain[] = { 0, 9, 11, 13, 15 };
    return pain[trap];
}

int trap_barrel(int hall, int room, int clock)
{
    const DelveRoom *r = &rooms[hall][room];
    int longer = r->w > r->h ? r->w : r->h, t = (clock + hall * 40) & 255;
    return (t < 224 ? t : 224) * (longer * 16 + 32) / 224 - 16;
}

int trap_stage(int hall, int room, int clock, int cell_x, int cell_z)
{
    const DelveRoom *r = &rooms[hall][room];
    int x = cell_x - hall * HALL_PITCH - r->x, z = cell_z - HALL_TOP - r->z, t;
    if ((unsigned)x >= r->w || (unsigned)z >= r->h)
        return 0;
    switch (r->extra)
    {
        case TRAP_SPIKES: // Sakktábla: a két szín felváltva
            t = (clock + ((x / 3 + z / 3) & 1) * 128) & 255;
            return t < 44 ? 1 : t < 104 ? 2 : 0;
        case TRAP_JETS: // Minden negyedik sor, hullámban
        {
            int line = r->w > r->h ? x : z;
            if (line % 4 != 2)
                return 0;
            t = (clock + line / 4 * 64) & 255;
            return t < 40 ? 1 : t < 120 ? 2 : 0;
        }
        case TRAP_CRUMBLE: // Két mezős lapok, összevissza
            t = (clock + ((x / 2 * 5 + z / 2 * 3) % 8) * 32) & 255;
            return t < 50 ? 1 : t < 110 ? 2 : 0;
        default:
            return 0;
    }
}

bool trap_hits(int hall, int room, int clock, int x, int z)
{
    const DelveRoom *r = &rooms[hall][room];
    if (r->extra != TRAP_BARREL)
        return trap_stage(hall, room, clock, x >> 4, z >> 4) == 2;
    // A hordó a terem egyik felében gurul, a másik minden körben szabad.
    int lx = x - (hall * HALL_PITCH + r->x) * 16, lz = z - (HALL_TOP + r->z) * 16, at = trap_barrel(hall, room, clock);
    bool wide = r->w > r->h;
    int along = wide ? lx : lz, side = wide ? lz : lx, half = (wide ? r->h : r->w) * 8;
    if (along < 0 || side < 0 || side >= half * 2 || along >= (wide ? r->w : r->h) * 16)
        return false;
    return abs(along - at) < BARREL_R && (side < half) == !(clock >> 8 & 1);
}
