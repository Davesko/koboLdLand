#include "plan.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "regions.h"
#include "roads.h"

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
// --- A nagy vadon ------------------------------------------------------------
// A régi térkép minden szabad darabja egy résztájé, és onnan kap új rajzot. A
// résztájakba új helyszínek kerülnek, hozzájuk ösvény vezet az úttól.
typedef struct { int16_t x, z; const char *name, *letters; } Zone;
static const Zone zones[] = {
#define ZONE(x, z, name, letters) { x, z, name, letters },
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
static const Piece *wild[GRID_D][GRID_W]; // NULL: az eredeti térképé
static uint8_t zone_of[GRID_D][GRID_W];   // 1-től, 0: nincs
static uint8_t site_of[GRID_D][GRID_W];   // PLAN_
static uint8_t trails[GRID_D][GRID_W];    // Merre megy ösvény: É, K, D, Ny bit
static uint8_t roads[GRID_D][GRID_W];     // A főutak, ugyanígy
static uint8_t soil[GRID_D][GRID_W];      // A darab alaptalaja
static uint8_t pools[GRID_D][GRID_W];     // Folyékony mezői
static uint8_t kinds[GRID_D][GRID_W];     // DRY, RIVER, BURNING bitek
static uint8_t rough[GRID_D][GRID_W];     // Dombosság
enum { DRY = 1, RIVER = 2, BURNING = 4 };

static uint8_t place_grid[PLAN_END / CHUNK_CELLS][PLAN_WIDTH / CHUNK_CELLS];

static const Place *place_at(int x, int z)
{
    if ((unsigned)x >= PLAN_WIDTH || (unsigned)z >= PLAN_END)
        return NULL;
    int i = place_grid[z / CHUNK_CELLS][x / CHUNK_CELLS];
    return i ? &places[i - 1] : NULL;
}

static const Piece *by_letter[2][128]; // Északon és délen
static int map_columns;

// A térképen kívül tó van.
static const Piece *piece_at(int cx, int cz)
{
    const Place *place = place_at(cx * CHUNK_CELLS, cz * CHUNK_CELLS);
    if (place)
        return &place->piece;
    if ((unsigned)cx < GRID_W && (unsigned)cz < GRID_D && wild[cz][cx])
        return wild[cz][cx];
    if (cx >= 0 && cz >= 0 && cx < map_columns && cz < MAP_ROWS)
    {
        const Piece *piece = by_letter[cz >= PLAN_FAR_SOUTH / CHUNK_CELLS][map_rows[cz][cx] & 127];
        if (piece)
            return piece;
    }
    return by_letter[0]['l'];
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
    [':'] = PROP_RUG, ['"'] = PROP_WATERFALL, ['\\'] = PROP_ROCK_ARCH, ['('] = PROP_TUB,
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
        case '>': case 'i': case 'f': case 'n': case 'x': case '%': case 'z': case 't': case 'e':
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

GroundId plan_ground(int x, int z)
{
    const Piece *piece;
    char letter = letter_at(x, z, &piece);
    // A szomszédokat csak annál a pár betűnél kell megnézni, amelyiknek számít.
    GroundId base = z < PLAN_DEPTH && (unsigned)x < PLAN_WIDTH && z >= 0 ? soil[z >> 3][x >> 3] : piece->ground;
    GroundId off = letter_ground(letter, base, false);
    return off == letter_ground(letter, base, true) || !on_path(x, z) ? off : GROUND_PATH;
}

static bool in_grid(int cx, int cz);

// Egybefüggő kézi rajzok: települések és kapuhelyek. Kétszeres méretben állnak a
// világban, köréjük nyúlik a vadon.
static const PlanBlock blocks[] = {
    { 40, 32, 64, 64 }, { 136, 32, 24, 24 }, { 232, 32, 24, 24 }, { 240, 104, 24, 24 }, { 88, 160, 32, 32 },
    { 40, 224, 24, 24 }, { 152, 216, 32, 32 }, { 232, 216, 16, 16 }, { 96, 224, 24, 72 }, { 336, 64, 24, 24 },
    { 440, 24, 16, 16 }, { 336, 224, 24, 24 }, { 440, 192, 16, 16 }, { 32, 352, 40, 40 }, { 144, 352, 56, 40 },
    { 200, 408, 64, 40 }, { 256, 440, 24, 24 }, { 120, 424, 16, 16 }, { 72, 400, 16, 16 }, { 176, 456, 16, 16 },
    { 384, 392, 40, 40 }, { 544, 72, 48, 32 },
    { 32, 168, 8, 8 }, { 32, 472, 8, 8 }, { 152, 480, 8, 8 }, { 296, 360, 8, 8 }, { 8, 104, 8, 8 }, { 56, 288, 8, 8 },
    { 176, 288, 8, 8 }, { 272, 264, 8, 8 }, { 24, 424, 8, 8 }, { 128, 472, 8, 8 }, { 280, 472, 8, 8 },
};
#define BLOCK_COUNT ((int)(sizeof(blocks) / sizeof(blocks[0])))
static uint8_t block_grid[GRID_D][GRID_W];

const PlanBlock *plan_block(int cx, int cz)
{
    static bool ready;
    if (!ready)
        for (int i = 0; i < BLOCK_COUNT; i++)
            for (int z = blocks[i].z / 8; z < (blocks[i].z + blocks[i].h) / 8; z++)
                for (int x = blocks[i].x / 8; x < (blocks[i].x + blocks[i].w) / 8; x++)
                    block_grid[z][x] = i + 1;
    ready = true;
    return in_grid(cx, cz) && block_grid[cz][cx] ? &blocks[block_grid[cz][cx] - 1] : NULL;
}

// Ahová küldetés visz, oda nem kerül új helyszín.
static bool plan_wanted(int cx, int cz)
{
    static const uint8_t at[][2] = { { 6, 6 }, { 6, 5 }, { 5, 16 }, { 1, 12 }, { 13, 5 }, { 21, 6 }, { 32, 6 }, { 7, 25 },
        { 20, 25 }, { 31, 23 }, { 6, 13 }, { 7, 13 }, { 45, 9 }, { 45, 29 }, { 13, 22 }, { 13, 30 }, { 13, 35 }, { 1, 15 },
        { 20, 12 }, { 8, 2 }, { 6, 7 }, { 5, 14 }, { 5, 15 }, { 5, 17 }, { 5, 18 }, { 8, 16 } };
    for (unsigned i = 0; i < sizeof(at) / sizeof(at[0]); i++)
        if (at[i][0] == cx && at[i][1] == cz)
            return true;
    return false;
}

// --- Benépesítés -------------------------------------------------------------

// Melyik földrészé a darab. Egy résztáj nem nyúlik át a szomszéd földrészre.
static int land_of(int cx, int cz)
{
    if (cx >= 40)
        return cx >= 60 ? 13 : cz < 20 ? 10 : cz < 41 ? 11 : 12;
    if (cz >= 40)
        return cx < 13 ? 7 : cx < 28 ? 8 : 9;
    if (cz >= 22)
        return cx < 14 ? 4 : cx < 27 ? 5 : 6;
    return cx < 13 ? 1 : cx < 28 ? 2 : 3;
}

static GroundId land_soil(int land, char letter)
{
    static const uint8_t flat[14] = { GROUND_GRASS, GROUND_GRASS, GROUND_ASH, GROUND_SNOW, GROUND_MOSS, GROUND_ASH,
        GROUND_SNOW, GROUND_GRASS, GROUND_SAND, GROUND_MOSS, GROUND_MOSS, GROUND_ASH, GROUND_ROCK, GROUND_SAND };
    return letter == '^' && land != 3 && land != 6 ? GROUND_ROCK : flat[land];
}

static char map_letter(int cx, int cz)
{
    return cx >= 0 && cz >= 0 && cx < map_columns && cz < MAP_ROWS ? map_rows[cz][cx] : 'l';
}

static bool sea(int cx, int cz);

// Szabad vadon, amit a résztáj átrajzolhat.
static bool generic(int cx, int cz)
{
    if (wild[cz][cx] && !roads[cz][cx] && !sea(cx, cz) && wild[cz][cx]->letter != 'w')
        return !site_of[cz][cx];
    if (wild[cz][cx])
        return false;
    return !place_grid[cz][cx] && !(cx >= 40 && cz >= 41) && cx < 60
           && strchr(cz < 40 ? ".fgrFasdhOK1268#$&=()}HLR" : "fgdsSkrRjJK", map_letter(cx, cz));
}

static bool has_gate(int cx, int cz)
{
    for (int i = 0; i < plan_gate_count; i++)
        if (plan_gates[i].x >> 3 == cx && plan_gates[i].z >> 3 == cz)
            return true;
    return false;
}

static bool roadlike(int cx, int cz)
{
    return (unsigned)cx < GRID_W && (unsigned)cz < GRID_D && !place_grid[cz][cx] && roads[cz][cx];
}

static bool sea(int cx, int cz)
{
    if ((unsigned)cx >= GRID_W || (unsigned)cz >= GRID_D)
        return true;
    return !place_grid[cz][cx] && strchr("l;z", piece_at(cx, cz)->letter ? piece_at(cx, cz)->letter : '.');
}

static bool paved(int x, int z)
{
    GroundId g = plan_ground(x, z);
    return g == GROUND_PATH || g == GROUND_BRIDGE;
}

// A résztáj egyik darabja kerül ide.
static void grow_wild(int cx, int cz)
{
    int land = land_of(cx, cz);
    const char *letters = zones[zone_of[cz][cx] - 1].letters;
    char letter = letters[plan_hash(cx, cz) % strlen(letters)];
    wild[cz][cx] = letter == '^' ? &peak : letter == '~' ? &glade : by_letter[cz >= 40][letter & 127];
    soil[cz][cx] = letter == '^' || letter == '~' ? land_soil(land, letter) : wild[cz][cx]->ground;
}

// A rajz útjaiból csak az összeköttetés marad, az utak helyén vadon nő.
static void lay_roads(void)
{
    static uint8_t cost[GRID_D][GRID_W];
    static const int8_t way[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
    memset(roads, 0, sizeof(roads));
    for (int cz = 0; cz < GRID_D; cz++)
        for (int cx = 0; cx < GRID_W; cx++)
        {
            const PlanBlock *block = plan_block(cx, cz);
            char letter = piece_at(cx, cz)->letter;
            bool deep = plan_deep(cx, cz), river = letter && !place_grid[cz][cx] && strchr("wb", letter) && cz < 40;
            for (int k = 0; k < 4 && !deep; k++)
            {
                int a = cx + way[k][0], b = cz + way[k][1];
                if (a < 0 || b < 0 || a >= GRID_W || b >= GRID_D || plan_deep(a, b) || (block && block == plan_block(a, b)))
                    continue;
                for (int i = 0; i < 8; i++)
                {
                    int x = cx * 8 + (k == 1 ? 7 : k == 3 ? 0 : i), z = cz * 8 + (k == 2 ? 7 : k == 0 ? 0 : i);
                    if (paved(x, z) && paved(x + way[k][0], z + way[k][1]))
                        roads[cz][cx] |= 1 << k;
                }
            }
            int wet = 0;
            for (int i = 0; i < 64; i++)
                wet += plan_ground(cx * 8 + (i & 7), cz * 8 + (i >> 3)) == GROUND_WATER;
            cost[cz][cx] = deep || block || site_of[cz][cx] || place_grid[cz][cx] ? ROAD_FRAME
                           : river ? ROAD_RIVER | 4 : sea(cx, cz) || wet > 40 ? (roads[cz][cx] ? 1 : 30)
                           : plan_wanted(cx, cz) ? 6 : 1 + piece_at(cx, cz)->hills / 2;
        }
    static uint8_t old[GRID_D][GRID_W];
    memcpy(old, roads, sizeof(old));
    roads_build(roads, (const uint8_t (*)[GRID_W])cost);
    for (int cz = 0; cz < GRID_D; cz++)
        for (int cx = 0; cx < GRID_W; cx++)
        {
            if (!old[cz][cx] || cost[cz][cx] == ROAD_FRAME)
                continue;
            if (cost[cz][cx] & ROAD_RIVER)
                wild[cz][cx] = by_letter[0]['w'];
            else if (cost[cz][cx] == 1 && plan_ground(cx * 8, cz * 8) == GROUND_WATER)
                wild[cz][cx] = by_letter[0]['l']; // Híd volt a tengeren
            else
                grow_wild(cx, cz);
        }
}

// Öblök és félszigetek: a rajz egyenes partjait nagy léptékben is megbontja.
static void carve(void)
{
    static uint8_t change[GRID_D][GRID_W];
    memset(change, 0, sizeof(change));
    for (int cz = 1; cz < GRID_D - 1; cz++)
        for (int cx = 0; cx < GRID_W - 1; cx++)
        {
            if (plan_deep(cx, cz) || place_grid[cz][cx] || site_of[cz][cx] || plan_wanted(cx, cz) || roads[cz][cx])
                continue;
            bool wet = sea(cx, cz);
            int land = land_of(cx, cz), coast = 9, foreign = 9, busy = 9;
            for (int z = cz - 3; z <= cz + 3; z++)
                for (int x = cx - 3; x <= cx + 3; x++)
                {
                    int d = abs(x - cx) > abs(z - cz) ? abs(x - cx) : abs(z - cz);
                    bool inside = (unsigned)x < GRID_W && (unsigned)z < GRID_D;
                    if (sea(x, z) != wet && d < coast)
                        coast = d;
                    if (inside && !sea(x, z) && land_of(x, z) != land && d < foreign)
                        foreign = d;
                    if (inside && (roads[z][x] || place_grid[z][x] || site_of[z][x] || plan_wanted(x, z)) && d < busy)
                        busy = d;
                }
            // Hullámos zaj öt darabnyi foltokkal
            int gx = cx / 4, gz = cz / 4, fx = cx % 4, fz = cz % 4;
            #define SPOT(a, b) ((int)(plan_hash(gx + (a) + 60, gz + (b) + 160) % 100))
            int n = (SPOT(0, 0) * (4 - fx) * (4 - fz) + SPOT(1, 0) * fx * (4 - fz) + SPOT(0, 1) * (4 - fx) * fz + SPOT(1, 1) * fx * fz) / 16;
            #undef SPOT
            if (!wet && generic(cx, cz) && coast <= 3 && busy >= 1 && n > 47 + coast * 6)
                change[cz][cx] = 1;
            if (wet && coast <= 2 && foreign > 2 && cx > 0 && cx != 39 && cx != 40 && cx != 59 && cz != 20 && cz != 40 && n < 50 - coast * 7)
                change[cz][cx] = 2;
        }
    for (int cz = 0; cz < GRID_D; cz++)
        for (int cx = 0; cx < GRID_W; cx++)
        {
            if (change[cz][cx] == 1)
                wild[cz][cx] = by_letter[0][land_of(cx, cz) == 11 ? 'z' : land_of(cx, cz) == 10 ? ';' : 'l'];
            if (change[cz][cx] == 2 && zone_of[cz][cx])
                grow_wild(cx, cz);
        }
}

static bool passable(int cx, int cz)
{
    if ((unsigned)cx >= GRID_W || (unsigned)cz >= GRID_D || place_grid[cz][cx])
        return false;
    char letter = piece_at(cx, cz)->letter;
    return !strchr("lwM;zq", letter) || !letter;
}

// Ösvény a helyszíntől a legközelebbi útig vagy ösvényig.
static bool lay_trail(int cx, int cz)
{
    static const int8_t way[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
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
        if ((x != cx || z != cz) && (roadlike(x, z) || trails[z][x]))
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
            if (!passable(a, b) || from[b][a] || (site_of[b][a] && !roadlike(a, b)))
                continue;
            from[b][a] = k + 1;
            queue[tail++] = b * GRID_W + a;
        }
    }
    return false;
}

// A helyszínnek egy szabad darab kell a résztájban. beside: út mellett legyen.
static bool settle_site(int zone, int site, int beside, int turn)
{
    int best = -1, best_score = -1;
    for (int cz = 0; cz < GRID_D; cz++)
        for (int cx = 0; cx < GRID_W; cx++)
        {
            if (zone_of[cz][cx] != zone + 1 || !generic(cx, cz) || site_of[cz][cx] || plan_wanted(cx, cz))
                continue;
            int roads = roadlike(cx - 1, cz) + roadlike(cx + 1, cz) + roadlike(cx, cz - 1) + roadlike(cx, cz + 1);
            int crowd = 0;
            for (int z = cz - 1; z <= cz + 1; z++)
                for (int x = cx - 1; x <= cx + 1; x++)
                    crowd += (unsigned)x < GRID_W && (unsigned)z < GRID_D && (site_of[z][x] || place_grid[z][x]);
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

static void populate(void)
{
    memset(wild, 0, sizeof(wild));
    memset(zone_of, 0, sizeof(zone_of));
    memset(site_of, 0, sizeof(site_of));
    memset(trails, 0, sizeof(trails));
    memset(roads, 0, sizeof(roads));
    for (int cz = 0; cz < GRID_D; cz++)
        for (int cx = 0; cx < GRID_W; cx++)
        {
            int land = land_of(cx, cz), best = 1 << 30;
            soil[cz][cx] = piece_at(cx, cz)->ground;
            for (int i = 0; i < ZONE_COUNT; i++)
            {
                int dx = zones[i].x - cx * 8 - 4, dz = zones[i].z - cz * 8 - 4, d = dx * dx + dz * dz;
                if (land_of(zones[i].x / 8, zones[i].z / 8) != land || d >= best)
                    continue;
                best = d;
                zone_of[cz][cx] = i + 1;
            }
            if (place_grid[cz][cx])
            {
                zone_of[cz][cx] = 0;
                // A mélyben csak a kapuk környéke kézi rajz, a többi barlang nyúlik.
                site_of[cz][cx] = plan_block(cx, cz) ? 0 : has_gate(cx, cz) ? PLAN_SITE : 0;
                continue;
            }
            if (generic(cx, cz) && zone_of[cz][cx] && !has_gate(cx, cz))
            {
                grow_wild(cx, cz);
            }
            else if (has_gate(cx, cz)
                     || strchr(cz < 40 ? "CVEtukDGJPSUoN7ABI!/%,_\'c*xq5@?{y:" : "hcoptOCvuV+Xx", map_letter(cx, cz)))
                site_of[cz][cx] = PLAN_SITE;
        }
    lay_roads();
    carve();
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
            if (wild[cz][cx] >= sites && wild[cz][cx] < sites + SITE_COUNT && !lay_trail(cx, cz))
            {
                // Ahová nem vezethet ösvény, ott vadon marad.
                site_of[cz][cx] = 0;
                grow_wild(cx, cz);
            }
}

// Miből áll a darab, a rajza alapján. A partot és a tavakat a land modul húzza meg.
static void examine(void)
{
    for (int cz = 0; cz < GRID_D; cz++)
        for (int cx = 0; cx < GRID_W; cx++)
        {
            int wet = 0, lava = 0, x = cx * 8, z = cz * 8, land = land_of(cx, cz);
            for (int k = 0; k < 64; k++)
            {
                GroundId g = plan_ground(x + (k & 7), z + (k >> 3));
                wet += g == GROUND_WATER || g == GROUND_BRIDGE;
                lava += g == GROUND_LAVA;
            }
            bool river = !place_grid[cz][cx] && wet >= 16 && wet <= 40
                         && ((plan_ground(x + 3, z) == GROUND_WATER && plan_ground(x, z) != GROUND_WATER && plan_ground(x + 7, z) != GROUND_WATER
                              && plan_ground(x + 3, z + 7) == GROUND_WATER && plan_ground(x, z + 7) != GROUND_WATER));
            bool dry = wet + lava <= 40;
            kinds[cz][cx] = (dry ? DRY : 0) | (river ? RIVER : 0) | (lava > wet || land == 11 ? BURNING : 0);
            pools[cz][cx] = dry && !river ? wet + lava : 0;
            rough[cz][cx] = piece_at(cx, cz)->hills;
            // A homokpart csak keskeny sáv: a talaja a földrészé.
            char letter = piece_at(cx, cz)->letter;
            if (!place_grid[cz][cx] && (letter == 'n' || !dry))
                soil[cz][cx] = land_soil(land, 'n');
            // Két résztáj közt hol hegylánc, hol nyílt átjárás van.
            static const int8_t way[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
            for (int k = 0; k < 4 && dry && land < 12 && !place_grid[cz][cx]; k++)
            {
                int a = cx + way[k][0], b = cz + way[k][1];
                if ((unsigned)a >= GRID_W || (unsigned)b >= GRID_D || !zone_of[b][a] || !zone_of[cz][cx] || zone_of[b][a] == zone_of[cz][cx])
                    continue;
                int one = zone_of[b][a], two = zone_of[cz][cx];
                if (plan_hash(one * two, one + two) % 100 < 65)
                    rough[cz][cx] = 6;
            }
        }
}

char plan_piece(int cx, int cz) { return piece_at(cx, cz)->letter; }
bool plan_place(int cx, int cz)
{
    return (unsigned)cx < GRID_W && (unsigned)cz < PLAN_END / CHUNK_CELLS && place_grid[cz][cx];
}
static bool in_grid(int cx, int cz) { return (unsigned)cx < GRID_W && (unsigned)cz < GRID_D; }
GroundId plan_base(int cx, int cz) { return in_grid(cx, cz) ? soil[cz][cx] : piece_at(cx, cz)->ground; }
int plan_hills(int cx, int cz) { return in_grid(cx, cz) ? rough[cz][cx] : 0; }
bool plan_deep(int cx, int cz) { return cx >= 60 || (cx >= 40 && cz >= 41); }
bool plan_dry(int cx, int cz) { return in_grid(cx, cz) && kinds[cz][cx] & DRY; }
bool plan_river(int cx, int cz) { return in_grid(cx, cz) && kinds[cz][cx] & RIVER; }
bool plan_burning(int cx, int cz) { return in_grid(cx, cz) && kinds[cz][cx] & BURNING; }
int plan_pools(int cx, int cz) { return in_grid(cx, cz) ? pools[cz][cx] : 0; }
int plan_site(int cx, int cz) { return in_grid(cx, cz) ? site_of[cz][cx] : 0; }
int plan_roads(int cx, int cz) { return in_grid(cx, cz) ? roads[cz][cx] : 0; }
int plan_trails(int cx, int cz) { return in_grid(cx, cz) ? trails[cz][cx] : 0; }

int plan_rise(int cx, int cz)
{
    if (!in_grid(cx, cz))
        return 0;
    const Piece *piece = wild[cz][cx];
    return piece >= sites && piece < sites + SITE_COUNT ? site_rise[piece - sites] : 0;
}

char plan_letter(int x, int z)
{
    const Piece *piece;
    return letter_at(x, z, &piece);
}

const char *plan_name(int x, int z)
{
    int cx = x >> 3, cz = z >> 3;
    // A szabad vadonnak és az utaknak a résztáj a neve, a helyszínnek a sajátja.
    if (in_grid(cx, cz) && zone_of[cz][cx] && !site_of[cz][cx] && (wild[cz][cx] || generic(cx, cz) || roadlike(cx, cz)))
        return zones[zone_of[cz][cx] - 1].name;
    return piece_at(cx, cz)->name;
}

int plan_zone(int cx, int cz) { return in_grid(cx, cz) ? zone_of[cz][cx] : 0; }

PropId plan_prop_of(char letter) { return prop_of[letter & 127]; }

void plan_init(void)
{
    for (int i = 0; i < PIECE_COUNT; i++)
        by_letter[0][pieces[i].letter & 127] = by_letter[1][pieces[i].letter & 127] = &pieces[i];
    for (int i = 0; i < SOUTH_COUNT; i++)
        by_letter[1][south_pieces[i].letter & 127] = &south_pieces[i];
    map_columns = (int)strlen(map_rows[0]);
    for (int i = 0; i < PLACE_COUNT; i++)
        for (int z = places[i].z; z < places[i].z + places[i].h; z += CHUNK_CELLS)
            for (int x = places[i].x; x < places[i].x + places[i].w; x += CHUNK_CELLS)
                place_grid[z / CHUNK_CELLS][x / CHUNK_CELLS] = i + 1;
    populate();
    examine();
}
