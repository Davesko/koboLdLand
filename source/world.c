#include "world.h"
#include "regions.h"

#include <stddef.h>
#include <string.h>

typedef struct
{
    char letter;
    const char *name;
    uint8_t ground;
    uint8_t hills;
    char rows[CHUNK_CELLS][CHUNK_CELLS + 1];
} Piece;

static const Piece pieces[] = {
#define PIECE(letter, key, name, ground, hills, ...) \
    { letter, name, GROUND_##ground, hills, { __VA_ARGS__ } },
#include "pieces.def"
#undef PIECE
};

// Több darabon átnyúló helyek egyetlen rajzból.
typedef struct
{
    int16_t x, z, w, h;
    Piece piece; // Név, talaj, sík terep. A sorai a rows mutatónál vannak.
    const char *const *rows;
} Place;

#define PLACE(x, z, w, h, ...) PLACE_ROWS(x, z, __VA_ARGS__)
#define PLACE_ROWS(x, z, ground, name, ...) \
    static const char *const place_##x##_##z[] = { __VA_ARGS__ };
#include "places.def"
#undef PLACE
#undef PLACE_ROWS

static const Place places[] = {
#define PLACE(x, z, w, h, ground, name, ...) \
    { x, z, w, h, { 'c', name, GROUND_##ground, 0, { "" } }, place_##x##_##z },
#include "places.def"
#undef PLACE
};
#define PLACE_COUNT ((int)(sizeof(places) / sizeof(places[0])))

static const char *const map_rows[] = {
#define WORLD_ROW(row) row,
#include "world.def"
#undef WORLD_ROW
};

#define PIECE_COUNT ((int)(sizeof(pieces) / sizeof(pieces[0])))
#define MAP_ROWS    ((int)(sizeof(map_rows) / sizeof(map_rows[0])))

// Darabonként a rajta fekvő hely sorszáma + 1. A helyek széle 8-cal osztható.
static uint8_t place_grid[WORLD_END / CHUNK_CELLS][REGION_WIDTH / CHUNK_CELLS];

static const Place *place_at(int x, int z)
{
    if ((unsigned)x >= REGION_WIDTH || (unsigned)z >= WORLD_END)
        return NULL;
    int i = place_grid[z / CHUNK_CELLS][x / CHUNK_CELLS];
    return i ? &places[i - 1] : NULL;
}

// A betöltött darabok gyűrűje: kint 9x9 kell belőle, a maradék tartalék.
#define CACHE_SIZE 16
#define LOAD_RANGE 4

static Chunk cache[CACHE_SIZE][CACHE_SIZE];
static const Piece *by_letter[128];
static int map_columns;
// Mezőnként egy bit, indításkor készül. A part széle nem követi a betöltési rácsot.
static uint8_t coast[OUTDOOR_DEPTH][REGION_WIDTH/8];

static uint32_t hash(int x, int z)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)z * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

// A térképen kívül tó van.
static const Piece *piece_at(int cx, int cz)
{
    const Place *place = place_at(cx * CHUNK_CELLS, cz * CHUNK_CELLS);
    if (place)
        return &place->piece;
    if (cx >= 0 && cz >= 0 && cx < map_columns && cz < MAP_ROWS)
    {
        const Piece *piece = by_letter[map_rows[cz][cx] & 127];
        if (piece)
            return piece;
    }
    return by_letter['l'];
}

static int floor_div(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

static char letter_at(int x, int z, const Piece **piece)
{
    const Place *place = place_at(x, z);
    if (place)
    {
        *piece = &place->piece;
        return place->rows[z - place->z][x - place->x];
    }
    int cx = floor_div(x, CHUNK_CELLS);
    int cz = floor_div(z, CHUNK_CELLS);
    *piece = piece_at(cx, cz);
    if((unsigned)x<REGION_WIDTH && (unsigned)z<OUTDOOR_DEPTH &&
       (coast[z][x/8] & (1u<<(x&7)))) return 'w';
    return (*piece)->rows[z - cz * CHUNK_CELLS][x - cx * CHUNK_CELLS];
}

// Az úton álló kis tárgyak alatt is út van, nem fűfolt.
static bool on_path(int x, int z)
{
    const Piece *piece;
    return (letter_at(x - 1, z, &piece) == 'p') + (letter_at(x + 1, z, &piece) == 'p')
         + (letter_at(x, z - 1, &piece) == 'p') + (letter_at(x, z + 1, &piece) == 'p') >= 2;
}

GroundId world_ground(int x, int z)
{
    const Piece *piece;
    switch (letter_at(x, z, &piece))
    {
        case 'Q': case 'Z': case 'G': case 'I': case 'N': case 'J': case 'a': case 'k':
        case 'f': case 'n': case 'x': case '%': case 'z': case 't': case 'e':
            return on_path(x, z) ? GROUND_PATH : piece->ground;
        case 'p': case 'F': case 'g':
            return GROUND_PATH;
        case 'w': case 's':
            return GROUND_WATER;
        case 'b':
            return GROUND_BRIDGE;
        case 'L': case 'l':
            return GROUND_LAVA;
        default:
            return piece->ground;
    }
}

// A pieces.def és a places.def betűi. Ami nincs itt, az csak talaj.
static const uint8_t prop_of[128] = {
    ['T'] = PROP_TREE, ['m'] = PROP_MUSHROOM, ['M'] = PROP_BIG_MUSHROOM, ['R'] = PROP_ROCK,
    ['H'] = PROP_HOUSE, ['K'] = PROP_TENT, ['F'] = PROP_CAMPFIRE, ['D'] = PROP_DUMMY,
    ['E'] = PROP_MINE, ['O'] = PROP_BEACON, ['U'] = PROP_TABLE, ['S'] = PROP_SHELF,
    ['B'] = PROP_HALL, ['X'] = PROP_BOAT, ['V'] = PROP_TOWER, ['W'] = PROP_WALL,
    ['Q'] = PROP_LAMP, ['Z'] = PROP_STALL, ['G'] = PROP_WELL, ['I'] = PROP_PILLAR,
    ['N'] = PROP_BOARD, ['J'] = PROP_BARREL, ['C'] = PROP_CROP, ['Y'] = PROP_FENCE,
    ['A'] = PROP_GRAVE, ['*'] = PROP_CRYSTAL, ['P'] = PROP_PRIVY, ['&'] = PROP_PIANO,
    ['n'] = PROP_SOLID, ['c'] = PROP_CATHEDRAL, ['g'] = PROP_ARCH, ['k'] = PROP_STATUE,
    ['f'] = PROP_FOUNTAIN, ['h'] = PROP_TALL_HOUSE, ['q'] = PROP_BARREL_HOUSE,
    ['o'] = PROP_BOOT_HOUSE, ['a'] = PROP_AQUEDUCT, ['s'] = PROP_SHIP, ['i'] = PROP_WINDMILL,
    ['j'] = PROP_CRANE, ['t'] = PROP_DEAD_TREE, ['e'] = PROP_EYE_FLOWER, ['r'] = PROP_RIBS,
    ['y'] = PROP_SPIRE, ['v'] = PROP_VENT, ['l'] = PROP_LAVAFALL, ['z'] = PROP_BUTT,
    ['d'] = PROP_DRIFT, ['x'] = PROP_SMOKE_GATE, ['%'] = PROP_EMBER_GATE,
    ['='] = PROP_BAR, ['#'] = PROP_BOOKS, ['!'] = PROP_HEARTH, ['^'] = PROP_CHANDELIER,
    ['@'] = PROP_ALTAR, ['_'] = PROP_PEW, ['|'] = PROP_COLUMN, ['?'] = PROP_ROULETTE,
    ['$'] = PROP_SLOTS, ['~'] = PROP_CURTAIN, [','] = PROP_STOOL, [';'] = PROP_PLANT,
    ['+'] = PROP_ANVIL, ['>'] = PROP_TELESCOPE, ['<'] = PROP_CART, ['/'] = PROP_BED,
    [':'] = PROP_RUG, ['('] = PROP_TUB,
};

PropId world_prop(int x, int z)
{
    const Piece *piece;
    return prop_of[letter_at(x, z, &piece) & 127];
}

const char *world_place_name(int x, int z)
{
    const Piece *piece;
    letter_at(x, z, &piece);
    return piece->name;
}

// Sima zaj 0 és FX_ONE között, 6 mezős hullámokkal.
static int32_t hill_noise(int x, int z)
{
    int gx = floor_div(x, 6), gz = floor_div(z, 6);
    int32_t tx = (x - gx * 6) * FX_ONE / 6, tz = (z - gz * 6) * FX_ONE / 6;
    tx = fx_mul(fx_mul(tx, tx), 3 * FX_ONE - 2 * tx);
    tz = fx_mul(fx_mul(tz, tz), 3 * FX_ONE - 2 * tz);

    int32_t a = hash(gx, gz) & 4095, b = hash(gx + 1, gz) & 4095;
    int32_t c = hash(gx, gz + 1) & 4095, d = hash(gx + 1, gz + 1) & 4095;
    int32_t top = a + fx_mul(b - a, tx);
    int32_t bottom = c + fx_mul(d - c, tx);
    return top + fx_mul(bottom - top, tz);
}

// Két darab között a kisebb dombosság számít, így az utak és a víz síkban marad.
static int corner_hills(int cx, int cz)
{
    int hills = 3;
    for (int z = cz - 1; z <= cz; z++)
        for (int x = cx - 1; x <= cx; x++)
            if (piece_at(x, z)->hills < hills)
                hills = piece_at(x, z)->hills;
    return hills;
}

// A dombok csak minden második sarkon szabadok, köztük egyenes a lejtő. Így a
// távoli, két mező széles lapok széle hézag nélkül illik a közeliekhez.
#define EDGE (CHUNK_CELLS + 1) // Az árnyékhoz egy sarokkal több kell

static int32_t chunk_hills(int x, int z, int x0, int z0, const uint8_t corners[3][3])
{
    int cx = x / CHUNK_CELLS, cz = z / CHUNK_CELLS;
    int lx = x % CHUNK_CELLS, lz = z % CHUNK_CELLS;
    int cx1 = cx < 2 ? cx + 1 : 2, cz1 = cz < 2 ? cz + 1 : 2;
    int north = corners[cz][cx] * (CHUNK_CELLS - lx) + corners[cz][cx1] * lx;
    int south = corners[cz1][cx] * (CHUNK_CELLS - lx) + corners[cz1][cx1] * lx;
    int hills = north * (CHUNK_CELLS - lz) + south * lz; // 0-192
    return hills ? hill_noise(x0 + x, z0 + z) * hills / 56 : 0;
}

static void chunk_load(Chunk *chunk, int cx, int cz)
{
    int x0 = cx * CHUNK_CELLS, z0 = cz * CHUNK_CELLS;
    bool wet[EDGE + 2][EDGE + 2];
    int32_t high[EDGE + 2][EDGE + 2], out[EDGE + 1][EDGE + 1];
    uint8_t corners[3][3];
    int water = 0;

    chunk->cx = cx;
    chunk->cz = cz;
    for (int z = 0; z < 3; z++)
        for (int x = 0; x < 3; x++)
            corners[z][x] = corner_hills(cx + x, cz + z);
    for (int z = -1; z <= EDGE; z++)
        for (int x = -1; x <= EDGE; x++)
        {
            GroundId ground = world_ground(x0 + x, z0 + z);
            wet[z + 1][x + 1] = ground == GROUND_WATER || ground == GROUND_BRIDGE;
            if ((unsigned)x >= CHUNK_CELLS || (unsigned)z >= CHUNK_CELLS)
                continue;
            chunk->ground[z][x] = ground;
            chunk->prop[z][x] = world_prop(x0 + x, z0 + z);
            water += wet[z + 1][x + 1];
        }
    chunk->water = water == 0 ? 0 : water == CHUNK_CELLS * CHUNK_CELLS ? 2 : 1;
    for (int z = 0; z <= EDGE + 1; z += 2)
        for (int x = 0; x <= EDGE + 1; x += 2)
            high[z][x] = chunk_hills(x, z, x0, z0, corners);
    for (int z = 0; z <= EDGE; z++)
        for (int x = 0; x <= EDGE; x++)
        {
            int around = wet[z][x] + wet[z][x + 1] + wet[z + 1][x] + wet[z + 1][x + 1];
            int a = x & ~1, b = z & ~1, c = (x + 1) & ~1, d = (z + 1) & ~1;
            out[z][x] = around == 4 ? FX(-1.2) : around ? FX(-0.15)
                        : (high[b][a] + high[b][c] + high[d][a] + high[d][c]) / 4;
        }
    for (int z = 0; z <= CHUNK_CELLS; z++)
        for (int x = 0; x <= CHUNK_CELLS; x++)
        {
            chunk->height[z][x] = out[z][x];
            // Északnyugatról süt a nap: a felé forduló lejtő világosabb.
            int32_t slope = out[z + 1][x + 1] - out[z][x];
            chunk->shade[z][x] = fx_clamp(25 + slope / 300 + (int)(hash(x0 + x, z0 + z) % 4),
                                          12, 31);
        }
    chunk->loaded = true;
}

static Chunk *cache_slot(int cx, int cz)
{
    return &cache[cz & (CACHE_SIZE - 1)][cx & (CACHE_SIZE - 1)];
}

const Chunk *world_chunk(int cx, int cz)
{
    const Chunk *chunk = cache_slot(cx, cz);
    return chunk->loaded && chunk->cx == cx && chunk->cz == cz ? chunk : NULL;
}

void world_init(void)
{
    memset(cache, 0, sizeof(cache));
    for (int i = 0; i < PIECE_COUNT; i++)
        by_letter[pieces[i].letter & 127] = &pieces[i];
    map_columns = (int)strlen(map_rows[0]);
    for (int i = 0; i < PLACE_COUNT; i++)
        for (int z = places[i].z; z < places[i].z + places[i].h; z += CHUNK_CELLS)
            for (int x = places[i].x; x < places[i].x + places[i].w; x += CHUNK_CELLS)
                place_grid[z / CHUNK_CELLS][x / CHUNK_CELLS] = i + 1;
    memset(coast,0,sizeof(coast));
    for(int z=0;z<OUTDOOR_DEPTH;z++)
        for(int x=0;x<REGION_WIDTH;x++)
        {
            int a=x/8,b=z/8;
            char c=piece_at(a,b)->letter;
            if(!strchr("nsfrdagh.ceomxSOQKMFWXYZN1267893#$&*=<",c)) continue;
            int edge=1+(hash(x/3,z/3)%3);
            int dx=x%8, dz=z%8;
            if((dx<edge && piece_at(a-1,b)->letter=='l') ||
               (7-dx<edge && piece_at(a+1,b)->letter=='l') ||
               (dz<edge && piece_at(a,b-1)->letter=='l') ||
               (7-dz<edge && piece_at(a,b+1)->letter=='l'))
                coast[z][a]|=1u<<dx;
        }
}

void world_start(int32_t *x, int32_t *z)
{
    // Alsókorty főtere, szemben a Lángoszloppal.
    *x = FX(68);
    *z = FX(48);
}

int world_width(void)
{
    return map_columns * CHUNK_CELLS;
}

int world_depth(void)
{
    return MAP_ROWS * CHUNK_CELLS;
}

int world_stream(int32_t x, int32_t z, int budget)
{
    int cx = (x >> 12) >> 3, cz = (z >> 12) >> 3;
    int missing = 0, reach = indoor(z >> 12) ? 2 : LOAD_RANGE; // Szobából nem látni tovább

    for (int range = 0; range <= reach; range++)
    {
        for (int dz = -range; dz <= range; dz++)
        {
            for (int dx = -range; dx <= range; dx++)
            {
                if (dz > -range && dz < range && dx > -range && dx < range)
                    continue; // A belső gyűrűk már megvannak
                if (world_chunk(cx + dx, cz + dz))
                    continue;
                if (budget > 0)
                {
                    chunk_load(cache_slot(cx + dx, cz + dz), cx + dx, cz + dz);
                    budget--;
                }
                else
                    missing++;
            }
        }
    }
    return missing;
}

int32_t world_height(int32_t x, int32_t z)
{
    int cell_x = x >> 12, cell_z = z >> 12;
    if (world_ground(cell_x, cell_z) == GROUND_BRIDGE)
        return FX(0.12);

    const Chunk *chunk = world_chunk(cell_x >> 3, cell_z >> 3);
    if (!chunk)
        return 0;

    int lx = cell_x & 7, lz = cell_z & 7;
    int32_t tx = x & 4095, tz = z & 4095;
    int32_t a = chunk->height[lz][lx], b = chunk->height[lz][lx + 1];
    int32_t c = chunk->height[lz + 1][lx], d = chunk->height[lz + 1][lx + 1];
    int32_t north = a + fx_mul(b - a, tx);
    int32_t south = c + fx_mul(d - c, tx);
    return north + fx_mul(south - north, tz);
}

static const int16_t radii[PROP_COUNT] = {
    [PROP_TREE] = FX(0.25), [PROP_BIG_MUSHROOM] = FX(0.35), [PROP_ROCK] = FX(0.5),
    [PROP_HOUSE] = FX(1.4), [PROP_TENT] = FX(0.8), [PROP_CAMPFIRE] = FX(0.35),
    [PROP_DUMMY] = FX(0.3), [PROP_MINE] = FX(1.3), [PROP_BEACON] = FX(0.35),
    [PROP_TABLE] = FX(0.58), [PROP_SHELF] = FX(0.48), [PROP_HALL] = FX(2.1),
    [PROP_BOAT] = FX(1.4), [PROP_TOWER] = FX(0.75), [PROP_WALL] = FX(0.5),
    [PROP_LAMP] = FX(0.12), [PROP_STALL] = FX(0.6), [PROP_WELL] = FX(0.55),
    [PROP_PILLAR] = FX(0.6), [PROP_BOARD] = FX(0.4), [PROP_BARREL] = FX(0.3),
    [PROP_FENCE] = FX(0.4), [PROP_GRAVE] = FX(0.3), [PROP_CRYSTAL] = FX(0.35),
    [PROP_PRIVY] = FX(0.5), [PROP_PIANO] = FX(0.6),
    [PROP_SOLID] = FX(0.6), [PROP_CATHEDRAL] = FX(2.2), [PROP_STATUE] = FX(0.9),
    [PROP_FOUNTAIN] = FX(1.3), [PROP_TALL_HOUSE] = FX(1.4), [PROP_BARREL_HOUSE] = FX(1.3),
    [PROP_BOOT_HOUSE] = FX(1.3), [PROP_AQUEDUCT] = FX(0.4), [PROP_SHIP] = FX(1.7),
    [PROP_WINDMILL] = FX(0.9), [PROP_CRANE] = FX(0.6), [PROP_DEAD_TREE] = FX(0.25),
    [PROP_RIBS] = FX(0.3), [PROP_SPIRE] = FX(0.55), [PROP_VENT] = FX(0.45),
    [PROP_LAVAFALL] = FX(0.6), [PROP_BUTT] = FX(0.5), [PROP_SMOKE_GATE] = FX(0.4),
    [PROP_EMBER_GATE] = FX(0.4), [PROP_BAR] = FX(0.5), [PROP_BOOKS] = FX(0.5),
    [PROP_HEARTH] = FX(0.7), [PROP_ALTAR] = FX(0.9), [PROP_PEW] = FX(0.4),
    [PROP_COLUMN] = FX(0.4), [PROP_ROULETTE] = FX(0.8), [PROP_SLOTS] = FX(0.45),
    [PROP_CURTAIN] = FX(0.4), [PROP_STOOL] = FX(0.2), [PROP_PLANT] = FX(0.3),
    [PROP_ANVIL] = FX(0.45), [PROP_TELESCOPE] = FX(1.0), [PROP_CART] = FX(0.55),
    [PROP_BED] = FX(0.6), [PROP_TUB] = FX(0.7),
};

// Aminek egyenes fala van: fél szélesség és fél mélység, tizenhatod mezőben.
// A tall elemek a kamera elől is takarnak.
static const struct { uint8_t w, d; bool tall; } walls[PROP_COUNT] = {
    [PROP_HOUSE] = { 19, 17, true }, [PROP_HALL] = { 36, 32, true }, [PROP_BOAT] = { 21, 13, true },
    [PROP_TALL_HOUSE] = { 20, 19, true }, [PROP_BARREL_HOUSE] = { 19, 19, true },
    [PROP_BOOT_HOUSE] = { 16, 23, true }, [PROP_TOWER] = { 13, 13, true }, [PROP_WALL] = { 8, 8, true },
    [PROP_MINE] = { 25, 21, true }, [PROP_SOLID] = { 9, 9, true }, [PROP_WINDMILL] = { 14, 14, true },
    [PROP_BAR] = { 8, 6, false }, [PROP_BOOKS] = { 8, 6, true }, [PROP_CURTAIN] = { 8, 4, true },
    [PROP_STALL] = { 10, 6, false }, [PROP_TENT] = { 12, 12, false },
};

int32_t world_clear_view(int32_t x, int32_t z, int32_t dir_x, int32_t dir_z, int32_t length)
{
    int mid_x = (x + fx_mul(dir_x, length / 2)) >> 12, mid_z = (z + fx_mul(dir_z, length / 2)) >> 12;
    int32_t margin = FX(0.35);
    for (int cz = mid_z - 4; cz <= mid_z + 4; cz++)
        for (int cx = mid_x - 4; cx <= mid_x + 4; cx++)
        {
            PropId prop = world_prop(cx, cz);
            if (!walls[prop].tall)
                continue;
            // A sugár és a kibővített téglalap metszete tengelyenként.
            int32_t from = 0, to = length;
            const int32_t start[2] = { cx * FX_ONE + FX_ONE / 2 - x, cz * FX_ONE + FX_ONE / 2 - z };
            const int32_t dir[2] = { dir_x, dir_z };
            const int32_t half[2] = { walls[prop].w * 256 + margin, walls[prop].d * 256 + margin };
            for (int i = 0; i < 2; i++)
            {
                if (dir[i] > -40 && dir[i] < 40)
                {
                    if (start[i] > half[i] || start[i] < -half[i])
                        to = -1;
                    continue;
                }
                int32_t a = (start[i] - half[i]) * FX_ONE / dir[i], b = (start[i] + half[i]) * FX_ONE / dir[i];
                if (a > b)
                {
                    int32_t swap = a;
                    a = b;
                    b = swap;
                }
                from = a > from ? a : from;
                to = b < to ? b : to;
            }
            if (from < to)
                length = from;
        }
    return length;
}

bool world_tall(PropId prop)
{
    return walls[prop].tall;
}

int world_prop_half(PropId prop)
{
    switch (prop)
    {
        case PROP_CATHEDRAL: return 4;
        case PROP_HALL: return 2;
        default: return radii[prop] >= FX(1.2) ? 1 : 0;
    }
}

void world_push_out(int32_t *x, int32_t *z, int32_t radius)
{
    int cell_x = *x >> 12, cell_z = *z >> 12;
    for (int cz = cell_z - 2; cz <= cell_z + 2; cz++)
    {
        for (int cx = cell_x - 2; cx <= cell_x + 2; cx++)
        {
            PropId prop = world_prop(cx, cz);
            int32_t limit = radii[prop];
            if (limit == 0)
                continue;
            limit += radius;

            int32_t dx = *x - (cx * FX_ONE + FX_ONE / 2);
            int32_t dz = *z - (cz * FX_ONE + FX_ONE / 2);
            if (walls[prop].w)
            {
                int32_t in_x = walls[prop].w * 256 + radius - (dx < 0 ? -dx : dx);
                int32_t in_z = walls[prop].d * 256 + radius - (dz < 0 ? -dz : dz);
                if (in_x > 0 && in_z > 0)
                {
                    if (in_x < in_z)
                        *x += dx < 0 ? -in_x : in_x;
                    else
                        *z += dz < 0 ? -in_z : in_z;
                }
                continue;
            }
            int32_t distance = fx_length(dx, dz);
            if (distance >= limit)
                continue;
            if (distance == 0)
            {
                *z += limit;
                continue;
            }
            *x += dx * (limit - distance) / distance;
            *z += dz * (limit - distance) / distance;
        }
    }
    // Se falon, se a másik világba nem lehet átsétálni.
    Area area = area_at(*x >> 12, *z >> 12);
    int32_t edge = indoor(*z >> 12) ? FX(0.65) : FX_ONE;
    *x = fx_clamp(*x, area.x * FX_ONE + edge, (area.x + area.w) * FX_ONE - edge);
    *z = fx_clamp(*z, area.z * FX_ONE + edge, (area.z + area.h) * FX_ONE - edge);
}

bool world_find_target(int32_t x, int32_t z, int32_t range, int32_t *tx, int32_t *tz)
{
    int cells = range >> 12;
    int32_t best = range;
    bool found = false;

    for (int cz = (z >> 12) - cells; cz <= (z >> 12) + cells; cz++)
    {
        for (int cx = (x >> 12) - cells; cx <= (x >> 12) + cells; cx++)
        {
            if (world_prop(cx, cz) != PROP_DUMMY)
                continue;
            int32_t px = cx * FX_ONE + FX_ONE / 2, pz = cz * FX_ONE + FX_ONE / 2;
            int32_t distance = fx_length(px - x, pz - z);
            if (distance < best)
            {
                best = distance;
                *tx = px;
                *tz = pz;
                found = true;
            }
        }
    }
    return found;
}
