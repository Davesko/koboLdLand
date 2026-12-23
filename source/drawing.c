#include "drawing.h"

#include <stddef.h>
#include <string.h>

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
static uint8_t place_grid[DRAWING_ROWS][DRAWING_W];
static const Piece *by_letter[2][128]; // Északon és délen

static const Place *place_at(int cx, int cz)
{
    int i = (unsigned)cx < DRAWING_W && (unsigned)cz < DRAWING_ROWS ? place_grid[cz][cx] : 0;
    return i ? &places[i - 1] : NULL;
}

bool drawing_place(int cx, int cz) { return place_at(cx, cz) != NULL; }

const Piece *drawing_named(char letter, bool south) { return by_letter[south][letter & 127]; }

const Piece *drawing_piece(int cx, int cz)
{
    const Place *place = place_at(cx, cz);
    if (place)
        return &place->piece;
    const Piece *piece = (unsigned)cx < DRAWING_W && (unsigned)cz < MAP_ROWS ? by_letter[cz >= 40][map_rows[cz][cx] & 127] : NULL;
    return piece ? piece : by_letter[0]['l']; // A térképen kívül tó van
}

char drawing_letter(int x, int z)
{
    const Place *place = place_at(x >> 3, z >> 3);
    if (place)
        return place->rows[z - place->z][x - place->x];
    return drawing_piece(x >> 3, z >> 3)->rows[z & 7][x & 7];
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
GroundId drawing_ground(char letter, GroundId base, bool road)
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

PropId drawing_prop(char letter) { return prop_of[letter & 127]; }

void drawing_init(void)
{
    for (int i = 0; i < PIECE_COUNT; i++)
        by_letter[0][pieces[i].letter & 127] = by_letter[1][pieces[i].letter & 127] = &pieces[i];
    for (int i = 0; i < SOUTH_COUNT; i++)
        by_letter[1][south_pieces[i].letter & 127] = &south_pieces[i];
    for (int i = 0; i < PLACE_COUNT; i++)
        for (int z = places[i].z; z < places[i].z + places[i].h; z += CHUNK_CELLS)
            for (int x = places[i].x; x < places[i].x + places[i].w; x += CHUNK_CELLS)
                place_grid[z / CHUNK_CELLS][x / CHUNK_CELLS] = i + 1;
}
