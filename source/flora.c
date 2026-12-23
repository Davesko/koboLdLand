#define GFX_LISTS
#include "flora.h"

#include <nds.h>

#include "gfx.h"
#include "regions.h"

static void part(int x, int y, int z, int w, int h, int d, int top, int tile, rgb color)
{
    gfx_box(&(Box){ x, y, z, w, h, d, top, tile, tile, tile }, color);
}

static void raise(int units) { glTranslatef32(0, units * UNIT, 0); }

// Tájanként három lombszín: egyik erdő se legyen egyszínű.
static rgb leaf(int scenery, int pick)
{
    static const rgb colors[][3] = {
        { RGB15(31, 31, 31), RGB15(27, 31, 20), RGB15(23, 28, 22) }, // Zöldhon
        { RGB15(15, 23, 27), RGB15(19, 20, 31), RGB15(12, 25, 20) }, // Éjerdő
        { RGB15(31, 20, 5), RGB15(31, 13, 5), RGB15(29, 26, 8) },    // Aranyerdő
        { RGB15(16, 31, 17), RGB15(23, 31, 11), RGB15(11, 27, 19) }, // Dzsungel
        { RGB15(23, 14, 10), RGB15(18, 13, 12), RGB15(27, 17, 8) },  // Tűzföld
        { RGB15(24, 29, 31), RGB15(20, 27, 28), RGB15(29, 31, 31) }, // Jégföld
        { RGB15(28, 26, 13), RGB15(24, 25, 11), RGB15(31, 24, 12) }, // Sivatag
        { RGB15(24, 17, 31), RGB15(29, 19, 28), RGB15(18, 20, 31) }, // Túlfüst
    };
    int row = 0;
    switch (scenery)
    {
        case MOOD_NIGHT: row = 1; break;
        case MOOD_GOLD: row = 2; break;
        case MOOD_JUNGLE: case MOOD_DEEP: row = 3; break;
        case MOOD_FIRE: case MOOD_LAVA: case MOOD_ASHTRAY: row = 4; break;
        case MOOD_ICE: case MOOD_BLACK: row = 5; break;
        case MOOD_DESERT: row = 6; break;
        case MOOD_SMOKE: case MOOD_ABYSS: row = 7; break;
    }
    return colors[row][pick % 3];
}

static rgb stone_color(int scenery)
{
    switch (scenery)
    {
        case MOOD_FIRE: case MOOD_LAVA: case MOOD_ASHTRAY: return RGB15(19, 15, 15);
        case MOOD_DESERT: return RGB15(31, 23, 14);
        case MOOD_NIGHT: case MOOD_SMOKE: case MOOD_BLACK: return RGB15(18, 18, 24);
        case MOOD_ICE: return RGB15(24, 28, 31);
        default: return RGB15(25, 25, 24);
    }
}

// Tíz kobold magas, egy-egy ligetben csak néhány áll.
static void elder_tree(int seed, int scenery, bool snowy, bool simple)
{
    int tile = snowy ? TILE_SNOW_LEAVES : TILE_LEAVES;
    rgb bark = scenery == MOOD_NIGHT ? RGB15(19, 16, 24) : RGB15(27, 23, 20), a = leaf(scenery, seed), b = leaf(scenery, seed + 1);
    part(0, -8, 0, 15, 118, 15, 18, TILE_BARK, bark);
    if (!simple)
        for (int i = 0; i < 4; i++) // Gyökerek
        {
            glPushMatrix();
            glRotateYi(i * 8192 + 3000);
            part(0, -8, 17, 5, 24, 13, 5, TILE_BARK, bark);
            glPopMatrix(1);
        }
    raise(88);
    part(0, 0, 0, 60, 40, 58, 25, tile, a);
    part(-8, 34, 6, 46, 42, 44, 18, tile, b);
    if (simple)
        return;
    part(6, 72, -4, 26, 30, 26, 6, tile, a);
    part(44, -14, 18, 24, 26, 24, 14, tile, b);
    part(-42, -20, -20, 22, 26, 24, 14, tile, a);
}

static void pine(int seed, int scenery, bool snowy, bool simple)
{
    int tile = snowy ? TILE_SNOW_LEAVES : TILE_LEAVES;
    rgb needles = snowy ? WHITE : gfx_mix(leaf(scenery, seed), RGB15(6, 17, 14), 11);
    part(0, -4, 0, 4, 30, 4, 28, TILE_BARK, RGB15(24, 18, 15));
    if (simple)
    {
        part(0, 16, 0, 22, 92, 22, 0, tile, needles);
        return;
    }
    for (int i = 0; i < 4; i++) // Lefelé szélesedő szoknyák
        part(0, 16 + i * 22, 0, 26 - i * 5, 36 - i, 26 - i * 5, i == 3 ? 0 : 9, tile, i & 1 ? gfx_mix(needles, 0, 3) : needles);
}

static void birch(int seed, int scenery, bool snowy, bool simple)
{
    rgb bark = RGB15(31, 31, 29), crown = snowy ? WHITE : gfx_mix(leaf(scenery, seed), RGB15(28, 31, 12), 10);
    int tile = snowy ? TILE_SNOW_LEAVES : TILE_LEAVES;
    glRotateZi((seed % 7 - 3) * 170);
    part(0, -4, 0, 3, 72, 3, 22, TILE_PLAIN, bark);
    if (!simple)
    {
        part(0, 18, 0, 4, 2, 4, 32, TILE_PLAIN, RGB15(7, 7, 8));
        part(0, 33, 0, 3, 3, 4, 32, TILE_PLAIN, RGB15(7, 7, 8));
        part(12, 38, 3, 13, 18, 13, 16, tile, gfx_mix(crown, 0, 3));
    }
    part(0, 46, 0, 18, 48, 18, 14, tile, crown);
}

static void mangrove(int seed, int scenery, bool simple)
{
    rgb bark = RGB15(21, 18, 13), crown = leaf(scenery, seed);
    for (int s = -1; s <= 1; s += 2) // Lábakon áll
    {
        glPushMatrix();
        glTranslatef32(s * 13 * UNIT, 0, 0);
        glRotateZi(s * 1900);
        part(0, -8, s * 6, 3, 44, 3, 26, TILE_BARK, bark);
        if (!simple)
            part(0, -8, -s * 9, 3, 44, 3, 26, TILE_BARK, bark);
        glPopMatrix(1);
    }
    part(0, 28, 0, 7, 38, 7, 24, TILE_BARK, bark);
    part(0, 58, 0, 40, 20, 38, 24, TILE_LEAVES, crown);
    if (simple)
        return;
    part(8, 74, -5, 24, 18, 25, 14, TILE_LEAVES, gfx_mix(crown, WHITE, 5));
    for (int i = 0; i < 3; i++) // Lelógó indák
        part(i * 22 - 24, 30 + i * 5, 30 - i * 26, 1, 32 - i * 4, 1, 40, TILE_LEAVES, gfx_mix(crown, 0, 9));
}

static void boulder(int seed, int scenery, bool snowy, bool simple)
{
    rgb stone = stone_color(scenery);
    part(0, -7, 0, 20, 22 + seed % 9, 17, 20, TILE_ROCK, stone);
    if (simple)
        return;
    part(13, -6, 9, 12, 17, 11, 17, TILE_ROCK, gfx_mix(stone, 0, 4));
    if (snowy || scenery == MOOD_CLEAR || scenery == MOOD_JUNGLE) // Hó vagy moha a tetején
        part(0, 13 + seed % 9, 0, 14, 4, 12, 18, snowy ? TILE_SNOW : TILE_MOSS, WHITE);
}

static void crag(int seed, int scenery, bool snowy, bool simple)
{
    rgb stone = stone_color(scenery);
    glRotateZi((seed % 5 - 2) * 350);
    part(0, -12, 0, 16, 72 + seed % 40, 14, 9, TILE_ROCK, stone);
    if (simple)
        return;
    part(14, -10, 5, 11, 44 + seed % 20, 11, 8, TILE_ROCK, gfx_mix(stone, 0, 4));
    part(-13, -8, -5, 9, 30, 10, 8, snowy ? TILE_SNOW : TILE_ROCK, gfx_mix(stone, 0, 6));
}

static void rock_arch(int scenery)
{
    rgb stone = stone_color(scenery);
    for (int s = -1; s <= 1; s += 2)
        part(s * 42, -10, 0, 14, 78, 14, 24, TILE_ROCK, stone);
    part(0, 58, 0, 54, 19, 15, 25, TILE_ROCK, gfx_mix(stone, 0, 3));
    part(8, 74, 0, 24, 11, 12, 16, TILE_MOSS, WHITE);
}

static void waterfall(int scenery, int frame)
{
    rgb stone = stone_color(scenery);
    part(0, -8, -16, 34, 100, 15, 26, TILE_ROCK, stone);
    for (int s = -1; s <= 1; s += 2)
        part(s * 28, -8, -4, 11, 74, 13, 17, TILE_ROCK, gfx_mix(stone, 0, 4));
    gfx_glow(true);
    part(0, -4, 0, 16, 92, 4, 30, TILE_WATER, RGB15(25, 30, 31));
    for (int i = 0; i < 3; i++) // Lefelé futó habcsíkok
    {
        int y = 80 - (frame * 2 + i * 29) % 84;
        part(i * 9 - 9, y, 4, 3, 13, 1, 32, TILE_PLAIN, WHITE);
    }
    part(0, -3, 9, 21 + (frame >> 2 & 3), 6, 9, 22, TILE_PLAIN, RGB15(29, 31, 31));
    gfx_glow(false);
}

static void small(PropId prop, int seed, int scenery, bool snowy, bool simple)
{
    rgb green = leaf(scenery, seed);
    int tile = snowy ? TILE_SNOW_LEAVES : TILE_LEAVES;
    switch (prop)
    {
        case PROP_BUSH:
            part(0, -4, 0, 14, 17 + seed % 6, 13, 19, tile, green);
            if (!simple)
                part(9, -4, 7, 9, 13, 9, 16, tile, gfx_mix(green, 0, 5));
            if (!simple && seed & 4) // Bogyók
                part(-4, 9, 11, 3, 3, 3, 20, TILE_PLAIN, RGB15(30, 6, 9));
            break;
        case PROP_FERN:
            for (int i = 0; i < (simple ? 2 : 4); i++)
            {
                glPushMatrix();
                glRotateYi(i * (simple ? 16384 : 8192));
                glRotateXi(-3400);
                part(0, 0, 9, 4, 3, 11, 24, TILE_LEAVES, i & 1 ? green : gfx_mix(green, 0, 6));
                glPopMatrix(1);
            }
            break;
        case PROP_LOG:
            gfx_box(&(Box){ 0, -1, 0, 30, 14, 7, 28, TILE_LOG, TILE_BARK, TILE_BARK }, RGB15(27, 23, 20));
            if (!simple)
            {
                part(-10, 11, 0, 10, 3, 6, 22, snowy ? TILE_SNOW : TILE_MOSS, WHITE);
                part(14, 8, 5, 2, 13, 2, 10, TILE_BARK, RGB15(22, 18, 15));
            }
            break;
        case PROP_STUMP:
            gfx_box(&(Box){ 0, -3, 0, 11, 17, 11, 27, TILE_BARK, TILE_BARK, TILE_LOG }, WHITE);
            if (!simple && seed & 2)
                part(10, 5, 5, 5, 3, 5, 16, TILE_CAP, RGB15(31, 23, 12));
            break;
        case PROP_FLOWERS:
            for (int i = 0; i < (simple ? 1 : 3); i++)
            {
                static const rgb heads[4] = { RGB15(31, 27, 9), RGB15(31, 13, 20), RGB15(16, 19, 31), RGB15(31, 30, 29) };
                int x = i * 9 - 8, z = (i * 13 + seed) % 15 - 7;
                part(x, -1, z, 1, 10 + i * 2, 1, 32, TILE_PLAIN, RGB15(10, 22, 8));
                part(x, 8 + i * 2, z, 4, 4, 4, 20, TILE_PLAIN, heads[(seed + i / 2) & 3]);
            }
            break;
        case PROP_REEDS:
            for (int i = 0; i < (simple ? 1 : 3); i++)
            {
                part(i * 8 - 8, -4, (i * 11 + seed) % 13 - 6, 2, 30 + i * 5, 2, 12, TILE_LEAVES, gfx_mix(green, RGB15(28, 27, 12), 12));
                part(i * 8 - 8, 19 + i * 5, (i * 11 + seed) % 13 - 6, 2, 8, 2, 28, TILE_BARK, RGB15(21, 13, 8));
            }
            break;
        case PROP_PEBBLES:
            part(-7, -2, 3, 7, 7, 6, 20, TILE_ROCK, stone_color(scenery));
            if (!simple)
            {
                part(6, -2, -5, 5, 5, 6, 18, TILE_ROCK, gfx_mix(stone_color(scenery), 0, 4));
                part(8, -2, 7, 4, 4, 3, 20, TILE_ROCK, stone_color(scenery));
            }
            break;
        case PROP_THORNS:
            for (int i = 0; i < (simple ? 1 : 3); i++)
            {
                glPushMatrix();
                glRotateYi(i * 10923 + seed * 90);
                glRotateXi(4200);
                part(0, -3, 0, 2, 32, 2, 3, TILE_BARK, RGB15(19, 12, 12));
                glPopMatrix(1);
            }
            break;
        case PROP_ICICLES:
            gfx_glow(true);
            part(0, -3, 0, 6, 30 + seed % 12, 6, 0, TILE_GEM, RGB15(19, 28, 31));
            if (!simple)
            {
                part(9, -3, 4, 4, 18, 4, 0, TILE_GEM, RGB15(24, 30, 31));
                part(-8, -3, -3, 5, 22, 4, 0, TILE_GEM, RGB15(16, 25, 31));
            }
            gfx_glow(false);
            break;
        default:
            break;
    }
}

// Az apró növény messziről: egyetlen, a kamera felé forduló lap.
void flora_flat(PropId prop, int seed, int scenery, bool snowy, Flat *f)
{
    static const rgb caps[4] = { WHITE, RGB15(12, 31, 29), RGB15(31, 24, 10), RGB15(22, 18, 31) };
    static const rgb heads[4] = { RGB15(31, 27, 9), RGB15(31, 13, 20), RGB15(16, 19, 31), RGB15(31, 30, 29) };
    rgb green = leaf(scenery, seed);
    int leaves = snowy ? TILE_SNOW_LEAVES : TILE_LEAVES;
    switch (prop)
    {
        case PROP_BUSH:     *f = (Flat){ 15, 13 + seed % 6, 19, leaves, false, green }; break;
        case PROP_FERN:     *f = (Flat){ 12, 9, 26, TILE_LEAVES, false, green }; break;
        case PROP_FLOWERS:  *f = (Flat){ 6, 13, 24, TILE_PLAIN, false, gfx_mix(heads[seed & 3], RGB15(10, 22, 8), 10) }; break;
        case PROP_REEDS:    *f = (Flat){ 8, 32, 12, TILE_LEAVES, false, gfx_mix(green, RGB15(28, 27, 12), 12) }; break;
        case PROP_PEBBLES:  *f = (Flat){ 11, 5, 20, TILE_ROCK, false, stone_color(scenery) }; break;
        case PROP_THORNS:   *f = (Flat){ 7, 22, 6, TILE_BARK, false, RGB15(19, 12, 12) }; break;
        case PROP_STUMP:    *f = (Flat){ 11, 14, 27, TILE_BARK, false, WHITE }; break;
        case PROP_MUSHROOM: *f = (Flat){ 7, 12, 14, TILE_CAP, true, caps[seed & 3] }; break;
        default:            *f = (Flat){ 11, 8 + seed % 5, 14, TILE_STRAW, false, seed & 1 ? RGB15(20, 29, 9) : RGB15(29, 26, 10) }; break; // Vetés
    }
}

bool flora_draw(PropId prop, int seed, int scenery, bool snowy, int frame, bool simple)
{
    if (prop < PROP_ELDER_TREE || prop > PROP_ROCK_ARCH)
        return false;
    if (prop != PROP_WATERFALL && prop != PROP_ROCK_ARCH)
    {
        int size = FX_ONE * (82 + seed % 40) / 100;
        glRotateYi(seed * 128);
        glScalef32(size, size, size);
    }
    switch (prop)
    {
        case PROP_ELDER_TREE: elder_tree(seed, scenery, snowy, simple); break;
        case PROP_PINE: pine(seed, scenery, snowy, simple); break;
        case PROP_BIRCH: birch(seed, scenery, snowy, simple); break;
        case PROP_MANGROVE: mangrove(seed, scenery, simple); break;
        case PROP_BOULDER: boulder(seed, scenery, snowy, simple); break;
        case PROP_CRAG: crag(seed, scenery, snowy, simple); break;
        case PROP_WATERFALL: waterfall(scenery, frame); break;
        case PROP_ROCK_ARCH: rock_arch(scenery); break;
        default: small(prop, seed, scenery, snowy, simple); break;
    }
    return true;
}
