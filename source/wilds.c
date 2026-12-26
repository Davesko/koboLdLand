#define GFX_LISTS
#include "wilds.h"

#include "delve_plan.h"

#include <nds.h>

#include "gfx.h"
#include "regions.h"

#define ADOBE RGB15(31, 24, 15)
#define STONE RGB15(28, 25, 19)

static void part(int x, int y, int z, int w, int h, int d, int top, int tile, rgb color)
{
    gfx_box(&(Box){ x, y, z, w, h, d, top, tile, tile, tile }, color);
}

static void lit(int x, int y, int z, int w, int h, int d, int top, int tile, rgb color)
{
    gfx_glow(true);
    part(x, y, z, w, h, d, top, tile, color);
    gfx_glow(false);
}

static void raise(int units)
{
    glTranslatef32(0, units * UNIT, 0);
}

static void palm(int seed, bool simple)
{
    int tall = 60 + seed % 26;
    glRotateYi(seed * 137);
    glRotateZi(900 + seed % 700); // Mind dől valamerre
    part(0, -5, 0, 4, tall, 4, 22, TILE_BARK, RGB15(31, 25, 17));
    raise(tall - 6);
    if (simple)
    {
        part(0, -2, 0, 24, 9, 24, 6, TILE_LEAVES, RGB15(24, 31, 14));
        return;
    }
    for (int i = 0; i < 5; i++)
    {
        glPushMatrix();
        glRotateYi(i * 6554);
        glRotateXi(-1500);
        part(0, 0, 17, 5, 3, 19, 24, TILE_LEAVES, i & 1 ? RGB15(24, 31, 13) : RGB15(18, 28, 12));
        glPopMatrix(1);
    }
    part(4, -5, 3, 4, 6, 4, 26, TILE_BARK, RGB15(20, 12, 7));
}

static void cactus(int seed, bool simple)
{
    static const rgb green = RGB15(13, 24, 11);
    int tall = 34 + seed % 30;
    glRotateYi(seed * 200);
    part(0, -3, 0, 7, tall, 7, 26, TILE_LEAVES, green);
    if (simple)
        return;
    int arm = tall / 3;
    part(11, arm, 0, 6, 6, 4, 32, TILE_LEAVES, green);
    part(15, arm, 0, 4, tall / 2, 4, 26, TILE_LEAVES, green);
    if (seed & 2)
    {
        part(-11, arm + 8, 0, 6, 6, 4, 32, TILE_LEAVES, green);
        part(-15, arm + 8, 0, 4, tall / 3, 4, 26, TILE_LEAVES, green);
    }
    if (seed & 1)
        part(0, tall - 4, 0, 4, 5, 4, 8, TILE_PLAIN, RGB15(31, 9, 19));
}

static void gold_tree(int seed, bool simple)
{
    static const rgb leaves[4] = { RGB15(31, 19, 3), RGB15(31, 12, 3), RGB15(30, 25, 5), RGB15(25, 8, 4) };
    int size = FX_ONE * (95 + seed % 70) / 100;
    glRotateYi(seed * 128);
    glScalef32(size, size, size);
    part(0, -4, 0, 5, 50, 5, 20, TILE_BARK, RGB15(27, 23, 21));
    if (simple)
    {
        part(0, 34, 0, 27, 42, 27, 8, TILE_STRAW, leaves[seed & 3]);
        return;
    }
    part(0, 34, 0, 29, 22, 27, 25, TILE_STRAW, leaves[seed & 3]);
    part(4, 54, -3, 20, 22, 19, 12, TILE_STRAW, leaves[(seed + 2) & 3]);
    part(-17, 26, 9, 12, 14, 12, 14, TILE_STRAW, leaves[(seed + 1) & 3]);
}

static void giant_tree(int frame, bool simple)
{
    rgb bark = RGB15(25, 18, 13);
    part(0, -8, 0, 58, 40, 56, 22, TILE_BARK, bark);
    glPushMatrix();
    raise(30);
    part(0, 0, 0, 40, 124, 40, 22, TILE_BARK, bark);
    raise(112);
    part(0, 0, 0, 122, 46, 122, 24, TILE_STRAW, RGB15(31, 16, 3));
    raise(44);
    part(0, 0, 0, 92, 50, 92, 14, TILE_STRAW, RGB15(31, 22, 4));
    glPopMatrix(1);
    if (simple)
        return;
    for (int s = -1; s <= 1; s += 2)
    {
        part(s * 64, -8, 26, 14, 26, 34, 6, TILE_BARK, bark);
        part(s * 30, -8, -66, 13, 24, 30, 6, TILE_BARK, bark);
        lit(s * 30, 58, 40, 7, 12, 3, 26, TILE_PLAIN, RGB15(31, 23, 8));
        lit(s * 17, 88, 38, 6, 10, 3, 26, TILE_PLAIN, RGB15(31, 23, 8));
    }
    gfx_box(&(Box){ 0, -4, 57, 18, 52, 4, 24, TILE_DOOR, TILE_DOOR, TILE_LOG }, WHITE);
    part(0, 46, 60, 26, 6, 9, 24, TILE_BARK, RGB15(20, 13, 9));
    // Lámpások lógnak az ágairól.
    for (int i = 0; i < 4; i++)
    {
        int sway = sinLerp((frame * 120 + i * 8000) & 32767) * 3 / FX_ONE;
        lit(i & 1 ? 84 : -84, 118 + sway, i & 2 ? 70 : -70, 6, 11, 6, 14, TILE_GEM, RGB15(31, 26, 8));
    }
}

static void pyramid(bool simple)
{
    // Lépcsőnként egy sor hordó.
    static const uint8_t half[6] = { 127, 106, 85, 64, 43, 22 };
    for (int i = 0; i < 6; i++)
    {
        part(0, i ? 0 : -10, 0, half[i], i ? 34 : 44, half[i], 31, simple ? TILE_PLANKS : TILE_LOG,
             i & 1 ? RGB15(31, 25, 16) : RGB15(27, 20, 12));
        if (i == 0)
        {
            gfx_box(&(Box){ 0, 0, 127, 21, 58, 4, 26, TILE_DARK, TILE_DARK, TILE_ROCK }, WHITE);
            part(0, 56, 127, 32, 8, 8, 28, TILE_ROCK, STONE);
            for (int s = -1; s <= 1; s += 2)
                part(s * 27, 0, 127, 6, 58, 8, 30, TILE_ROCK, STONE);
        }
        raise(i ? 34 : 34);
    }
    lit(0, 0, 0, 13, 26, 13, 0, TILE_GEM, RGB15(31, 24, 6));
}

static void glow_shroom(int seed, int frame)
{
    static const rgb caps[3] = { RGB15(8, 30, 27), RGB15(24, 13, 31), RGB15(13, 30, 11) };
    int beat = sinLerp((frame * 130 + seed * 900) & 32767) * 2 / FX_ONE;
    part(0, -2, 0, 3, 24 + seed % 10, 3, 24, TILE_STEM, RGB15(25, 27, 28));
    lit(0, 20 + seed % 10, 0, 13 + beat, 9, 13 + beat, 9, TILE_CAP, caps[seed % 3]);
    part(12, -2, 7, 2, 12, 2, 24, TILE_STEM, RGB15(25, 27, 28));
    lit(12, 9, 7, 7, 6, 7, 9, TILE_CAP, caps[(seed + 1) % 3]);
}

static void stalagmite(int seed)
{
    rgb rock = RGB15(20, 18, 20);
    int tall = 34 + seed % 50;
    glRotateYi(seed * 211);
    part(0, -4, 0, 11, tall, 11, 4, TILE_ROCK, rock);
    part(13, -4, 5, 7, tall / 2, 7, 3, TILE_ROCK, rock);
}

static void cave_mouth(int x, int z, int frame, bool simple)
{
    bool sea = realm(x, z) == REALM_ABYSS;
    rgb rock = sea ? RGB15(13, 22, 26) : mood(x, z) == MOOD_DESERT ? RGB15(31, 21, 13) : RGB15(21, 19, 20);
    int tile = mood(x, z) == MOOD_BLACK ? TILE_SNOW : TILE_ROCK;
    part(0, -8, -20, 56, 96, 26, 16, tile, rock);
    part(-38, -8, 4, 18, 62, 22, 18, tile, rock);
    part(38, -8, 4, 18, 70, 22, 16, tile, rock);
    part(0, 52, 8, 34, 24, 16, 22, tile, rock);
    int beat = 5 + sinLerp((frame * 150) & 32767) * 3 / FX_ONE;
    lit(0, 0, 8, 21, 54, 1, 26, TILE_PLAIN, sea ? RGB15(2, beat + 6, beat + 13) : RGB15(beat / 2 + 2, 2, beat + 4));
    if (simple)
        return;
    for (int i = -1; i <= 1; i++)
        part(i * 12, 38 + (i & 1) * 5, 14, 3, 15, 3, 34, TILE_ROCK, rock); // Fogak
    lit(-25, 26, 27, 4, 9, 4, 0, TILE_GEM, sea ? RGB15(8, 27, 31) : RGB15(31, 17, 5));
    lit(25, 32, 27, 4, 9, 4, 0, TILE_GEM, sea ? RGB15(8, 27, 31) : RGB15(31, 17, 5));
}

static void temple(int x, int z, int frame, bool simple)
{
    int at = mood(x, z);
    rgb stone = at == MOOD_FIRE ? RGB15(27, 14, 11) : at == MOOD_ICE ? RGB15(22, 28, 31) : at == MOOD_JUNGLE ? RGB15(17, 25, 18)
                : at == MOOD_ABYSS ? RGB15(14, 24, 26) : RGB15(31, 26, 17);
    rgb glow = at == MOOD_FIRE ? RGB15(31, 12, 3) : at == MOOD_ICE || at == MOOD_ABYSS ? RGB15(11, 27, 31)
               : at == MOOD_JUNGLE ? RGB15(13, 31, 15) : RGB15(31, 24, 7);
    part(0, -8, 0, 74, 16, 70, 31, TILE_ROCK, stone);
    part(0, 6, -10, 52, 60, 46, 32, TILE_ROCK, gfx_mix(stone, 0, 7));
    part(0, 64, 0, 74, 12, 68, 32, TILE_ROCK, stone);
    part(0, 75, 0, 66, 34, 62, 0, TILE_ROCK, gfx_mix(stone, 0, 4));
    if (simple)
        return;
    for (int i = 0; i < 4; i++)
        part(-60 + i * 40, 6, 56, 8, 59, 8, 26, TILE_ROCK, stone);
    gfx_box(&(Box){ 0, 6, 37, 16, 46, 3, 26, TILE_DOOR, TILE_DOOR, TILE_LOG }, WHITE);
    int beat = sinLerp((frame * 200) & 32767) * 3 / FX_ONE;
    lit(0, 72, 64, 12 + beat, 20, 4, 6, TILE_GEM, glow);
    for (int s = -1; s <= 1; s += 2)
        lit(s * 34, 14, 40, 6, 16 + beat, 5, 0, TILE_FLAME, glow);
}

static void palace(int frame, bool simple)
{
    rgb wall = RGB15(31, 27, 20), dome = RGB15(9, 21, 25), gold = RGB15(31, 24, 6);
    part(0, -8, 0, 102, 90, 92, 32, TILE_WALL, wall);
    part(0, 80, 0, 108, 8, 98, 32, TILE_ROCK, gold);
    for (int s = -1; s <= 1; s += 2)
    {
        part(s * 98, -8, 88, 20, 120, 20, 28, TILE_WALL, wall);
        glPushMatrix();
        raise(110);
        part(s * 98, 0, 88, 26, 26, 26, 26, TILE_ROOF, dome);
        part(s * 98, 26, 88, 21, 22, 21, 0, TILE_ROOF, dome);
        glPopMatrix(1);
    }
    glPushMatrix();
    raise(86);
    part(0, 0, -6, 50, 24, 50, 32, TILE_WALL, wall);
    part(0, 22, -6, 60, 34, 60, 26, TILE_ROOF, dome);
    part(0, 56, -6, 48, 30, 48, 4, TILE_ROOF, dome);
    lit(0, 84, -6, 5, 26, 5, 0, TILE_GEM, gold);
    glPopMatrix(1);
    if (simple)
        return;
    gfx_box(&(Box){ 0, -4, 94, 26, 66, 4, 22, TILE_DOOR, TILE_DOOR, TILE_LOG }, WHITE);
    for (int s = -1; s <= 1; s += 2)
    {
        lit(s * 48, 30, 93, 9, 26, 2, 12, TILE_PLAIN, RGB15(31, 22, 9));
        part(s * 74, 20, 94, 9, 50, 2, 32, TILE_CLOTH, RGB15(25, 6, 16));
    }
    lit(0, 64, 95, 10, 14 + sinLerp((frame * 170) & 32767) * 2 / FX_ONE, 3, 6, TILE_GEM, gold);
}

static void mud_house(int seed, bool simple)
{
    static const rgb walls[3] = { RGB15(31, 25, 17), RGB15(30, 21, 14), RGB15(31, 28, 22) };
    rgb wall = walls[seed % 3];
    int tall = 38 + seed % 3 * 13;
    gfx_box(&(Box){ 0, -8, 0, 36, tall + 8, 34, 29, TILE_WALL, simple ? TILE_WALL : TILE_DOOR, TILE_WALL }, wall);
    if (seed & 1)
    {
        part(0, tall, 0, 27, 18, 26, 22, TILE_WALL, wall); // Kupola
        part(0, tall + 18, 0, 18, 9, 17, 6, TILE_WALL, wall);
    }
    else
        part(12, tall, -10, 15, 22, 14, 28, TILE_WALL, wall);
    if (simple)
        return;
    lit(-22, 18, 34, 5, 9, 1, 22, TILE_PLAIN, RGB15(31, 21, 6));
    lit(22, 18, 34, 5, 9, 1, 22, TILE_PLAIN, RGB15(31, 21, 6));
    for (int s = -1; s <= 1; s += 2)
        part(s * 20, tall - 8, 38, 2, 2, 8, 32, TILE_LOG, WHITE);
    part(0, 36, 44, 24, 2, 12, 28, TILE_CANVAS, seed & 2 ? RGB15(29, 9, 8) : RGB15(9, 19, 27));
}

static void menhir(int seed, int x, int z)
{
    int at = mood(x, z), tall = 46 + seed % 34;
    glRotateYi(seed * 190);
    glRotateZi((seed % 9 - 4) * 220);
    part(0, -8, 0, 12, tall + 8, 8, 22, TILE_ROCK, at == MOOD_DESERT ? RGB15(31, 24, 15) : RGB15(24, 25, 26));
    lit(0, tall / 2, 8, 4, 12, 2, 16, TILE_GEM, at == MOOD_JUNGLE ? RGB15(12, 31, 17) : RGB15(31, 20, 6));
}

static void colossus(bool simple)
{
    // Fekvő óriásliba: test, nyak, fej, csőr, korona.
    rgb stone = RGB15(30, 25, 17), dark = RGB15(24, 19, 13);
    part(0, -8, -8, 36, 46, 56, 24, TILE_ROCK, stone);
    part(0, 24, 30, 15, 66, 15, 24, TILE_ROCK, stone);
    part(0, 86, 34, 19, 26, 20, 24, TILE_ROCK, stone);
    part(0, 90, 60, 9, 9, 13, 20, TILE_ROCK, RGB15(31, 18, 6));
    if (simple)
        return;
    for (int s = -1; s <= 1; s += 2)
    {
        part(s * 38, 0, -8, 8, 30, 40, 12, TILE_ROCK, dark);
        lit(s * 12, 98, 53, 4, 5, 2, 32, TILE_PLAIN, RGB15(31, 7, 4));
        part(s * 22, -8, 54, 9, 12, 18, 28, TILE_ROCK, dark);
    }
    part(0, 110, 32, 15, 10, 15, 40, TILE_PLATE, RGB15(31, 25, 7));
}

static void trap_flower(int seed, int frame, bool simple)
{
    // Lassan tátog.
    int open = 1400 + sinLerp((frame * 180 + seed * 700) & 32767) * 900 / FX_ONE;
    rgb jaw = seed & 1 ? RGB15(28, 7, 14) : RGB15(27, 13, 4);
    glRotateYi(seed * 128);
    part(0, -3, 0, 4, 38, 4, 26, TILE_LEAVES, RGB15(17, 28, 12));
    if (simple)
    {
        part(0, 32, 10, 15, 18, 15, 24, TILE_CAP, jaw);
        return;
    }
    part(11, -2, 4, 11, 4, 6, 12, TILE_LEAVES, RGB15(20, 31, 14));
    part(-11, -2, -4, 11, 4, 6, 12, TILE_LEAVES, RGB15(20, 31, 14));
    raise(38);
    for (int s = -1; s <= 1; s += 2)
    {
        glPushMatrix();
        glRotateXi(s * open);
        part(0, s > 0 ? -8 : 0, 10, 15, 8, 17, 26, TILE_CAP, jaw);
        for (int i = -1; i <= 1; i++)
            part(i * 9, s > 0 ? 0 : -6, 24, 2, 6, 2, 32, TILE_STEM, WHITE);
        glPopMatrix(1);
    }
}

static void coral(int seed, bool simple)
{
    static const rgb tints[5] = { RGB15(31, 10, 13), RGB15(31, 19, 6), RGB15(24, 10, 30), RGB15(8, 27, 26), RGB15(31, 15, 24) };
    rgb tint = tints[seed % 5];
    glRotateYi(seed * 173);
    part(0, -3, 0, 7, 30 + seed % 16, 6, 30, TILE_CAP, tint);
    if (simple)
        return;
    for (int s = -1; s <= 1; s += 2)
    {
        glPushMatrix();
        glTranslatef32(s * 3 * UNIT, (8 + seed % 8) * UNIT, 0);
        glRotateZi(-s * 3600);
        part(0, 0, 0, 4, 28, 4, 34, TILE_CAP, tint);
        part(0, 24, 0, 6, 6, 6, 24, TILE_CAP, gfx_mix(tint, WHITE, 10));
        glPopMatrix(1);
    }
}

static void kelp(int seed, int frame, bool simple)
{
    int sway = sinLerp((frame * 110 + seed * 1300) & 32767) * 500 / FX_ONE;
    for (int i = 0; i < (simple ? 1 : 3); i++)
    {
        int tall = 44 + (seed + i * 17) % 44;
        glPushMatrix();
        glTranslatef32((i == 1 ? 9 : i == 2 ? -8 : 0) * UNIT, 0, (i == 1 ? 6 : i == 2 ? 4 : -5) * UNIT);
        glRotateZi(sway * (i & 1 ? 1 : -1));
        part(0, -3, 0, 5, tall / 2 + 3, 2, 30, TILE_LEAVES, RGB15(14, 28, 13));
        raise(tall / 2);
        glRotateZi(sway * 2);
        part(0, 0, 0, 5, tall / 2, 2, 4, TILE_LEAVES, RGB15(20, 31, 13));
        glPopMatrix(1);
    }
}

bool wilds_draw(PropId prop, int x, int z, int seed, int frame, bool simple)
{
    switch (prop)
    {
        case PROP_PALM: palm(seed, simple); break;
        case PROP_CACTUS: cactus(seed, simple); break;
        case PROP_GOLD_TREE: gold_tree(seed, simple); break;
        case PROP_GIANT_TREE: giant_tree(frame, simple); break;
        case PROP_PYRAMID: pyramid(simple); break;
        case PROP_GLOW_SHROOM: glow_shroom(seed, frame); break;
        case PROP_STALAGMITE: stalagmite(seed); break;
        case PROP_CAVE_MOUTH: cave_mouth(x, z, frame, simple); break;
        case PROP_TEMPLE: temple(x, z, frame, simple); break;
        case PROP_PALACE: palace(frame, simple); break;
        case PROP_MUD_HOUSE: mud_house(seed, simple); break;
        case PROP_MENHIR: menhir(seed, x, z); break;
        case PROP_COLOSSUS: colossus(simple); break;
        case PROP_TRAP_FLOWER: trap_flower(seed, frame, simple); break;
        case PROP_CORAL: coral(seed, simple); break;
        case PROP_KELP: kelp(seed, frame, simple); break;
        default: return false;
    }
    return true;
}

// A falak sarkai el vannak tolva és nem egyforma magasak, ezért nem látszik a rács.
static void corner(int x, int z, int extra, int lx, int lz, int *out_x, int *out_z, int *tall)
{
    uint32_t h = (uint32_t)(x + lx) * 2654435761u ^ (uint32_t)(z + lz) * 2246822519u;
    h ^= h >> 15;
    *out_x = lx * 2048 + (int)(h % 900) - 450;
    *out_z = lz * 2048 + (int)(h / 1024 % 900) - 450;
    *tall = 5600 + extra + (int)(h / 7 % 2600);
}

void wilds_walls(const Chunk *chunk, int32_t eye_x, int32_t eye_z)
{
    int x0 = chunk->cx * CHUNK_CELLS, z0 = chunk->cz * CHUNK_CELLS;
    // É, K, D, Ny oldal: a fal bal és jobb sarka szemből nézve.
    static const uint8_t ends[4][4] = { { 1, 0, 0, 0 }, { 1, 1, 1, 0 }, { 0, 1, 1, 1 }, { 0, 0, 0, 1 } };
    int at = mood(x0 + 4, z0 + 4);
    static const rgb hall_tints[HALL_COUNT] = { // A dungeonök kövének színe
        RGB15(18, 28, 16), RGB15(31, 18, 10), RGB15(19, 26, 31), RGB15(11, 26, 27), RGB15(31, 13, 8), RGB15(21, 18, 31),
        RGB15(22, 28, 12), RGB15(28, 26, 21), RGB15(27, 12, 15), RGB15(31, 21, 9), RGB15(14, 30, 27), RGB15(25, 15, 31),
    };
    int hall = delve_hall(x0 + 4, z0 + 4), extra = hall >= 0 ? 2600 : 0;
    rgb tint = hall >= 0 ? hall_tints[hall] : at == MOOD_ABYSS ? RGB15(10, 21, 25) : RGB15(25, 21, 22);
    glBegin(GL_QUADS);
    for (int z = 0; z < CHUNK_CELLS; z++)
        for (int x = 0; x < CHUNK_CELLS; x++)
        {
            int bare = chunk->bare[z][x];
            if (!bare)
                continue;
            int32_t dx = eye_x - (x0 + x) * FX_ONE - FX_ONE / 2, dz = eye_z - (z0 + z) * FX_ONE - FX_ONE / 2;
            if (fx_beyond(dx, dz, gfx_sight))
                continue;
            const int32_t facing[4] = { -dz, dx, dz, -dx };
            for (int k = 0; k < 4; k++)
            {
                if (!(bare >> k & 1) || facing[k] < 0)
                    continue;
                int ax, az, atall, bx, bz, btall;
                corner(x0, z0, extra, x + ends[k][0], z + ends[k][1], &ax, &az, &atall);
                corner(x0, z0, extra, x + ends[k][2], z + ends[k][3], &bx, &bz, &btall);
                int shade = (k & 1 ? 20 : k ? 26 : 16);
                // Két sáv magasan, hogy a minta ne nyúljon szét. Lent sötétebb.
                for (int half = 0; half < 2; half++)
                {
                    int low_a = half ? atall / 2 : -500, low_b = half ? btall / 2 : -500;
                    int high_a = half ? atall : atall / 2, high_b = half ? btall : btall / 2;
                    gfx_color(tint, half ? shade : shade * 3 / 4);
                    gfx_uv(TILE_ROCK, 0, 16);
                    glVertex3v16(ax, low_a, az);
                    gfx_uv(TILE_ROCK, 16, 16);
                    glVertex3v16(bx, low_b, bz);
                    gfx_color(tint, half ? shade + 5 : shade);
                    gfx_uv(TILE_ROCK, 16, 0);
                    glVertex3v16(bx, high_b, bz);
                    gfx_uv(TILE_ROCK, 0, 0);
                    glVertex3v16(ax, high_a, az);
                    gfx_count++;
                }
            }
        }
    glEnd();
}
