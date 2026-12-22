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

static const Place *place_at(int x, int z)
{
    for (int i = 0; i < PLACE_COUNT; i++)
        if ((unsigned)(x - places[i].x) < (unsigned)places[i].w
            && (unsigned)(z - places[i].z) < (unsigned)places[i].h)
            return &places[i];
    return NULL;
}

static const char *const map_rows[] = {
#define WORLD_ROW(row) row,
#include "world.def"
#undef WORLD_ROW
};

#define PIECE_COUNT ((int)(sizeof(pieces) / sizeof(pieces[0])))
#define MAP_ROWS    ((int)(sizeof(map_rows) / sizeof(map_rows[0])))

// A betöltött darabok gyűrűje. 5x5 kell belőle, a maradék tartalék.
#define CACHE_SIZE 8
#define LOAD_RANGE 2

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
        case 'Q': case 'Z': case 'G': case 'I': case 'N': case 'J':
            return on_path(x, z) ? GROUND_PATH : piece->ground;
        case 'p':
        case 'F':
            return GROUND_PATH;
        case 'w':
            return GROUND_WATER;
        case 'b':
            return GROUND_BRIDGE;
        case 'L':
            return GROUND_LAVA;
        default:
            return piece->ground;
    }
}

PropId world_prop(int x, int z)
{
    const Piece *piece;
    switch (letter_at(x, z, &piece))
    {
        case 'T': return PROP_TREE;
        case 'm': return PROP_MUSHROOM;
        case 'M': return PROP_BIG_MUSHROOM;
        case 'R': return PROP_ROCK;
        case 'H': return PROP_HOUSE;
        case 'K': return PROP_TENT;
        case 'F': return PROP_CAMPFIRE;
        case 'D': return PROP_DUMMY;
        case 'E': return PROP_MINE;
        case 'O': return PROP_BEACON;
        case 'U': return PROP_TABLE;
        case 'S': return PROP_SHELF;
        case 'B': return PROP_HALL;
        case 'X': return PROP_BOAT;
        case 'V': return PROP_TOWER;
        case 'W': return PROP_WALL;
        case 'Q': return PROP_LAMP;
        case 'Z': return PROP_STALL;
        case 'G': return PROP_WELL;
        case 'I': return PROP_PILLAR;
        case 'N': return PROP_BOARD;
        case 'J': return PROP_BARREL;
        case 'C': return PROP_CROP;
        case 'Y': return PROP_FENCE;
        case 'A': return PROP_GRAVE;
        case '*': return PROP_CRYSTAL;
        case 'P': return PROP_PRIVY;
        case '&': return PROP_PIANO;
        default:  return PROP_NONE;
    }
}

const char *world_place_name(int x, int z)
{
    const Piece *piece;
    letter_at(x, z, &piece);
    return piece->name;
}

static bool is_water(int x, int z)
{
    GroundId ground = world_ground(x, z);
    return ground == GROUND_WATER || ground == GROUND_BRIDGE;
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

static int32_t vertex_height(int x, int z)
{
    int water = is_water(x, z) + is_water(x - 1, z) + is_water(x, z - 1)
              + is_water(x - 1, z - 1);
    if (water == 4)
        return FX(-1.2);
    if (water > 0)
        return FX(-0.15);

    int cx = floor_div(x, CHUNK_CELLS), cz = floor_div(z, CHUNK_CELLS);
    int lx = x - cx * CHUNK_CELLS, lz = z - cz * CHUNK_CELLS;
    int north = corner_hills(cx, cz) * (CHUNK_CELLS - lx) + corner_hills(cx + 1, cz) * lx;
    int south = corner_hills(cx, cz + 1) * (CHUNK_CELLS - lx)
              + corner_hills(cx + 1, cz + 1) * lx;
    int hills = north * (CHUNK_CELLS - lz) + south * lz; // 0-192
    return hill_noise(x, z) * hills / 56;
}

static void chunk_load(Chunk *chunk, int cx, int cz)
{
    int x0 = cx * CHUNK_CELLS, z0 = cz * CHUNK_CELLS;

    chunk->cx = cx;
    chunk->cz = cz;
    for (int z = 0; z < CHUNK_CELLS; z++)
    {
        for (int x = 0; x < CHUNK_CELLS; x++)
        {
            chunk->ground[z][x] = world_ground(x0 + x, z0 + z);
            chunk->prop[z][x] = world_prop(x0 + x, z0 + z);
        }
    }
    for (int z = 0; z <= CHUNK_CELLS; z++)
    {
        for (int x = 0; x <= CHUNK_CELLS; x++)
        {
            int32_t h = vertex_height(x0 + x, z0 + z);
            chunk->height[z][x] = h;
            // Északnyugatról süt a nap: a felé forduló lejtő világosabb.
            int32_t slope = vertex_height(x0 + x + 1, z0 + z + 1) - h;
            chunk->shade[z][x] = fx_clamp(25 + slope / 300 + (int)(hash(x0 + x, z0 + z) % 4),
                                          12, 31);
        }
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
    memset(coast,0,sizeof(coast));
    for(int z=0;z<OUTDOOR_DEPTH;z++)
        for(int x=0;x<REGION_WIDTH;x++)
        {
            int a=x/8,b=z/8;
            char c=piece_at(a,b)->letter;
            if(!strchr("nsfrdagh.ceomxSOQKMFWXYZN",c)) continue;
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
    int missing = 0;

    for (int range = 0; range <= LOAD_RANGE; range++)
    {
        for (int dz = -range; dz <= range; dz++)
        {
            for (int dx = -range; dx <= range; dx++)
            {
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

static int32_t prop_radius(PropId prop)
{
    switch (prop)
    {
        case PROP_TREE:         return FX(0.25);
        case PROP_BIG_MUSHROOM: return FX(0.35);
        case PROP_ROCK:         return FX(0.5);
        case PROP_HOUSE:        return FX(1.4);
        case PROP_TENT:         return FX(0.8);
        case PROP_CAMPFIRE:     return FX(0.35);
        case PROP_DUMMY:        return FX(0.3);
        case PROP_MINE:         return FX(1.3);
        case PROP_BEACON:       return FX(0.35);
        case PROP_TABLE:        return FX(0.58);
        case PROP_SHELF:        return FX(0.48);
        case PROP_HALL:         return FX(2.1);
        case PROP_BOAT:         return FX(1.4);
        case PROP_TOWER:        return FX(0.75);
        case PROP_WALL:         return FX(0.5);
        case PROP_LAMP:         return FX(0.12);
        case PROP_STALL:        return FX(0.6);
        case PROP_WELL:         return FX(0.55);
        case PROP_PILLAR:       return FX(0.6);
        case PROP_BOARD:        return FX(0.4);
        case PROP_BARREL:       return FX(0.3);
        case PROP_FENCE:        return FX(0.4);
        case PROP_GRAVE:        return FX(0.3);
        case PROP_CRYSTAL:      return FX(0.35);
        case PROP_PRIVY:        return FX(0.5);
        case PROP_PIANO:        return FX(0.6);
        default:                return 0;
    }
}

void world_push_out(int32_t *x, int32_t *z, int32_t radius)
{
    int cell_x = *x >> 12, cell_z = *z >> 12;
    for (int cz = cell_z - 2; cz <= cell_z + 2; cz++)
    {
        for (int cx = cell_x - 2; cx <= cell_x + 2; cx++)
        {
            int32_t limit = prop_radius(world_prop(cx, cz));
            if (limit == 0)
                continue;
            limit += radius;

            int32_t dx = *x - (cx * FX_ONE + FX_ONE / 2);
            int32_t dz = *z - (cz * FX_ONE + FX_ONE / 2);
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
    *x = fx_clamp(*x, FX_ONE, (world_width() - 1) * FX_ONE);
    if(indoor(*z>>12))
    {
        int cx=inner_x(*x>>12,*z>>12)*FX_ONE,cz=inner_z(*z>>12)*FX_ONE;
        int half=in_hall(*z>>12)?FX(11.35):FX(3.35);
        *x=fx_clamp(*x,cx-half,cx+half);
        *z=fx_clamp(*z,cz-half,cz+half);
    }
    else *z=fx_clamp(*z,FX_ONE,FX(OUTDOOR_DEPTH-1));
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
