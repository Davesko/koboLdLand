#include "plan.h"

#include <stdlib.h>
#include <string.h>

#include "content.h"
#include "drawing.h"
#include "noise.h"
#include "regions.h"
#include "roads.h"
#include "shape.h"

typedef struct { int16_t x, z; const char *name, *letters; uint8_t kind, min, max; } Zone;
static const Zone zones[] = {
#define ZONE(x, z, name, letters, kind, min, max) { x, z, name, letters, MOB_##kind, min, max },
#include "zones.def"
#undef ZONE
};
#define ZONE_COUNT ((int)(sizeof(zones) / sizeof(zones[0])))

#define SITE(key, name, rise, ...) { '\0', name, GROUND_GRASS, 0, { __VA_ARGS__ } },
static const Piece sites[] = {
#include "sites.def"
#undef SITE
};
#define SITE(key, name, rise, ...) rise,
static const uint8_t site_rise[] = {
#include "sites.def"
#undef SITE
};
#define SITE(key, name, rise, ...) SITE_##key,
enum {
#include "sites.def"
#undef SITE
    SITE_COUNT
};

static const Piece peak = { '^', "Hegycsúcs", GROUND_ROCK, 6,
    { "R....R..", "...R....", ".R....R.", "........", "R...R...", "......R.", ".R......", "...R...R" } };
static const Piece glade = { '~', "Tisztás", GROUND_GRASS, 1,
    { "........", ".....m..", "........", "........", ".m......", "........", ".....R..", "........" } };

#define GRID_W (PLAN_WIDTH / CHUNK_CELLS)
#define GRID_D (PLAN_DEPTH / CHUNK_CELLS)
#define NONE   0xFFFF
static uint16_t origin[GRID_D][GRID_W];         // A rajz ide költözött darabja, vagy NONE
static uint16_t kin[GRID_D][GRID_W];            // A vadonban: a rajz melyik darabjára hasonlít
static uint16_t moved[DRAWING_D * DRAWING_W];   // A rajz darabja hová került, vagy NONE
static const Piece *wild[GRID_D][GRID_W];       // Vadon. NULL: tenger vagy kézi rajz
static uint8_t region[GRID_D][GRID_W];          // LandId
static uint8_t zone_of[GRID_D][GRID_W];         // 1-től, 0: nincs
static uint8_t site_of[GRID_D][GRID_W];         // PLAN_
static uint8_t block_grid[GRID_D][GRID_W];
static uint8_t trails[GRID_D][GRID_W], roads[GRID_D][GRID_W], rivers[GRID_D][GRID_W]; // Irány: É, K, D, Ny bit
static uint8_t soil[GRID_D][GRID_W];            // Alaptalaj
static uint8_t pools[GRID_D][GRID_W];           // Folyékony mezői
static uint8_t kinds[GRID_D][GRID_W];           // DRY, BURNING, KEPT bitek
static uint8_t rough[GRID_D][GRID_W];           // Dombosság
enum { DRY = 1, BURNING = 2, KEPT = 4 };        // KEPT: küldetés visz ide, nem kerül rá helyszín
static const int8_t way[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };

static bool in_grid(int cx, int cz) { return (unsigned)cx < GRID_W && (unsigned)cz < GRID_D; }

// --- A rajz tájai ------------------------------------------------------------

static const struct { uint8_t x, z, w, h; } fields[LANDS] = {
    [LAND_GREEN] = { 0, 0, 13, 22 }, [LAND_ASH] = { 13, 0, 15, 22 }, [LAND_SNOW] = { 28, 0, 12, 22 },
    [LAND_NIGHT] = { 0, 22, 14, 18 }, [LAND_LAVA] = { 14, 22, 13, 18 }, [LAND_BLACK] = { 27, 22, 13, 18 },
    [LAND_GOLD] = { 0, 40, 13, 24 }, [LAND_SAND] = { 13, 40, 15, 24 }, [LAND_JUNGLE] = { 28, 40, 12, 24 },
    [LAND_SMOKE] = { 40, 0, 20, 20 }, [LAND_EMBER] = { 40, 20, 20, 21 }, [LAND_DEEP] = { 40, 41, 20, 23 },
    [LAND_ABYSS] = { 60, 0, 20, 64 }, [LAND_HART] = { 11, 20, 4, 4 },
};

static int field_at(int ox, int oz)
{
    for (int i = LANDS - 1; i > LAND_NONE; i--) // A sziget a rajzon Zöldhonba lóg
        if ((unsigned)(ox - fields[i].x) < fields[i].w && (unsigned)(oz - fields[i].z) < fields[i].h)
            return i;
    return LAND_NONE;
}

// A rajz téglalap alakú tája a kerek újra: a sarkai is beleférnek. 1/256 darabban.
static void carry(int land, int ox, int oz, int *x, int *z)
{
    Oval o = shape_oval(land);
    int a = clamp_to((2 * ox - (2 * fields[land].x + fields[land].w) * 256) / fields[land].w, 256);
    int b = clamp_to((2 * oz - (2 * fields[land].z + fields[land].h) * 256) / fields[land].h, 256);
    int ra = fx_sqrt_int(65536 - b * b / 2), rb = fx_sqrt_int(65536 - a * a / 2);
    *x = o.x + (a * ra / 256) * o.w * 7 / 8 / 256;
    *z = o.z + (b * rb / 256) * o.h * 7 / 8 / 256;
}

static GroundId land_soil(int land, char letter)
{
    static const uint8_t flat[LANDS] = { GROUND_GRASS, GROUND_GRASS, GROUND_ASH, GROUND_SNOW, GROUND_MOSS, GROUND_ASH,
        GROUND_SNOW, GROUND_GRASS, GROUND_SAND, GROUND_MOSS, GROUND_MOSS, GROUND_ASH, GROUND_ROCK, GROUND_SAND, GROUND_GRASS };
    return letter == '^' && land != LAND_SNOW && land != LAND_BLACK ? GROUND_ROCK : flat[land];
}

// --- Kézi rajzok helye -------------------------------------------------------

// Egybefüggő kézi rajzok: települések és kapuhelyek. Kétszeres méretben állnak a
// világban, köréjük nyúlik a vadon. Az at a rajzbeli hely, a new az itteni.
typedef struct { int16_t x, z, w, h; uint8_t to_x, to_z; } Block; // to: rögzített új hely darabban, 0: a táj szerint
static const Block drawn[] = {
    { 40, 32, 88, 64, 19, 22 }, // A főváros az öblével és a zátonnyal
    { 144, 352, 56, 40, 0, 0 }, { 32, 352, 40, 40, 0, 0 }, { 200, 416, 40, 32, 0, 0 }, { 152, 216, 32, 32, 0, 0 },
    { 88, 160, 32, 32, 34, 23 }, { 96, 224, 24, 72, 35, 35 }, { 136, 32, 24, 24, 0, 0 }, { 232, 32, 24, 24, 0, 0 }, { 240, 104, 24, 24, 0, 0 },
    { 40, 224, 24, 24, 0, 0 }, { 336, 64, 24, 24, 0, 0 }, { 336, 224, 24, 24, 0, 0 }, { 256, 440, 24, 24, 0, 0 }, { 240, 408, 24, 24, 0, 0 },
    { 232, 216, 16, 16, 0, 0 }, { 440, 24, 16, 16, 0, 0 }, { 440, 192, 16, 16, 0, 0 }, { 120, 424, 16, 16, 0, 0 }, { 72, 400, 16, 16, 0, 0 }, { 176, 456, 16, 16, 0, 0 },
    { 384, 392, 40, 40, 0, 0 }, { 544, 72, 48, 32, 0, 0 },
    { 32, 168, 8, 8, 0, 0 }, { 32, 472, 8, 8, 0, 0 }, { 152, 480, 8, 8, 0, 0 }, { 296, 360, 8, 8, 0, 0 }, { 8, 104, 8, 8, 0, 0 }, { 56, 288, 8, 8, 0, 0 },
    { 176, 288, 8, 8, 0, 0 }, { 272, 264, 8, 8, 0, 0 }, { 24, 424, 8, 8, 0, 0 }, { 128, 472, 8, 8, 0, 0 }, { 280, 472, 8, 8, 0, 0 },
    { 80, 112, 24, 24, 0, 0 }, // Zsebváros
};
#define BLOCK_COUNT ((int)(sizeof(drawn) / sizeof(drawn[0])))
static PlanBlock blocks[BLOCK_COUNT];

const PlanBlock *plan_block(int cx, int cz)
{
    return in_grid(cx, cz) && block_grid[cz][cx] ? &blocks[block_grid[cz][cx] - 1] : NULL;
}

static bool in_block(int ox, int oz)
{
    for (int i = 0; i < BLOCK_COUNT; i++)
        if ((unsigned)(ox * 8 - drawn[i].x) < (unsigned)drawn[i].w && (unsigned)(oz * 8 - drawn[i].z) < (unsigned)drawn[i].h)
            return true;
    return false;
}

// Ahová küldetés visz: ezeknek a rajz szerinti daraboknak mindenképp kell új hely.
static bool wanted(int ox, int oz)
{
    static const uint8_t at[][2] = { { 5, 16 }, { 1, 12 }, { 7, 25 }, { 20, 25 }, { 31, 23 }, { 6, 13 }, { 7, 13 },
        { 1, 15 }, { 20, 12 }, { 8, 2 }, { 5, 14 }, { 5, 15 }, { 5, 17 }, { 5, 18 }, { 8, 16 } };
    for (unsigned i = 0; i < sizeof(at) / sizeof(at[0]); i++)
        if (at[i][0] == ox && at[i][1] == oz)
            return true;
    return false;
}

static bool has_gate(int ox, int oz)
{
    for (int i = 0; i < plan_gate_count; i++)
        if (plan_gates[i].x >> 3 == ox && plan_gates[i].z >> 3 == oz)
            return true;
    return false;
}

static GroundId drawn_ground(int x, int z)
{
    const Piece *piece = drawing_piece(x >> 3, z >> 3);
    char letter = drawing_letter(x, z);
    GroundId off = drawing_ground(letter, piece->ground, false);
    if (off == drawing_ground(letter, piece->ground, true))
        return off;
    // Az úton álló kis tárgyak alatt is út van, nem fűfolt.
    int around = (drawing_letter(x - 1, z) == 'p') + (drawing_letter(x + 1, z) == 'p')
               + (z && drawing_letter(x, z - 1) == 'p') + (drawing_letter(x, z + 1) == 'p');
    return around >= 2 ? GROUND_PATH : off;
}

// A rajz egy darabjának k oldala víz-e, illetve kifut-e rajta út.
static void drawn_side(int ox, int oz, int k, bool *wet, bool *path)
{
    int water = 0;
    *path = false;
    for (int i = 0; i < 8; i++)
    {
        GroundId g = drawn_ground(ox * 8 + (k == 1 ? 7 : k == 3 ? 0 : i), oz * 8 + (k == 2 ? 7 : k == 0 ? 0 : i));
        water += g == GROUND_WATER || g == GROUND_LAVA;
        *path |= g == GROUND_PATH || g == GROUND_BRIDGE;
    }
    *wet = water >= 4;
}

// A legjobb hely egy w x h darabos rajznak: a táján, a szárazon, és ahol a rajza
// vízre néz, ott tenger legyen mellette. Darab sorszáma, vagy -1.
static int fit(int ox, int oz, int w, int h, int land)
{
    int want_x, want_z, best = -1, best_cost = 1 << 30;
    bool wet[4][8], path;
    int seaside = 0;
    for (int k = 0; k < 4; k++)
        for (int i = 0; i < (k & 1 ? h : w); i++)
        {
            drawn_side(ox + (k == 1 ? w - 1 : k == 3 ? 0 : i), oz + (k == 2 ? h - 1 : k == 0 ? 0 : i), k, &wet[k][i], &path);
            seaside += wet[k][i];
        }
    bool islet = seaside == 2 * (w + h);
    carry(land, ox * 256 + w * 128, oz * 256 + h * 128, &want_x, &want_z);
    for (int z = 1; z + h < GRID_D; z++)
        for (int x = 1; x + w < GRID_W; x++)
        {
            int dx = x * 256 + w * 128 - want_x, dz = z * 256 + h * 128 - want_z;
            if (abs(dx) > 24 * 256 || abs(dz) > 24 * 256)
                continue;
            int cost = ((dx >> 4) * (dx >> 4) + (dz >> 4) * (dz >> 4)) / 50;
            for (int b = -1; b <= h && cost < best_cost; b++)
                for (int a = -1; a <= w; a++)
                {
                    int cx = x + a, cz = z + b;
                    bool inside = a >= 0 && b >= 0 && a < w && b < h, dry = kinds[cz][cx] & DRY;
                    if (origin[cz][cx] != NONE || kinds[cz][cx] & KEPT)
                        cost += inside ? 1 << 24 : w > 1 || block_grid[cz][cx] ? 4000 : 60;
                    if (inside)
                        cost += (region[cz][cx] != land ? 900 : 0) + (dry == islet ? 160 : 0);
                    else if ((a < 0 || a >= w) != (b < 0 || b >= h))
                    {
                        bool water = a < 0 ? wet[3][b] : a >= w ? wet[1][b] : b < 0 ? wet[0][a] : wet[2][a];
                        cost += water == dry ? w >= 4 ? 700 : 90 : 0;
                    }
                }
            if (cost < best_cost)
            {
                best_cost = cost;
                best = z * GRID_W + x;
            }
        }
    return best_cost < 1 << 24 ? best : -1;
}

static void put(int ox, int oz, int w, int h, int at)
{
    for (int b = 0; b < h; b++)
        for (int a = 0; a < w; a++)
        {
            int cell = at + b * GRID_W + a, from = (oz + b) * DRAWING_W + ox + a;
            origin[cell / GRID_W][cell % GRID_W] = from;
            region[cell / GRID_W][cell % GRID_W] = field_at(ox, oz); // Az egész rajz egy tájhoz tartozik
            moved[from] = cell;
        }
}

static void settle_drawings(void)
{
    for (int i = 0; i < BLOCK_COUNT; i++)
    {
        const Block *d = &drawn[i];
        int ox = d->x / 8, oz = d->z / 8, w = d->w / 8, h = d->h / 8, land = field_at(ox, oz), at;
        if (land == LAND_DEEP || land == LAND_ABYSS)
            at = moved[oz * DRAWING_W + ox];
        else
            at = d->to_x ? d->to_z * GRID_W + d->to_x : fit(ox, oz, w, h, land);
        if (at < 0)
            continue;
        blocks[i] = (PlanBlock){ at % GRID_W * 8, at / GRID_W * 8, d->w, d->h };
        put(ox, oz, w, h, at);
        for (int b = 0; b < h; b++)
            for (int a = 0; a < w; a++)
                block_grid[at / GRID_W + b][at % GRID_W + a] = i + 1;
    }
    // Az egydarabos helyek: a kapuk és a küldetések helye mind, a többiből tájanként néhány.
    static uint8_t used[LANDS][128];
    memset(used, 0, sizeof(used));
    for (int turn = 0; turn < 2; turn++)
        for (int n = 0; n < DRAWING_D * DRAWING_W; n++)
        {
            // Szórt sorrend, hogy ne mind a táj északi szélére kerüljön.
            int from = turn ? n * 1907 % (DRAWING_D * DRAWING_W) : n, ox = from % DRAWING_W, oz = from / DRAWING_W, land = field_at(ox, oz);
            if (land == LAND_NONE || (land >= LAND_DEEP && land != LAND_HART) || in_block(ox, oz) || moved[from] != NONE)
                continue;
            char letter = drawing_piece(ox, oz)->letter;
            bool special = letter && strchr(oz < 40 ? "CVEtukDGJPSUoN7!/%,_c*q" : "hcoptOCvuV", letter);
            bool must = has_gate(ox, oz) || wanted(ox, oz);
            if (turn ? !special || used[land][(int)letter] >= 3 : !must)
                continue;
            int at = fit(ox, oz, 1, 1, land);
            if (at < 0)
                continue;
            if (special || has_gate(ox, oz))
            {
                put(ox, oz, 1, 1, at);
                site_of[at / GRID_W][at % GRID_W] = PLAN_SITE;
                used[land][(int)letter]++;
            }
            else
            {
                moved[from] = at;
                kinds[at / GRID_W][at % GRID_W] |= KEPT;
            }
        }
}

// --- Lekérdezés --------------------------------------------------------------

static const Piece *sea_piece(int cx, int cz)
{
    int land = in_grid(cx, cz) ? region[cz][cx] : LAND_NONE;
    return drawing_named(land == LAND_SMOKE ? ';' : land == LAND_EMBER ? 'z' : 'l', false);
}

static const Piece *piece_at(int cx, int cz)
{
    if (cz >= GRID_D)
        return drawing_piece(cx, cz);
    if (!in_grid(cx, cz))
        return sea_piece(cx, cz);
    if (origin[cz][cx] != NONE)
        return drawing_piece(origin[cz][cx] % DRAWING_W, origin[cz][cx] / DRAWING_W);
    return wild[cz][cx] ? wild[cz][cx] : sea_piece(cx, cz);
}

char plan_letter(int x, int z)
{
    int cx = x >> 3, cz = z >> 3;
    if (cz >= GRID_D)
        return drawing_letter(x, z);
    if (in_grid(cx, cz) && origin[cz][cx] != NONE)
        return drawing_letter(origin[cz][cx] % DRAWING_W * 8 + (x & 7), origin[cz][cx] / DRAWING_W * 8 + (z & 7));
    return piece_at(cx, cz)->rows[z & 7][x & 7];
}

GroundId plan_ground(int x, int z)
{
    int cx = x >> 3, cz = z >> 3;
    char letter = plan_letter(x, z);
    GroundId base = in_grid(cx, cz) ? soil[cz][cx] : piece_at(cx, cz)->ground, off = drawing_ground(letter, base, false);
    // A szomszédokat csak annál a pár betűnél kell megnézni, amelyiknek számít.
    if (off == drawing_ground(letter, base, true))
        return off;
    int around = (plan_letter(x - 1, z) == 'p') + (plan_letter(x + 1, z) == 'p') + (plan_letter(x, z - 1) == 'p') + (plan_letter(x, z + 1) == 'p');
    return around >= 2 ? GROUND_PATH : off;
}

PropId plan_prop_of(char letter) { return drawing_prop(letter); }
char plan_piece(int cx, int cz) { return piece_at(cx, cz)->letter; }
bool plan_place(int cx, int cz) { return in_grid(cx, cz) && origin[cz][cx] != NONE; }
GroundId plan_base(int cx, int cz) { return in_grid(cx, cz) ? soil[cz][cx] : piece_at(cx, cz)->ground; }
int plan_hills(int cx, int cz) { return in_grid(cx, cz) ? rough[cz][cx] : 0; }
bool plan_deep(int cx, int cz) { return cx >= DEEP_CX && (cz >= DEEP_CZ || cx >= ABYSS_CX); }
bool plan_dry(int cx, int cz) { return in_grid(cx, cz) && kinds[cz][cx] & DRY; }
bool plan_burning(int cx, int cz) { return in_grid(cx, cz) && kinds[cz][cx] & BURNING; }
int plan_pools(int cx, int cz) { return in_grid(cx, cz) ? pools[cz][cx] : 0; }
int plan_site(int cx, int cz) { return in_grid(cx, cz) ? site_of[cz][cx] : 0; }
int plan_trails(int cx, int cz) { return in_grid(cx, cz) ? trails[cz][cx] : 0; }
int plan_roads(int cx, int cz) { return in_grid(cx, cz) ? roads[cz][cx] : 0; }
int plan_rivers(int cx, int cz) { return in_grid(cx, cz) ? rivers[cz][cx] : 0; }
const char *plan_zone_lord(int zone, int *kind, int *min, int *max)
{
    if (zone < 1 || zone > ZONE_COUNT)
        return NULL;
    *kind = zones[zone - 1].kind;
    *min = zones[zone - 1].min;
    *max = zones[zone - 1].max;
    return zones[zone - 1].name;
}

int plan_zone(int cx, int cz) { return in_grid(cx, cz) ? zone_of[cz][cx] : 0; }
int plan_land(int cx, int cz) { return in_grid(cx, cz) ? region[cz][cx] : 0; }

int plan_rise(int cx, int cz)
{
    if (!in_grid(cx, cz))
        return 0;
    const Piece *piece = wild[cz][cx];
    return piece >= sites && piece < sites + SITE_COUNT ? site_rise[piece - sites] : 0;
}

const char *plan_name(int x, int z)
{
    int cx = x >> 3, cz = z >> 3;
    // A szabad vadonnak és az utaknak a résztáj a neve, a helyszínnek a sajátja.
    if (in_grid(cx, cz) && zone_of[cz][cx] && !site_of[cz][cx] && wild[cz][cx])
        return zones[zone_of[cz][cx] - 1].name;
    return piece_at(cx, cz)->name;
}

void plan_old(int x, int z, int *ox, int *oz)
{
    int cx = clamp(x >> 3, 0, GRID_W - 1), cz = clamp(z >> 3, 0, GRID_D - 1);
    int from = origin[cz][cx] != NONE ? origin[cz][cx] : kin[cz][cx];
    *ox = from % DRAWING_W * 8 + (x & 7);
    *oz = from / DRAWING_W * 8 + (z & 7);
}

void plan_new(int ox, int oz, int *x, int *z)
{
    int cx = clamp(ox >> 3, 0, DRAWING_W - 1), cz = clamp(oz >> 3, 0, DRAWING_D - 1), at = moved[cz * DRAWING_W + cx];
    if (at == NONE)
    {
        // A rajz vadonja: a tájon belül arányosan, a legközelebbi szabad szárazon.
        int land = field_at(cx, cz), want_x, want_z, best = 1 << 30;
        at = 0;
        carry(land, ox * 32, oz * 32, &want_x, &want_z);
        for (int b = 0; b < GRID_D; b++)
            for (int a = 0; a < GRID_W; a++)
            {
                int dx = a * 256 + 128 - want_x, dz = b * 256 + 128 - want_z, d = (dx >> 4) * (dx >> 4) + (dz >> 4) * (dz >> 4);
                if (d < best && region[b][a] == land && kinds[b][a] & DRY && origin[b][a] == NONE)
                {
                    best = d;
                    at = b * GRID_W + a;
                }
            }
    }
    *x = at % GRID_W * 8 + (ox & 7);
    *z = at / GRID_W * 8 + (oz & 7);
}

// --- Benépesítés -------------------------------------------------------------

// A résztáj egyik darabja kerül ide.
static void grow_wild(int cx, int cz)
{
    int land = region[cz][cx];
    const char *letters = zones[zone_of[cz][cx] - 1].letters;
    char letter = letters[plan_hash(cx, cz) % strlen(letters)];
    wild[cz][cx] = letter == '^' ? &peak : letter == '~' ? &glade : drawing_named(letter, land >= LAND_GOLD && land <= LAND_JUNGLE);
    soil[cz][cx] = letter == '^' || letter == '~' ? land_soil(land, letter) : wild[cz][cx]->ground;
}

static bool generic(int cx, int cz)
{
    return wild[cz][cx] && !roads[cz][cx] && !rivers[cz][cx] && !site_of[cz][cx] && !(kinds[cz][cx] & KEPT);
}

static bool passable(int cx, int cz)
{
    return in_grid(cx, cz) && wild[cz][cx] && !rivers[cz][cx];
}

// Ösvény a helyszíntől a legközelebbi útig vagy ösvényig.
static bool lay_trail(int cx, int cz)
{
    static uint8_t from[GRID_D][GRID_W];
    static uint16_t queue[1200];
    int head = 0, tail = 0;
    memset(from, 0, sizeof(from));
    from[cz][cx] = 9;
    queue[tail++] = cz * GRID_W + cx;
    while (head < tail)
    {
        int x = queue[head] % GRID_W, z = queue[head] / GRID_W;
        head++;
        if ((x != cx || z != cz) && (roads[z][x] || trails[z][x]))
        {
            while (x != cx || z != cz)
            {
                int k = from[z][x] - 1;
                trails[z][x] |= 1 << ((k + 2) & 3);
                x -= way[k][0];
                z -= way[k][1];
                trails[z][x] |= 1 << k;
            }
            return true;
        }
        for (int k = 0; k < 4 && tail < 1200; k++)
        {
            int a = x + way[k][0], b = z + way[k][1];
            if (!passable(a, b) || from[b][a] || (site_of[b][a] && !roads[b][a]))
                continue;
            from[b][a] = k + 1;
            queue[tail++] = b * GRID_W + a;
        }
    }
    return false;
}


static bool on_road(int cx, int cz) { return in_grid(cx, cz) && roads[cz][cx]; }

// A helyszínnek egy szabad darab kell a résztájban. beside: út mellett legyen.
static bool settle_site(int zone, int site, int beside, int turn)
{
    int best = -1, best_score = -1;
    for (int cz = 0; cz < GRID_D; cz++)
        for (int cx = 0; cx < GRID_W; cx++)
        {
            if (zone_of[cz][cx] != zone + 1 || !generic(cx, cz) || site_of[cz][cx])
                continue;
            int roads = on_road(cx - 1, cz) + on_road(cx + 1, cz) + on_road(cx, cz - 1) + on_road(cx, cz + 1);
            int crowd = 0;
            for (int z = cz - 1; z <= cz + 1; z++)
                for (int x = cx - 1; x <= cx + 1; x++)
                    crowd += (unsigned)x < GRID_W && (unsigned)z < GRID_D && (site_of[z][x] || origin[z][x] != NONE);
            int score = 40 + (roads ? 20 * beside : -10 * beside) - crowd * 12 + (int)(plan_hash(cx * 7 + turn, cz * 13 + zone) % 16);
            if (score > best_score)
            {
                best_score = score;
                best = cz * GRID_W + cx;
            }
        }
    if (best < 0)
        return false;
    wild[best / GRID_W][best % GRID_W] = &sites[site];
    site_of[best / GRID_W][best % GRID_W] = site <= SITE_TRADER ? PLAN_INN : site <= SITE_PALISADE ? PLAN_STRONGHOLD : PLAN_SITE;
    return true;
}


static void lay_roads(void)
{
    static uint8_t cost[GRID_D][GRID_W];
    static RoadNode nodes[ROAD_NODES];
    int count = 0;
    for (int cz = 0; cz < GRID_D; cz++)
        for (int cx = 0; cx < GRID_W; cx++)
            cost[cz][cx] = origin[cz][cx] != NONE ? ROAD_FRAME : !(kinds[cz][cx] & DRY) ? ROAD_SEA
                           : kinds[cz][cx] & KEPT ? 8 : 1 + piece_at(cx, cz)->hills;
    // Hegyekből induló folyók, tájanként egy-kettő.
    for (int land = LAND_GREEN; land <= LAND_JUNGLE; land++)
        for (int turn = 0; turn < (land == LAND_LAVA || land == LAND_SAND ? 1 : 2); turn++)
        {
            int best = -1, best_score = -1;
            for (int cz = 4; cz < GRID_D - 4; cz++)
                for (int cx = 4; cx < GRID_W - 4; cx++)
                {
                    int inland = 0;
                    for (int k = 0; k < 4; k++)
                        for (int d = 1; d <= 4 && kinds[cz + way[k][1] * d][cx + way[k][0] * d] & DRY; d++)
                            inland++;
                    int score = inland * 6 + (int)(plan_hash(cx + 31 * turn, cz) % 40);
                    if (region[cz][cx] == land && wild[cz][cx] && !rivers[cz][cx] && score > best_score)
                    {
                        best_score = score;
                        best = cz * GRID_W + cx;
                    }
                }
            if (best >= 0)
                roads_river(rivers, (const uint8_t (*)[GRID_W])cost, best, land * 10 + turn);
        }
    for (int cz = 0; cz < GRID_D; cz++)
        for (int cx = 0; cx < GRID_W; cx++)
            if (rivers[cz][cx] && kinds[cz][cx] & DRY)
                cost[cz][cx] = ROAD_RIVER | 4;
    // Főút a településekhez, révekhez, táborokhoz. A többi helyhez ösvény megy.
    for (int cz = 1; cz < GRID_D - 1; cz++)
        for (int cx = 1; cx < GRID_W - 1; cx++)
        {
            const PlanBlock *b = plan_block(cx, cz);
            if (origin[cz][cx] == NONE || plan_deep(cx, cz) || count == ROAD_NODES)
                continue;
            if (b ? b->x != cx * 8 || b->z != cz * 8 || b->w == 8 : !strchr("PVCN", piece_at(cx, cz)->letter))
                continue;
            RoadNode *n = &nodes[count];
            n->exits = 0;
            int w = b ? b->w / 8 : 1, h = b ? b->h / 8 : 1;
            for (int z = cz; z < cz + h; z++)
                for (int x = cx; x < cx + w; x++)
                    for (int k = 0; k < 4; k++)
                    {
                        int a = x + way[k][0], c = z + way[k][1];
                        bool wet, path;
                        if (!in_grid(a, c) || cost[c][a] >= ROAD_SEA || n->exits == ROAD_EXITS)
                            continue;
                        drawn_side(origin[z][x] % DRAWING_W, origin[z][x] / DRAWING_W, k, &wet, &path);
                        if (path)
                        {
                            n->cell[n->exits] = z * GRID_W + x;
                            n->way[n->exits++] = k;
                        }
                    }
            count += n->exits > 0;
        }
    roads_build(roads, (const uint8_t (*)[GRID_W])cost, nodes, count);
}

// Miből áll a darab, a rajza alapján. A partot és a tavakat a land modul húzza meg.
static void examine(void)
{
    for (int cz = 0; cz < GRID_D; cz++)
        for (int cx = 0; cx < GRID_W; cx++)
        {
            int wet = 0, lava = 0, land = region[cz][cx];
            for (int k = 0; k < 64; k++)
            {
                GroundId g = plan_ground(cx * 8 + (k & 7), cz * 8 + (k >> 3));
                wet += g == GROUND_WATER || g == GROUND_BRIDGE;
                lava += g == GROUND_LAVA;
            }
            bool drawing = origin[cz][cx] != NONE;
            // A magányos sziget a tengerben marad, bármit szeretne a zaj.
            if (drawing && !plan_deep(cx, cz))
                kinds[cz][cx] = (kinds[cz][cx] & ~DRY) | (wet + lava <= 40 ? DRY : 0);
            kinds[cz][cx] |= lava > wet || land == LAND_EMBER ? BURNING : 0;
            pools[cz][cx] = wild[cz][cx] ? wet + lava : 0;
            rough[cz][cx] = wild[cz][cx] ? wild[cz][cx]->hills : 0;
            // Két résztáj közt hol hegylánc, hol nyílt átjárás van.
            for (int k = 0; k < 4 && wild[cz][cx]; k++)
            {
                int a = cx + way[k][0], b = cz + way[k][1];
                if (!in_grid(a, b) || !wild[b][a] || region[b][a] != land || zone_of[b][a] == zone_of[cz][cx])
                    continue;
                if (plan_hash(zone_of[b][a] * zone_of[cz][cx], zone_of[b][a] + zone_of[cz][cx]) % 100 < 42)
                    rough[cz][cx] = 6;
            }
        }
}

// A vadon darabja a rajz melyik szabad darabjának felel meg: a tájai, a szörnyei és a
// hangulata onnan jönnek.
static void find_kin(void)
{
    static uint8_t open[DRAWING_D][DRAWING_W];
    for (int oz = 0; oz < DRAWING_D; oz++)
        for (int ox = 0; ox < DRAWING_W; ox++)
        {
            char letter = drawing_piece(ox, oz)->letter;
            open[oz][ox] = !drawing_place(ox, oz) && letter != 'l' && letter != ';' && letter != 'z' && !in_block(ox, oz);
        }
    for (int from = 0; from < DRAWING_D * DRAWING_W; from++)
        if (moved[from] != NONE)
            kin[moved[from] / GRID_W][moved[from] % GRID_W] = from;
    for (int cz = 0; cz < GRID_D; cz++)
        for (int cx = 0; cx < GRID_W; cx++)
        {
            int land = region[cz][cx];
            if (kinds[cz][cx] & KEPT)
                continue; // Pontosan a rajz egyik darabja
            kin[cz][cx] = 0;
            if (land == LAND_NONE || origin[cz][cx] != NONE)
                continue;
            Oval o = shape_oval(land);
            int a = clamp_to((cx * 256 + 128 - o.x) * 292 / o.w, 256), b = clamp_to((cz * 256 + 128 - o.z) * 292 / o.h, 256);
            int ox = fields[land].x + (a + 256) * (fields[land].w - 1) / 512, oz = fields[land].z + (b + 256) * (fields[land].h - 1) / 512, best = 1 << 20;
            kin[cz][cx] = oz * DRAWING_W + ox;
            for (int z = oz - 6; z <= oz + 6; z++)
                for (int x = ox - 6; x <= ox + 6; x++)
                {
                    int d = (x - ox) * (x - ox) + (z - oz) * (z - oz);
                    if (d >= best || (unsigned)x >= DRAWING_W || (unsigned)z >= DRAWING_D || field_at(x, z) != land || !open[z][x])
                        continue;
                    best = d;
                    kin[cz][cx] = z * DRAWING_W + x;
                }
        }
}

static void populate(void)
{
    memset(origin, 255, sizeof(origin));
    memset(moved, 255, sizeof(moved));
    for (int cz = 0; cz < GRID_D; cz++)
        for (int cx = 0; cx < GRID_W; cx++)
        {
            if (plan_deep(cx, cz))
            {
                int land = cx >= ABYSS_CX ? LAND_ABYSS : LAND_DEEP, from = cz * DRAWING_W + cx - (DEEP_CX - fields[LAND_DEEP].x);
                region[cz][cx] = land;
                kinds[cz][cx] = DRY;
                origin[cz][cx] = from;
                moved[from] = cz * GRID_W + cx;
                continue;
            }
            Shape s = shape_at(cx * 2048 + 1024, cz * 2048 + 1024);
            region[cz][cx] = s.region;
            kinds[cz][cx] = s.land > 2048 ? DRY : 0;
        }
    settle_drawings();
    static int16_t at_x[ZONE_COUNT], at_z[ZONE_COUNT];
    for (int i = 0; i < ZONE_COUNT; i++)
    {
        int x, z;
        carry(field_at(zones[i].x / 8, zones[i].z / 8), zones[i].x * 32, zones[i].z * 32, &x, &z);
        at_x[i] = x >> 4;
        at_z[i] = z >> 4;
    }
    for (int cz = 0; cz < GRID_D; cz++)
        for (int cx = 0; cx < GRID_W; cx++)
        {
            int best = 1 << 30;
            soil[cz][cx] = origin[cz][cx] != NONE ? piece_at(cx, cz)->ground : land_soil(region[cz][cx], 'n');
            if (plan_deep(cx, cz))
            {
                // A mélyben csak a kapuk környéke kézi rajz, a többi barlang nyúlik.
                site_of[cz][cx] = !plan_block(cx, cz) && has_gate(origin[cz][cx] % DRAWING_W, origin[cz][cx] / DRAWING_W) ? PLAN_SITE : 0;
                continue;
            }
            for (int i = 0; i < ZONE_COUNT; i++)
            {
                int dx = at_x[i] - cx * 16 - 8, dz = at_z[i] - cz * 16 - 8, d = dx * dx + dz * dz;
                if (d >= best || field_at(zones[i].x / 8, zones[i].z / 8) != region[cz][cx])
                    continue;
                best = d;
                zone_of[cz][cx] = i + 1;
            }
            if (origin[cz][cx] == NONE && kinds[cz][cx] & DRY && zone_of[cz][cx])
                grow_wild(cx, cz);
            else if (origin[cz][cx] == NONE)
                kinds[cz][cx] &= ~DRY;
        }
    lay_roads();
    // Résztájanként fogadó, mobtanya, rom és egy csoda. Ahol szűk a hely, az utolsók elmaradnak.
    for (int i = 0; i < ZONE_COUNT; i++)
    {
        static const uint8_t wonders[] = { SITE_GREAT_TREE, SITE_FALLS, SITE_ROCK_ARCH, SITE_LOOKOUT, SITE_CIRCLE,
                                           SITE_COLOSSUS, SITE_TARN };
        settle_site(i, SITE_INN + i % 4, 1, 1);
        settle_site(i, SITE_STRONGHOLD + i % 2, -1, 2);
        settle_site(i, SITE_CHAPEL + i % 4, 0, 3);
        settle_site(i, strchr(zones[i].letters, '^') ? SITE_LOOKOUT : wonders[i * 3 % 7], 0, 4);
        settle_site(i, wonders[(i * 3 + 2) % 7], -1, 5);
    }
    for (int cz = 0; cz < GRID_D; cz++)
        for (int cx = 0; cx < GRID_W; cx++)
        {
            bool fresh = wild[cz][cx] >= sites && wild[cz][cx] < sites + SITE_COUNT;
            if (plan_deep(cx, cz) || roads[cz][cx] || (!fresh && (origin[cz][cx] == NONE || (plan_block(cx, cz) && blocks[block_grid[cz][cx] - 1].w > 8))))
                continue;
            if (!lay_trail(cx, cz) && fresh)
            {
                // Ahová nem vezethet ösvény, ott vadon marad.
                site_of[cz][cx] = 0;
                grow_wild(cx, cz);
            }
        }
    examine();
    find_kin();
}

void plan_init(void)
{
    static bool ready;
    if (ready)
        return;
    ready = true;
    drawing_init();
    populate();
}
