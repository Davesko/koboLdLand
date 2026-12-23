#include "world.h"
#include <stdlib.h>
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

#define PIECE(letter, key, name, ground, hills, ...) \
    { letter, name, GROUND_##ground, hills, { __VA_ARGS__ } },
static const Piece pieces[] = {
#include "pieces.def"
};
// A déli földrészek darabjai. Egy betű itt mást jelenthet, mint északon.
static const Piece south_pieces[] = {
#include "south.def"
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
#include "deep.def"
#undef PLACE
#undef PLACE_ROWS

static const Place places[] = {
#define PLACE(x, z, w, h, ground, name, ...) \
    { x, z, w, h, { 'c', name, GROUND_##ground, 0, { "" } }, place_##x##_##z },
#include "places.def"
#include "deep.def"
#undef PLACE
};
#define PLACE_COUNT ((int)(sizeof(places) / sizeof(places[0])))

static const char *const map_rows[] = {
#define WORLD_ROW(row) row,
#include "world.def"
#undef WORLD_ROW
};

#define PIECE_COUNT ((int)(sizeof(pieces) / sizeof(pieces[0])))
#define SOUTH_COUNT ((int)(sizeof(south_pieces) / sizeof(south_pieces[0])))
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
#define LOAD_RANGE 5

static Chunk cache[CACHE_SIZE][CACHE_SIZE];
static const Piece *by_letter[2][128]; // Északon és délen
static int map_columns;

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
        const Piece *piece = by_letter[cz >= FAR_SOUTH / CHUNK_CELLS][map_rows[cz][cx] & 127];
        if (piece)
            return piece;
    }
    return by_letter[0]['l'];
}

static inline __attribute__((always_inline)) int floor_div(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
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
    ['1'] = PROP_CAVE_WALL, ['2'] = PROP_PALM, ['3'] = PROP_CACTUS, ['4'] = PROP_GOLD_TREE,
    ['5'] = PROP_GIANT_TREE, ['6'] = PROP_PYRAMID, ['7'] = PROP_GLOW_SHROOM, ['8'] = PROP_STALAGMITE,
    ['9'] = PROP_CAVE_MOUTH, ['0'] = PROP_TEMPLE, [')'] = PROP_PALACE, ['u'] = PROP_MUD_HOUSE,
    [']'] = PROP_CHEST, ['\''] = PROP_CORAL, ['`'] = PROP_KELP,
    ['['] = PROP_MENHIR, ['{'] = PROP_COLOSSUS, ['}'] = PROP_TRAP_FLOWER,
};

// A betű alatti talaj. A road igaz, ha a mező úton van.
static GroundId letter_ground(char letter, GroundId base, bool road)
{
    switch (letter)
    {
        case 'Q': case 'Z': case 'G': case 'I': case 'N': case 'J': case 'a': case 'k':
        case 'f': case 'n': case 'x': case '%': case 'z': case 't': case 'e':
        case '2': case '3': case '4': case '[':
            return road ? GROUND_PATH : base;
        case 'p': case 'F': case 'g':
            return GROUND_PATH;
        case 'w': case 's':
            return GROUND_WATER;
        case 'b':
            return GROUND_BRIDGE;
        case 'L': case 'l':
            return GROUND_LAVA;
        default:
            return base;
    }
}

// Egy darab vagy egy hely rajzának betűje, hajlítás nélkül.
static char letter_at(int x, int z, const Piece **piece)
{
    const Place *place = place_at(x, z);
    if (place)
    {
        *piece = &place->piece;
        return place->rows[z - place->z][x - place->x];
    }
    int cx = x >> 3, cz = z >> 3;
    *piece = piece_at(cx, cz);
    return (*piece)->rows[z - cz * CHUNK_CELLS][x - cx * CHUNK_CELLS];
}

// Az úton álló kis tárgyak alatt is út van, nem fűfolt.
static bool on_path(int x, int z)
{
    const Piece *piece;
    return (letter_at(x - 1, z, &piece) == 'p') + (letter_at(x + 1, z, &piece) == 'p')
         + (letter_at(x, z - 1, &piece) == 'p') + (letter_at(x, z + 1, &piece) == 'p') >= 2;
}

static GroundId drawn_ground(int x, int z)
{
    const Piece *piece;
    char letter = letter_at(x, z, &piece);
    // A szomszédokat csak annál a pár betűnél kell megnézni, amelyiknek számít.
    GroundId off = letter_ground(letter, piece->ground, false);
    return off == letter_ground(letter, piece->ground, true) || !on_path(x, z) ? off : GROUND_PATH;
}

// --- A kültér hajlítása ------------------------------------------------------
// A darabok négyzetrácsát egy lassú zaj meggörbíti: kanyarognak az utak, a
// patakok és a partok. A települések, a hidak és a kapuk a helyükön maradnak.
// Az eredmény induláskor készül el, mezőnként egy talaj és egy tárgy.

#define BEND_STEP 4
#define ROWS      (OUTDOOR_DEPTH / BEND_STEP + 1)
#define COLUMNS   (REGION_WIDTH / BEND_STEP + 1)
static int16_t bend[ROWS][COLUMNS][2]; // Tizenhatod mező
static uint8_t outdoor_ground[OUTDOOR_DEPTH][REGION_WIDTH];
static uint8_t outdoor_prop[OUTDOOR_DEPTH][REGION_WIDTH];
static bool still[OUTDOOR_DEPTH / CHUNK_CELLS][REGION_WIDTH / CHUNK_CELLS];

// Sima zaj 0 és FX_ONE között, wave mező hosszú hullámokkal. Beépítve a fordító az
// állandó wave osztásait szorzásra cseréli: a DS-en lassú az osztás.
static inline __attribute__((always_inline)) int32_t noise(int x, int z, int wave)
{
    int gx = floor_div(x, wave), gz = floor_div(z, wave);
    int32_t tx = (x - gx * wave) * FX_ONE / wave, tz = (z - gz * wave) * FX_ONE / wave;
    tx = fx_mul(fx_mul(tx, tx), 3 * FX_ONE - 2 * tx);
    tz = fx_mul(fx_mul(tz, tz), 3 * FX_ONE - 2 * tz);

    int32_t a = hash(gx, gz) & 4095, b = hash(gx + 1, gz) & 4095;
    int32_t c = hash(gx, gz + 1) & 4095, d = hash(gx + 1, gz + 1) & 4095;
    int32_t top = a + fx_mul(b - a, tx);
    int32_t bottom = c + fx_mul(d - c, tx);
    return top + fx_mul(bottom - top, tz);
}

// A noise(x + shift, z, 5) egy egész sorra, osztások nélkül. Induláskor mezőnként
// kettő kell belőle, egyenként számolva a DS-en másodpercekig tartana.
#define FINE 5
static void noise_row(int16_t out[REGION_WIDTH], int shift, int z)
{
    int32_t smooth[FINE];
    for (int i = 0; i < FINE; i++)
    {
        int32_t t = i * FX_ONE / FINE;
        smooth[i] = fx_mul(fx_mul(t, t), 3 * FX_ONE - 2 * t);
    }
    int gx = shift / FINE, gz = z / FINE, part = shift % FINE;
    int32_t tz = smooth[z % FINE];
    int32_t a = hash(gx, gz) & 4095, c = hash(gx, gz + 1) & 4095;
    int32_t b = hash(gx + 1, gz) & 4095, d = hash(gx + 1, gz + 1) & 4095;
    for (int x = 0; x < REGION_WIDTH; x++)
    {
        int32_t top = a + fx_mul(b - a, smooth[part]);
        int32_t bottom = c + fx_mul(d - c, smooth[part]);
        out[x] = top + fx_mul(bottom - top, tz);
        if (++part < FINE)
            continue;
        part = 0;
        gx++;
        a = b;
        c = d;
        b = hash(gx + 1, gz) & 4095;
        d = hash(gx + 1, gz + 1) & 4095;
    }
}

static bool is_still(int cx, int cz)
{
    return cx < 0 || cz < 0 || cx >= REGION_WIDTH / CHUNK_CELLS || cz >= OUTDOOR_DEPTH / CHUNK_CELLS
           || still[cz][cx];
}

static void make_bend(void)
{
    for (int cz = 0; cz < OUTDOOR_DEPTH / CHUNK_CELLS; cz++)
        for (int cx = 0; cx < REGION_WIDTH / CHUNK_CELLS; cx++)
            still[cz][cx] = place_grid[cz][cx] || strchr("bBPqE", piece_at(cx, cz)->letter);
    for (int i = 0; i < gate_count; i++)
        if (gates[i].z < OUTDOOR_DEPTH)
            still[gates[i].z / CHUNK_CELLS][gates[i].x / CHUNK_CELLS] = true;
    // A világok széle sem mozdul, különben átlógnának egymásba.
    for (int cz = 0; cz < OUTDOOR_DEPTH / CHUNK_CELLS; cz++)
        still[cz][REALM_X / 8 - 1] = still[cz][REALM_X / 8] = still[cz][ABYSS_X / 8 - 1] = true;
    for (int cx = REALM_X / 8; cx < REGION_WIDTH / CHUNK_CELLS; cx++)
        still[REALM_TWO / 8 - 1][cx] = still[REALM_TWO / 8][cx] = still[REALM_THREE / 8 - 1][cx] = true;

    // Hány rácspontra van a legközelebbi rögzített darab: két menetben, sakktávolsággal.
    static uint8_t away[ROWS][COLUMNS];
    for (int j = 0; j < ROWS; j++)
        for (int i = 0; i < COLUMNS; i++)
        {
            int cx = i / 2, cz = j / 2;
            bool fixed = false;
            for (int z = cz - !(j & 1); z <= cz; z++)
                for (int x = cx - !(i & 1); x <= cx; x++)
                    fixed |= x >= 0 && z >= 0 && x < REGION_WIDTH / 8 && z < OUTDOOR_DEPTH / 8 && still[z][x];
            int d = fixed ? 0 : 99;
            if (i && away[j][i - 1] + 1 < d) d = away[j][i - 1] + 1;
            for (int k = -1; j && k <= 1; k++)
                if (i + k >= 0 && i + k < COLUMNS && away[j - 1][i + k] + 1 < d) d = away[j - 1][i + k] + 1;
            away[j][i] = d;
        }
    for (int j = ROWS - 1; j >= 0; j--)
        for (int i = COLUMNS - 1; i >= 0; i--)
        {
            int d = away[j][i], x = i * BEND_STEP, z = j * BEND_STEP;
            if (i + 1 < COLUMNS && away[j][i + 1] + 1 < d) d = away[j][i + 1] + 1;
            for (int k = -1; j + 1 < ROWS && k <= 1; k++)
                if (i + k >= 0 && i + k < COLUMNS && away[j + 1][i + k] + 1 < d) d = away[j + 1][i + k] + 1;
            away[j][i] = d;
            int slow = d < 7 ? d : 7, fast = d < 4 ? d : 4;
            for (int axis = 0; axis < 2; axis++)
            {
                bend[j][i][axis] = 0;
                if (!d)
                    continue;
                int32_t n = (noise(x + axis * 5003, z + 911, 40) - FX_ONE / 2) * 2 * 11 / 7 * slow;
                n += (noise(x + axis * 3001, z + 211, 16) - FX_ONE / 2) * 2 * 3 / 4 * fast;
                n += (noise(x + axis * 7001 + 77, z, 9) - FX_ONE / 2) * 2 / 6 * fast;
                bend[j][i][axis] = n >> 8;
            }
        }
}

// Honnan veszi a mintát az adott mező.
static void bent(int x, int z, int *from_x, int *from_z)
{
    int i = x / BEND_STEP, j = z / BEND_STEP, a = x % BEND_STEP, b = z % BEND_STEP;
    int *out[2] = { from_x, from_z };
    for (int axis = 0; axis < 2; axis++)
    {
        int sum = (bend[j][i][axis] * (BEND_STEP - a) + bend[j][i + 1][axis] * a) * (BEND_STEP - b)
                + (bend[j + 1][i][axis] * (BEND_STEP - a) + bend[j + 1][i + 1][axis] * a) * b;
        *out[axis] = (axis ? z : x) + ((sum + 128 + 256 * 64) >> 8) - 64;
    }
}

// A tó és a szárazföld határa rojtos.
static bool coast(int x, int z)
{
    static int last_a = -99, last_b, lakes; // Melyik szomszédja tó: nyugat, kelet, észak, dél
    int a = x >> 3, b = z >> 3;
    if (a != last_a || b != last_b)
    {
        last_a = a;
        last_b = b;
        lakes = 0;
        if (strchr(z < FAR_SOUTH ? "nsfrdagh.ceomxSOQKMFWXYZN1267893#$&*=<" : "nfgdhcopsSkrRCjJKtuvVW",
                   piece_at(a, b)->letter))
            lakes = (piece_at(a - 1, b)->letter == 'l') | (piece_at(a + 1, b)->letter == 'l') << 1
                    | (piece_at(a, b - 1)->letter == 'l') << 2 | (piece_at(a, b + 1)->letter == 'l') << 3;
    }
    if (!lakes)
        return false;
    int edge = 1 + hash(x / 3, z / 3) % 3, dx = x & 7, dz = z & 7;
    return (dx < edge && lakes & 1) || (7 - dx < edge && lakes & 2)
           || (dz < edge && lakes & 4) || (7 - dz < edge && lakes & 8);
}

static bool dry(GroundId ground)
{
    return ground != GROUND_WATER && ground != GROUND_BRIDGE && ground != GROUND_LAVA;
}

// A tárgyak nem mintavétellel, hanem egyenként kerülnek át, így egyik sem duplázódik.
static void move_prop(int px, int pz, char letter)
{
    PropId prop = prop_of[letter & 127];
    int x = px, z = pz, sx, sz;
    for (int i = 0; i < 7; i++)
    {
        bent(fx_clamp(x, 0, REGION_WIDTH - 1), fx_clamp(z, 0, OUTDOOR_DEPTH - 1), &sx, &sz);
        x += px - sx;
        z += pz - sz;
    }
    int half = world_prop_half(prop), room = half ? half + 1 : 0;
    if (x < 4 || z < 4 || x >= REGION_WIDTH - 4 || z >= OUTDOOR_DEPTH - 4 || place_grid[z / 8][x / 8])
        return;
    bool on_road = strchr("QNJFgVa", letter) != NULL;
    for (int b = z - room; b <= z + room; b++)
        for (int a = x - room; a <= x + room; a++)
        {
            GroundId ground = outdoor_ground[b][a];
            bool core = a >= x - half && a <= x + half && b >= z - half && b <= z + half;
            if (outdoor_prop[b][a] != PROP_NONE)
                return;
            if (core && letter != 's' && letter != 'l' && (!dry(ground) || (ground == GROUND_PATH && !on_road)))
                return;
        }
    outdoor_prop[z][x] = prop;
}

static void (*loading)(int percent);

void world_loading(void (*show)(int percent))
{
    loading = show;
}

static void bake(void)
{
    static int16_t fine[2][REGION_WIDTH];
    make_bend();
    memset(outdoor_prop, PROP_NONE, sizeof(outdoor_prop));
    for (int z = 0; z < OUTDOOR_DEPTH; z++)
    {
        if (loading && z % 32 == 0)
            loading(z * 100 / OUTDOOR_DEPTH);
        noise_row(fine[0], 1301, z);
        noise_row(fine[1], 0, z + 1709);
        for (int x = 0; x < REGION_WIDTH; x++)
        {
            const Piece *piece;
            if (place_grid[z / 8][x / 8])
            {
                outdoor_ground[z][x] = drawn_ground(x, z);
                outdoor_prop[z][x] = prop_of[letter_at(x, z, &piece) & 127];
                continue;
            }
            int sx, sz;
            bent(x, z, &sx, &sz);
            GroundId ground = coast(sx, sz) ? GROUND_WATER : drawn_ground(sx, sz);
            piece = piece_at(sx >> 3, sz >> 3);
            if (ground == piece->ground && dry(ground))
            {
                // A tájak közti határ foltos, nem egyenes.
                int a = (sx + ((fine[0][x] - FX_ONE / 2) * 9 >> 12)) >> 3;
                int b = (sz + ((fine[1][x] - FX_ONE / 2) * 9 >> 12)) >> 3;
                const Piece *near = piece_at(a, b);
                if (!is_still(a, b) && dry(near->ground) && near->letter != 'l')
                    ground = near->ground;
            }
            outdoor_ground[z][x] = ground;
        }
    }
    for (int cz = 0; cz < OUTDOOR_DEPTH / 8; cz++)
        for (int cx = 0; cx < REGION_WIDTH / 8; cx++)
        {
            if (place_grid[cz][cx])
                continue;
            const Piece *piece = piece_at(cx, cz);
            for (int k = 0; k < 64; k++)
                if (prop_of[piece->rows[k / 8][k % 8] & 127])
                    move_prop(cx * 8 + k % 8, cz * 8 + k / 8, piece->rows[k / 8][k % 8]);
        }
}

GroundId world_ground(int x, int z)
{
    if ((unsigned)x < REGION_WIDTH && (unsigned)z < OUTDOOR_DEPTH)
        return outdoor_ground[z][x];
    return drawn_ground(x, z);
}

PropId world_prop(int x, int z)
{
    if ((unsigned)x < REGION_WIDTH && (unsigned)z < OUTDOOR_DEPTH)
        return outdoor_prop[z][x];
    const Piece *piece;
    return prop_of[letter_at(x, z, &piece) & 127];
}

const char *world_place_name(int x, int z)
{
    const Piece *piece;
    letter_at(x, z, &piece);
    return piece->name;
}

// Négy darab közös sarkának dombossága, 0-12. Település, híd és víz mellett sík.
static int corner_hills(int cx, int cz)
{
    int hills = 0;
    for (int z = cz - 1; z <= cz; z++)
        for (int x = cx - 1; x <= cx; x++)
        {
            const Piece *piece = piece_at(x, z);
            if (is_still(x, z) || piece->letter == 'l')
                return 0;
            hills += piece->hills;
        }
    return hills;
}

// Víz közelében ellaposodik a part. 0-4.
static int shore(int x, int z)
{
    for (int far = 2; far <= 5; far++)
        for (int k = 0; k < 8; k++)
        {
            static const int8_t around[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };
            if (!dry(world_ground(x + around[k][0] * far, z + around[k][1] * far)))
                return far - 2;
        }
    return 4;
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
    int hills = north * (CHUNK_CELLS - lz) + south * lz; // 0-768
    if (!hills)
        return 0;
    x += x0;
    z += z0;
    // Apró buckák és nagy, széles hegyhátak együtt.
    int32_t big = noise(x + 300, z + 900, 26);
    int32_t high = noise(x, z, 7) * 3 / 2 + fx_mul(big, big) * 6;
    return high * hills / 768 * shore(x, z) / 4;
}

// Hegyi ugrópont és lebegő udvarok. Alattuk a felszín is járható.
const SkyIsle sky_isles[SKY_COUNT]={{98,20,7},{106,24,10},{218,18,9},{87,14,9}};

int32_t world_floor(int32_t x,int32_t z,int32_t feet)
{
    int32_t ground=world_height(x,z);
    for(int i=0;i<SKY_COUNT;i++)
    {
        SkyIsle p=sky_isles[i];
        int32_t deck=p.y*FX_ONE;
        if(feet>=deck && ground<deck && abs(x-p.x*FX_ONE)<=FX(3) && abs(z-p.z*FX_ONE)<=FX(3))
            return deck;
    }
    return ground;
}

static int32_t relief(int x,int z,int32_t base)
{
    // A szigetek két fennsíkja között lejtős út vezet a csúcsra.
    if(x>=96 && x<=120 && z>=224 && z<=296)
    {
        int north=z<260?224:264;
        int d=abs(x-108)+abs(z-north-7);
        int h=fx_clamp(13-d,0,9);
        if(h>4) h+=2;
        return h*(north==224?FX(0.38):FX(0.72));
    }
    // Lapos felsőváros, széles rámpa a külső városrészek felé.
    int dx=abs(x-72),dz=abs(z-48);
    int edge=dx>dz?dx:dz;
    if(edge<29)
        return fx_clamp(29-edge,0,13)*FX(0.35);
    static const int peaks[][3]={{81,13,12},{64,13,9},{252,20,13},{262,26,10},{173,25,11}};
    for(unsigned i=0;i<sizeof(peaks)/sizeof(peaks[0]);i++)
    {
        dx=abs(x-peaks[i][0]); dz=abs(z-peaks[i][1]);
        int d=(dx>dz?dx:dz)+(dx+dz)/3;
        if(d<14)
        {
            int32_t crest=(14-d)*peaks[i][2]*FX_ONE/14;
            if(crest>base) base=crest;
        }
    }
    return base;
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
            chunk->bare[z][x] = chunk->prop[z][x] == PROP_CAVE_WALL
                                    ? (world_prop(x0 + x, z0 + z - 1) != PROP_CAVE_WALL)
                                          | (world_prop(x0 + x + 1, z0 + z) != PROP_CAVE_WALL) << 1
                                          | (world_prop(x0 + x, z0 + z + 1) != PROP_CAVE_WALL) << 2
                                          | (world_prop(x0 + x - 1, z0 + z) != PROP_CAVE_WALL) << 3
                                    : 0;
            water += wet[z + 1][x + 1];
        }
    chunk->water = water == 0 ? 0 : water == CHUNK_CELLS * CHUNK_CELLS ? 2 : 1;
    // Vízfelszín a parti mezők fölé is jut, ahol a lejtő metszi: ettől kerek a part.
    for (int z = 0; z < CHUNK_CELLS; z++)
    {
        chunk->wet[z] = 0;
        for (int x = 0; x < CHUNK_CELLS; x++)
        {
            int near = 0;
            for (int k = 0; k < 9; k++)
                near += wet[z + k / 3][x + k % 3];
            chunk->wet[z] |= (near != 0) << x;
        }
    }
    if (!chunk->water)
        for (int z = 0; z < CHUNK_CELLS; z++)
            chunk->water |= chunk->wet[z] != 0;
    // Ahol két szomszéd oldalon ugyanaz a másik talaj, ott átlósan vágja le a sarkot.
    for (int z = 0; z < CHUNK_CELLS; z++)
        for (int x = 0; x < CHUNK_CELLS; x++)
        {
            int own = chunk->ground[z][x], side[4];
            chunk->cut[z][x] = 0;
            if (!dry(own) || indoor(z0))
                continue;
            side[0] = world_ground(x0 + x, z0 + z - 1);
            side[1] = world_ground(x0 + x + 1, z0 + z);
            side[2] = world_ground(x0 + x, z0 + z + 1);
            side[3] = world_ground(x0 + x - 1, z0 + z);
            for (int k = 0; k < 4; k++)
                if (side[k] == side[(k + 1) & 3] && side[k] != own && dry(side[k])
                    && side[(k + 2) & 3] == own && side[(k + 3) & 3] == own)
                    chunk->cut[z][x] = 1 + k + side[k] * 4;
        }
    for (int z = 0; z <= EDGE + 1; z += 2)
        for (int x = 0; x <= EDGE + 1; x += 2)
            high[z][x] = chunk_hills(x, z, x0, z0, corners);
    for (int z = 0; z <= EDGE; z++)
        for (int x = 0; x <= EDGE; x++)
        {
            int around = wet[z][x] + wet[z][x + 1] + wet[z + 1][x] + wet[z + 1][x + 1];
            int a = x & ~1, b = z & ~1, c = (x + 1) & ~1, d = (z + 1) & ~1;
            out[z][x] = around == 4 ? FX(-1.2) : around ? FX(-0.45)
                        : relief(x0+x,z0+z,(high[b][a] + high[b][c] + high[d][a] + high[d][c]) / 4);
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
        by_letter[0][pieces[i].letter & 127] = by_letter[1][pieces[i].letter & 127] = &pieces[i];
    for (int i = 0; i < SOUTH_COUNT; i++)
        by_letter[1][south_pieces[i].letter & 127] = &south_pieces[i];
    map_columns = (int)strlen(map_rows[0]);
    for (int i = 0; i < PLACE_COUNT; i++)
        for (int z = places[i].z; z < places[i].z + places[i].h; z += CHUNK_CELLS)
            for (int x = places[i].x; x < places[i].x + places[i].w; x += CHUNK_CELLS)
                place_grid[z / CHUNK_CELLS][x / CHUNK_CELLS] = i + 1;
    bake();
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
    [PROP_CAVE_WALL] = FX(0.5), [PROP_PALM] = FX(0.2), [PROP_CACTUS] = FX(0.35), [PROP_GOLD_TREE] = FX(0.25),
    [PROP_GIANT_TREE] = FX(1.9), [PROP_PYRAMID] = FX(1), [PROP_GLOW_SHROOM] = FX(0.25), [PROP_STALAGMITE] = FX(0.4),
    [PROP_CAVE_MOUTH] = FX(1), [PROP_TEMPLE] = FX(1), [PROP_PALACE] = FX(1), [PROP_MUD_HOUSE] = FX(1),
    [PROP_MENHIR] = FX(0.4), [PROP_COLOSSUS] = FX(1), [PROP_TRAP_FLOWER] = FX(0.3), [PROP_CHEST] = FX(0.45),
    [PROP_CORAL] = FX(0.25), [PROP_KELP] = FX(0.15),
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
    [PROP_GIANT_TREE] = { 30, 30, true }, [PROP_CAVE_WALL] = { 8, 8, true },
    [PROP_CAVE_MOUTH] = { 24, 14, true }, [PROP_TEMPLE] = { 36, 34, true },
    [PROP_MUD_HOUSE] = { 19, 18, true }, [PROP_COLOSSUS] = { 22, 30, true },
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
        case PROP_HALL: case PROP_TEMPLE: case PROP_GIANT_TREE: return 2;
        case PROP_PYRAMID: return 4;
        case PROP_PALACE: return 3;
        case PROP_CAVE_MOUTH: case PROP_MUD_HOUSE: case PROP_COLOSSUS: return 1;
        default: return radii[prop] >= FX(1.2) ? 1 : 0;
    }
}

bool world_blocks(PropId prop, int dx, int dz)
{
    if (!radii[prop])
        return false;
    // Amibe csak a széle lóg bele, abból a test kicsúszik.
    int32_t slip = FX(0.12);
    int32_t x = (dx < 0 ? -dx : dx) * FX_ONE, z = (dz < 0 ? -dz : dz) * FX_ONE;
    if (walls[prop].w)
        return x < walls[prop].w * 256 - slip && z < walls[prop].d * 256 - slip;
    return fx_length(x, z) < radii[prop] - slip;
}

void world_keep_in(int32_t *x, int32_t *z)
{
    // Se falon, se a másik világba nem lehet átsétálni.
    Area area = area_at(*x >> 12, *z >> 12);
    int32_t edge = indoor(*z >> 12) ? FX(0.65) : FX_ONE;
    *x = fx_clamp(*x, area.x * FX_ONE + edge, (area.x + area.w) * FX_ONE - edge);
    *z = fx_clamp(*z, area.z * FX_ONE + edge, (area.z + area.h) * FX_ONE - edge);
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
    world_keep_in(x, z);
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
