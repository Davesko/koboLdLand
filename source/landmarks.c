#define GFX_LISTS
#include "landmarks.h"

#include <nds.h>

#include "gfx.h"
#include "regions.h"
#include "story.h"

#define AMBER RGB15(31, 23, 7)
#define LIGHT RGB15(31, 21, 6)
#define STONE RGB15(29, 27, 24)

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

// A dobozok helye legfeljebb 4 mező: ami följebb van, azt feltolt mátrixszal rajzoljuk.
static void raise(int units)
{
    glTranslatef32(0, units * UNIT, 0);
}

static void cathedral(int frame)
{
    // Két gyárkémény a torony, középen a kihűlt láng.
    gfx_box(&(Box){ 0, -8, -20, 92, 150, 110, 32, TILE_ROCK, TILE_WALL, TILE_ROCK }, STONE);
    part(0, -8, 124, 70, 8, 18, 28, TILE_ROCK, STONE);
    for (int s = -1; s <= 1; s += 2)
    {
        part(s * 106, -8, 90, 36, 200, 36, 27, TILE_ROCK, RGB15(28, 24, 21));
        for (int i = 0; i < 3; i++)
            part(s * 108, -8, 30 - i * 54, 16, 110, 10, 14, TILE_ROCK, RGB15(25, 23, 22));
        gfx_box(&(Box){ s * 50, 0, 91, 14, 44, 3, 24, TILE_DOOR, TILE_DOOR, TILE_LOG }, WHITE);
        lit(s * 50, 56, 91, 9, 44, 2, 10, TILE_GEM, s < 0 ? RGB15(10, 25, 31) : RGB15(28, 9, 24));
        lit(s * 106, 96, 127, 9, 38, 1, 10, TILE_PLAIN, LIGHT);
    }
    gfx_box(&(Box){ 0, 0, 92, 24, 62, 4, 22, TILE_DOOR, TILE_DOOR, TILE_LOG }, WHITE);
    lit(0, 72, 91, 32, 60, 3, 18, TILE_GEM, RGB15(31, 15, 5));
    lit(0, 86, 94, 17, 32, 2, 18, TILE_GEM, RGB15(31, 27, 11));
    glPushMatrix();
    raise(140);
    part(0, 0, -20, 102, 74, 118, 3, TILE_ROOF, RGB15(24, 13, 12));
    for (int s = -1; s <= 1; s += 2)
    {
        part(s * 106, 48, 90, 40, 12, 40, 32, TILE_ROCK, RGB15(24, 19, 18));
        part(s * 106, 58, 90, 26, 74, 26, 20, TILE_ROCK, RGB15(27, 17, 14));
    }
    raise(66);
    part(0, 0, -20, 26, 60, 26, 26, TILE_ROCK, STONE);
    // A láng helyén csak derengés maradt.
    int beat = 8 + sinLerp((frame * 160) & 32767) * 3 / FX_ONE;
    lit(0, 62, -20, 17, 66, 17, 0, TILE_FLAME, RGB15(beat + 8, beat, 6));
    glPopMatrix(1);
}

static void arch(int x, int z)
{
    // Az út iránya szerint fordul. A tornyok a két oldalán már állnak.
    bool across = world_ground(x - 1, z) == GROUND_PATH;
    if (across)
        glRotateYi(8192);
    int c = across ? -16 : 16;
    part(c, 66, 0, 62, 22, 15, 30, TILE_ROCK, STONE);
    part(c, 86, 0, 46, 18, 11, 22, TILE_ROCK, RGB15(26, 24, 23));
    for (int s = -1; s <= 1; s += 2)
    {
        part(c + s * 32, 50, 0, 14, 18, 12, 40, TILE_ROCK, STONE);
        part(c + s * 24, 26, 16, 7, 38, 1, 30, TILE_CLOTH, s < 0 ? RGB15(31, 9, 8) : AMBER);
    }
    lit(c, 72, 16, 11, 26, 2, 4, TILE_GEM, AMBER);
}

static void statue(void)
{
    rgb bronze = RGB15(20, 25, 19), dark = RGB15(15, 19, 15);
    part(0, -4, 0, 30, 14, 30, 30, TILE_ROCK, STONE);
    part(0, 10, 0, 23, 22, 23, 28, TILE_ROCK, RGB15(25, 24, 24));
    part(0, 14, 24, 13, 10, 1, 32, TILE_PLATE, AMBER);
    for (int s = -1; s <= 1; s += 2)
    {
        part(s * 8, 32, 0, 6, 22, 7, 30, TILE_PLATE, dark);
        part(s * 24, 98, 2, 12, 9, 3, 6, TILE_PLATE, bronze); // Fül
    }
    part(0, 52, 0, 17, 34, 12, 24, TILE_PLATE, bronze);
    part(0, 84, 2, 18, 28, 16, 28, TILE_PLATE, bronze);
    part(-21, 54, 4, 5, 28, 6, 32, TILE_PLATE, dark);
    part(20, 74, 6, 5, 34, 6, 32, TILE_PLATE, dark);       // Felemelt kar
    part(20, 104, 8, 9, 20, 9, 34, TILE_PLATE, AMBER);     // Korsó
    part(6, 90, 24, 2, 3, 12, 32, TILE_STEM, WHITE);
    lit(6, 90, 37, 2, 3, 2, 32, TILE_PLAIN, RGB15(31, 9, 3));
}

static void fountain(int frame)
{
    part(0, -4, 0, 42, 18, 42, 31, TILE_ROCK, STONE);
    lit(0, 13, 0, 35, 2, 35, 32, TILE_WATER, RGB15(31, 24, 8));
    part(0, 10, 0, 17, 50, 17, 31, TILE_PLANKS, RGB15(28, 20, 12));
    part(0, 18, 0, 18, 4, 18, 32, TILE_PLATE, RGB15(18, 17, 16));
    part(0, 48, 0, 18, 4, 18, 32, TILE_PLATE, RGB15(18, 17, 16));
    part(24, 24, 0, 6, 26, 4, 32, TILE_PLATE, RGB15(20, 18, 16));
    lit(0, 58, 0, 19, 9 + sinLerp((frame * 300) & 32767) * 2 / FX_ONE, 19, 24, TILE_PLAIN, RGB15(31, 30, 25));
    for (int s = -1; s <= 1; s += 2)
        lit(s * 19, 14, s * 7, 3, 40, 5, 26, TILE_WATER, RGB15(31, 25, 9));
}

static void window_row(int y, int z, int gap, int size)
{
    gfx_glow(true);
    for (int s = -1; s <= 1; s += 2)
        part(s * gap, y, z, size, size + 6, 1, 32, TILE_PLAIN, LIGHT);
    gfx_glow(false);
}

static void tall_house(int look, int seed, bool simple)
{
    static const rgb roofs[4] = { RGB15(29, 14, 10), RGB15(14, 21, 28), RGB15(20, 27, 14), RGB15(26, 17, 26) };
    static const rgb walls[3] = { RGB15(31, 27, 21), RGB15(27, 28, 24), RGB15(30, 23, 18) };
    rgb roof = look == MOOD_ICE || look == MOOD_BLACK ? RGB15(16, 25, 31) : look == MOOD_FIRE || look == MOOD_LAVA ? RGB15(28, 12, 7) : roofs[seed & 3];
    rgb wall = walls[seed % 3];
    glRotateZi((seed % 5 - 2) * 70); // Semmi nem függőleges
    if (simple)
    {
        part(0, -8, 0, 37, 90, 35, 32, TILE_WALL, wall);
        part(0, 80, 0, 46, 48, 44, 0, TILE_ROOF, roof);
        return;
    }
    gfx_box(&(Box){ 0, -8, 0, 34, 46, 32, 32, TILE_ROCK, TILE_DOOR, TILE_ROCK }, wall);
    part(0, 36, 1, 39, 4, 37, 32, TILE_LOG, WHITE);
    part(0, 38, 0, 38, 40, 36, 33, TILE_WALL, wall);
    window_row(46, 37, 19, 6);
    part(0, 76, 0, 43, 4, 41, 32, TILE_LOG, WHITE);
    part(0, 80, 0, 46, 48, 44, 4, TILE_ROOF, roof);
    part(22, 88, -10, 6, 38, 6, 34, TILE_ROCK, WHITE);
    lit(0, 88, 34, 6, 12, 8, 32, TILE_PLAIN, LIGHT);
}

static void barrel_house(int seed, bool simple)
{
    glRotateYi((seed % 3 - 1) * 900);
    part(0, -4, 0, 32, 28, 32, 37, TILE_PLANKS, RGB15(28, 20, 13));
    part(0, 24, 0, 37, 34, 37, 27, TILE_PLANKS, RGB15(30, 22, 14));
    if (simple)
        return;
    part(0, 8, 0, 36, 4, 36, 33, TILE_PLATE, RGB15(16, 15, 15));
    part(0, 44, 0, 36, 4, 36, 30, TILE_PLATE, RGB15(16, 15, 15));
    part(0, 57, 0, 32, 5, 32, 30, TILE_LOG, WHITE);
    part(10, 60, -8, 5, 20, 5, 32, TILE_PLATE, RGB15(18, 17, 17));
    gfx_box(&(Box){ 0, -4, 37, 11, 32, 2, 28, TILE_DOOR, TILE_DOOR, TILE_LOG }, WHITE);
    lit(0, 36, 37, 7, 10, 2, 24, TILE_PLAIN, LIGHT);
}

static void boot_house(int seed, bool simple)
{
    static const rgb leathers[3] = { RGB15(27, 16, 9), RGB15(20, 13, 12), RGB15(25, 21, 13) };
    rgb leather = leathers[seed % 3];
    glRotateYi((seed % 4 - 1) * 1200);
    part(0, -4, 10, 28, 7, 42, 32, TILE_BARK, RGB15(14, 9, 7));       // Talp
    part(0, 2, 26, 26, 28, 28, 22, TILE_LEATHER, leather);            // Orr
    part(0, 2, -8, 25, 82, 24, 31, TILE_LEATHER, leather);            // Szár
    part(0, 80, -8, 29, 9, 28, 32, TILE_CLOTH, RGB15(29, 25, 19));
    part(0, 88, -8, 24, 26, 23, 3, TILE_ROOF, RGB15(20, 25, 15));
    if (simple)
        return;
    for (int i = 0; i < 3; i++)
        part(0, 34 + i * 13, 17, 12, 3, 1, 32, TILE_CANVAS, RGB15(31, 28, 20)); // Fűző
    gfx_box(&(Box){ 0, -2, 53, 9, 24, 2, 26, TILE_DOOR, TILE_DOOR, TILE_LOG }, WHITE);
    lit(26, 50, -8, 1, 14, 7, 28, TILE_PLAIN, LIGHT);
    lit(-26, 50, -8, 1, 14, 7, 28, TILE_PLAIN, LIGHT);
}

static void aqueduct(void)
{
    part(0, -6, 0, 11, 118, 11, 25, TILE_ROCK, STONE);
    part(0, 94, 0, 20, 14, 11, 40, TILE_ROCK, RGB15(27, 25, 23));
    part(64, 106, 0, 66, 14, 13, 32, TILE_ROCK, STONE);
    lit(64, 119, 0, 66, 2, 8, 32, TILE_WATER, RGB15(31, 23, 8)); // Sör folyik benne
}

static void ship(int seed, int frame)
{
    rgb sail = seed & 1 ? RGB15(30, 26, 19) : RGB15(27, 14, 12);
    glRotateZi(sinLerp((frame * 120 + seed * 900) & 32767) / 24);
    glRotateXi(sinLerp((frame * 90 + seed * 500) & 32767) / 30);
    part(0, -14, 0, 74, 34, 28, 40, TILE_PLANKS, RGB15(25, 17, 11));
    part(0, 18, 0, 86, 4, 34, 32, TILE_LOG, WHITE);
    part(-68, 20, 0, 26, 24, 32, 34, TILE_PLANKS, RGB15(28, 20, 13));
    part(80, 20, 0, 18, 13, 24, 26, TILE_PLANKS, RGB15(28, 20, 13));
    lit(-96, 28, 0, 1, 9, 15, 32, TILE_PLAIN, LIGHT);
    for (int i = 0; i < 2; i++)
    {
        int x = i ? 38 : -24;
        part(x, 20, 0, 3, 130 - i * 24, 3, 22, TILE_LOG, WHITE);
        part(x + 4, 56, 0, 4, 54 - i * 12, 40 - i * 8, 25, TILE_CANVAS, sail);
        part(x, 52, 0, 2, 4, 44 - i * 8, 32, TILE_LOG, WHITE);
    }
}

static void windmill(int frame)
{
    part(0, -6, 0, 28, 100, 28, 21, TILE_WALL, RGB15(30, 27, 22));
    gfx_box(&(Box){ 0, 0, 27, 9, 28, 2, 28, TILE_DOOR, TILE_DOOR, TILE_LOG }, WHITE);
    lit(0, 48, 23, 6, 12, 2, 30, TILE_PLAIN, LIGHT);
    part(0, 92, 0, 23, 28, 23, 2, TILE_ROOF, RGB15(26, 14, 10));
    glTranslatef32(0, 92 * UNIT, 28 * UNIT);
    glRotateZi((frame * 60) & 32767);
    part(0, -5, 0, 5, 10, 6, 32, TILE_LOG, WHITE);
    for (int i = 0; i < 4; i++)
    {
        part(5, 6, 1, 9, 62, 1, 34, TILE_CANVAS, RGB15(30, 27, 21));
        glRotateZi(8192);
    }
}

static void crane(int seed)
{
    glRotateYi(seed & 1 ? 0 : -1500);
    part(0, -4, 0, 17, 14, 17, 28, TILE_PLANKS, WHITE);
    part(0, 8, 0, 5, 96, 5, 26, TILE_LOG, WHITE);
    part(40, 98, 0, 56, 6, 5, 32, TILE_LOG, WHITE);
    part(-22, 86, 0, 11, 18, 11, 32, TILE_ROCK, STONE);
    part(88, 46, 0, 1, 54, 1, 32, TILE_LOG, RGB15(20, 16, 11));
    part(88, 26, 0, 13, 20, 13, 32, TILE_PLANKS, RGB15(29, 22, 13));
}

// --- Sötét tájak ---------------------------------------------------------------

static void dead_tree(int x, int z, int seed, bool simple)
{
    rgb bark = mood(x, z) == MOOD_NIGHT ? RGB15(14, 11, 18) : RGB15(17, 17, 22);
    glRotateYi(seed * 128);
    part(0, -4, 0, 6, 62, 6, simple ? 0 : 14, TILE_BARK, bark);
    if (simple)
        return;
    for (int s = -1; s <= 1; s += 2)
    {
        glPushMatrix();
        glTranslatef32(0, (34 + s * 7) * UNIT, 0);
        glRotateZi(s * 5200);
        part(0, 0, 0, 3, 42, 3, 8, TILE_BARK, bark);
        glPopMatrix(1);
    }
}

static void eye_flower(int seed, int frame, bool simple)
{
    // Néha pislog.
    bool shut = ((frame + seed * 23) & 255) < 9;
    part(0, 0, 0, 2, 22, 2, 28, TILE_STEM, RGB15(12, 24, 14));
    if (!simple)
        part(0, 1, 0, 11, 4, 11, 10, TILE_LEAVES, RGB15(14, 24, 20));
    part(0, 20, 0, 9, 11, 7, 26, TILE_CAP, seed & 1 ? RGB15(27, 12, 31) : RGB15(12, 22, 31));
    if (simple)
        return;
    lit(0, 22, 7, 6, shut ? 1 : 7, 1, 32, TILE_PLAIN, RGB15(31, 31, 24));
    if (!shut)
        lit(0, 23, 8, 2, 5, 1, 32, TILE_PLAIN, RGB15(4, 2, 6));
}

static void ribs(int seed)
{
    rgb bone = RGB15(29, 28, 23);
    int tall = 70 + seed % 30;
    part(0, -2, 0, 9, 9, 16, 26, TILE_STEM, bone);
    for (int s = -1; s <= 1; s += 2)
    {
        glPushMatrix();
        glTranslatef32(s * 34 * UNIT, 0, 0);
        glRotateZi(s * 700);
        part(0, -4, 0, 6, tall, 6, 24, TILE_STEM, bone);
        glTranslatef32(0, (tall - 8) * UNIT, 0);
        glRotateZi(s * 4700);
        part(0, 0, 0, 5, 38, 5, 8, TILE_STEM, bone);
        glPopMatrix(1);
    }
}

static void spire(int seed, bool simple)
{
    rgb basalt = RGB15(13, 11, 14);
    int tall = 64 + seed % 60;
    glRotateYi(seed * 200);
    part(0, -4, 0, 15, tall, 15, simple ? 0 : 20, TILE_ROCK, basalt);
    if (simple)
        return;
    part(14, -4, 9, 9, tall * 2 / 3, 9, 18, TILE_ROCK, basalt);
    part(-12, -4, -9, 8, tall / 2, 8, 18, TILE_ROCK, basalt);
    lit(0, 8, 14, 3, tall / 2, 2, 8, TILE_LAVA, WHITE);
}

static void lavafall(int frame)
{
    int flow = (frame / 6) % 3;
    part(0, -4, -8, 26, 86, 12, 24, TILE_ROCK, RGB15(14, 11, 13));
    lit(0, -4, 4, 13 + flow, 84, 5, 24, TILE_LAVA, WHITE);
    lit(0, -4, 12, 19 - flow, 9, 8, 22, TILE_LAVA, RGB15(31, 28, 20));
}

static void butt(int seed, int frame)
{
    // Félig szívott csikk, akkora, mint egy fa.
    int tall = 60 + seed % 48;
    glRotateYi(seed * 128);
    glRotateZi((seed % 7 - 3) * 420);
    part(0, -6, 0, 14, 36, 14, 32, TILE_STRAW, RGB15(31, 20, 9));
    part(0, 29, 0, 15, 3, 15, 32, TILE_PLAIN, RGB15(29, 23, 10));
    part(0, 30, 0, 14, tall - 30, 14, 31, TILE_STEM, WHITE);
    part(0, tall, 0, 14, 9, 14, 24, TILE_ASH, WHITE);
    if (seed & 1)
        lit(0, tall - 3, 0, 15, 4, 15, 31, TILE_LAVA,
            sinLerp((frame * 200 + seed * 300) & 32767) > 0 ? WHITE : RGB15(26, 17, 12));
}

static void drift(int seed, int frame)
{
    glTranslatef32(0, (66 + seed % 40) * UNIT + sinLerp((frame * 70 + seed * 700) & 32767) / 5, 0);
    glRotateYi((frame * 8 + seed * 128) & 32767);
    int size = 18 + seed % 14;
    part(0, 0, 0, size, 9, size, 30, TILE_MOSS, RGB15(24, 22, 31));
    glRotateXi(16384);
    part(0, 0, 0, size, size + 8, size, 4, TILE_ROCK, RGB15(20, 17, 27));
}

static void portal(bool ember, int x, int z, int frame)
{
    const Passage *gate = near_gate(x, z + 2);
    bool open = gate && story_open(gate);
    rgb glow = !open ? RGB15(9, 9, 12) : ember ? RGB15(31, 12, 3) : RGB15(22, 13, 31);
    rgb pale = !open ? RGB15(7, 7, 9) : ember ? RGB15(31, 25, 9) : RGB15(17, 27, 31);
    part(0, -4, 0, 46, 12, 20, 30, TILE_ROCK, RGB15(20, 18, 22));
    for (int s = -1; s <= 1; s += 2)
    {
        part(s * 42, 0, 0, 9, 92, 10, 22, TILE_ROCK, RGB15(19, 17, 21));
        part(s * 42, 90, 0, 6, 18, 6, 0, TILE_GEM, pale);
    }
    glTranslatef32(0, 54 * UNIT, 0);
    gfx_glow(true);
    int turn = open ? frame * (ember ? 110 : -70) : 0;
    for (int i = 0; i < 8; i++)
    {
        glPushMatrix();
        glRotateZi((turn + i * 4096) & 32767);
        // A parázs szögletes nyelvekből, a füst gömbölyű foltokból forog.
        if (ember)
            part(0, 24, 0, 8, 18, 5, 6, TILE_LAVA, open ? WHITE : glow);
        else
            part(0, 26, 0, 9, 9, 5, 28, TILE_PLAIN, i & 1 ? glow : pale);
        glPopMatrix(1);
    }
    if (open)
    {
        glPolyFmt(POLY_ALPHA(18) | POLY_CULL_NONE | POLY_ID(12) | POLY_FOG);
        part(0, -25, 0, 25, 50, 1, 32, ember ? TILE_LAVA : TILE_WATER, ember ? RGB15(31, 24, 14) : RGB15(26, 15, 31));
        glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(3) | POLY_FOG);
    }
    gfx_glow(false);
}

// --- Szobák --------------------------------------------------------------------

static void books(int x, int z, int seed)
{
    // Kocsmában üveg, máshol könyv és számla áll a polcon.
    int room = room_index(x, z);
    bool bottles = room == ROOM_TAVERN || room == ROOM_SHIPBAR || room == ROOM_TOBACCO;
    static const rgb covers[4] = { RGB15(27, 9, 8), RGB15(9, 17, 26), RGB15(28, 23, 9), RGB15(12, 22, 12) };
    if (room == ROOM_ARCHIVE && z % 32 != ROOM_TOP % 32)
        part(0, 0, 0, 16, 84, 9, 32, TILE_LOG, RGB15(24, 18, 14));
    else
        part(0, 0, -4, 16, 84, 9, 32, TILE_LOG, RGB15(26, 20, 15));
    for (int i = 0; i < 3; i++)
    {
        int y = 10 + i * 25;
        rgb color = bottles ? gfx_mix(covers[(seed + i) & 3], WHITE, 8) : covers[(seed + i * 3) & 3];
        if (bottles)
            lit((seed + i) % 3 * 7 - 7, y, 6, 3, 14, 2, 16, TILE_GEM, color);
        part(bottles ? 9 - (seed + i) % 3 * 6 : 0, y, 6, bottles ? 3 : 14, 14 + (seed + i) % 5, 4, bottles ? 16 : 31,
             TILE_PLAIN, color);
    }
}

static void bed(int seed)
{
    part(0, 0, 0, 15, 11, 26, 32, TILE_PLANKS, WHITE);
    part(0, 10, 4, 15, 7, 22, 29, TILE_CLOTH, seed & 1 ? RGB15(29, 7, 13) : RGB15(20, 8, 24));
    part(0, 11, -18, 12, 7, 6, 26, TILE_SNOW, WHITE);
    part(0, 0, -26, 16, 34, 2, 28, TILE_PLANKS, RGB15(24, 16, 12));
}

static void roulette(int frame)
{
    part(0, 0, 0, 9, 16, 9, 22, TILE_LOG, WHITE);
    part(0, 15, 0, 27, 6, 27, 31, TILE_PLANKS, RGB15(22, 11, 7));
    glTranslatef32(0, 21 * UNIT, 0);
    glRotateYi((frame * 90) & 32767);
    part(0, 0, 0, 21, 3, 21, 30, TILE_PLAIN, RGB15(30, 4, 5)); // Csak piros
    part(0, 3, 0, 4, 9, 4, 8, TILE_PLATE, AMBER);
    lit(15, 3, 0, 2, 3, 2, 32, TILE_PLAIN, WHITE);
}

static void telescope(int frame)
{
    part(0, 0, 0, 26, 8, 26, 28, TILE_ROCK, WHITE);
    part(0, 6, 0, 8, 34, 8, 22, TILE_PLATE, RGB15(27, 21, 10));
    glTranslatef32(0, 42 * UNIT, 0);
    glRotateYi(sinLerp((frame * 14) & 32767));
    glRotateXi(-5000);
    part(0, -26, 0, 9, 40, 9, 34, TILE_PLATE, RGB15(29, 22, 9));
    part(0, 12, 0, 12, 46, 12, 34, TILE_PLATE, RGB15(24, 18, 9));
    lit(0, 57, 0, 11, 2, 11, 32, TILE_GEM, RGB15(13, 27, 31));
}

static void altar(void)
{
    part(0, 0, 0, 42, 7, 27, 30, TILE_ROCK, STONE);
    part(0, 6, 0, 30, 8, 18, 30, TILE_ROCK, STONE);
    part(0, 13, 0, 17, 22, 10, 28, TILE_ROCK, RGB15(27, 21, 17));
    // Az üres foglalat, ahol a Lángmag volt.
    part(0, 34, 0, 13, 5, 10, 34, TILE_PLATE, AMBER);
    lit(0, 39, 0, 4, 11, 4, 0, TILE_GEM, RGB15(15, 11, 13));
    for (int s = -1; s <= 1; s += 2)
    {
        part(s * 30, 7, 6, 3, 34, 3, 26, TILE_PLATE, AMBER);
        lit(s * 30, 41, 6, 3, 9, 3, 0, TILE_FLAME, WHITE);
        part(s * 24, 0, -24, 5, 100, 5, 28, TILE_PLATE, RGB15(23, 19, 13)); // Orgonasípok
        part(s * 12, 0, -24, 5, 116, 5, 28, TILE_PLATE, RGB15(28, 22, 13));
    }
}

static bool draw_inside(PropId prop, int x, int z, int seed, int frame)
{
    int room = room_index(x, z);
    switch (prop)
    {
        case PROP_BAR:
            part(0, 0, 0, 16, 24, 9, 32, room == ROOM_VELVET ? TILE_CLOTH : TILE_PLANKS,
                 room == ROOM_VELVET ? RGB15(25, 5, 10) : RGB15(27, 20, 14));
            part(0, 23, 1, 17, 4, 12, 32, TILE_LOG, WHITE);
            if (seed % 3 == 0)
                part(seed % 7 - 3, 27, 2, 3, 7, 3, 34, TILE_ORE, AMBER);
            break;
        case PROP_BOOKS: books(x, z, seed); break;
        case PROP_HEARTH:
            part(0, -2, -6, 24, 74, 11, 24, TILE_ROCK, RGB15(26, 23, 22));
            part(0, 0, 5, 13, 24, 2, 28, TILE_DARK, WHITE);
            part(0, 26, 4, 21, 5, 9, 32, TILE_LOG, WHITE);
            lit(0, 1, 7, 9, 13 + sinLerp((frame * 700 + seed * 99) & 32767) * 4 / FX_ONE, 3, 4, TILE_FLAME, WHITE);
            break;
        case PROP_CHANDELIER:
            part(0, 84, 0, 1, 36, 1, 32, TILE_PLATE, RGB15(17, 14, 11));
            part(0, 82, 0, 21, 3, 21, 32, TILE_LOG, WHITE);
            for (int i = 0; i < 4; i++)
                lit(i & 1 ? 17 : -17, 85, i & 2 ? 17 : -17, 2, 8, 2, 4, TILE_PLAIN,
                    room == ROOM_BALLROOM ? RGB15(16, 28, 31) : AMBER);
            break;
        case PROP_ALTAR: altar(); break;
        case PROP_PEW:
            part(0, 0, 0, 16, 11, 7, 32, TILE_PLANKS, RGB15(25, 17, 12));
            part(0, 10, 6, 16, 15, 2, 32, TILE_PLANKS, RGB15(22, 15, 11));
            break;
        case PROP_COLUMN:
            part(0, 0, 0, 14, 8, 14, 28, TILE_ROCK, STONE);
            part(0, 8, 0, 9, 104, 9, 30, TILE_ROCK, STONE);
            part(0, 110, 0, 10, 10, 10, 46, TILE_ROCK, STONE);
            lit(0, 58, 10, 3, 9, 3, 8, TILE_GEM, room == ROOM_BALLROOM ? RGB15(14, 27, 31) : AMBER);
            break;
        case PROP_ROULETTE: roulette(frame); break;
        case PROP_SLOTS:
            part(0, 0, 0, 13, 44, 9, 30, TILE_PLATE, RGB15(28, 7, 6));
            for (int i = -1; i <= 1; i++)
                lit(i * 7, 24, 9, 3, 8, 1, 32, TILE_PLAIN,
                    ((frame >> 4) + i + seed) % 3 ? RGB15(31, 27, 9) : RGB15(31, 6, 5));
            part(15, 20, 0, 1, 18, 1, 32, TILE_PLATE, WHITE);
            lit(0, 44, 0, 5, 6, 5, 12, TILE_GEM, (frame + seed * 7) & 16 ? AMBER : RGB15(20, 6, 5));
            break;
        case PROP_CURTAIN:
            part(0, 0, 0, 16, 106, 3 + (x & 1) * 2, 32, TILE_CLOTH,
                 room == ROOM_BALLROOM ? RGB15(13, 20, 29) : room == ROOM_TAVERN ? RGB15(27, 11, 7) : RGB15(24, 4, 10));
            break;
        case PROP_STOOL:
            part(0, 0, 0, 3, 11, 3, 30, TILE_LOG, WHITE);
            part(0, 11, 0, 8, 3, 8, 30, TILE_LEATHER, RGB15(29, 11, 9));
            break;
        case PROP_PLANT:
            part(0, 0, 0, 8, 12, 8, 38, TILE_ROCK, RGB15(30, 17, 11));
            part(0, 12, 0, 13, 26, 13, 10, TILE_LEAVES, RGB15(20, 31, 18));
            break;
        case PROP_ANVIL:
            part(0, 0, 0, 10, 14, 9, 28, TILE_LOG, WHITE);
            part(0, 14, 0, 7, 6, 6, 40, TILE_PLATE, RGB15(18, 18, 21));
            part(2, 20, 0, 17, 7, 8, 32, TILE_PLATE, RGB15(21, 21, 25));
            lit(-3, 27, 0, 8, 2, 2, 32, TILE_LAVA, WHITE);
            break;
        case PROP_TELESCOPE: telescope(frame); break;
        case PROP_CART:
            part(0, 5, 0, 17, 19, 14, 37, TILE_PLATE, RGB15(20, 17, 16));
            part(0, 23, 0, 16, 9, 13, 14, TILE_ORE, WHITE);
            for (int s = -1; s <= 1; s += 2)
            {
                part(0, 0, s * 9, 30, 2, 1, 32, TILE_PLATE, RGB15(20, 20, 22));
                part(s * 10, 0, 13, 4, 8, 1, 32, TILE_LOG, RGB15(16, 13, 12));
            }
            break;
        case PROP_BED: bed(seed); break;
        case PROP_RUG:
            part(0, 0, 0, 16, 1, 16, 32, TILE_CLOTH,
                 room == ROOM_BALLROOM ? ((x + z) & 1 ? RGB15(13, 24, 31) : RGB15(27, 30, 31))
                 : room == ROOM_CASINO ? RGB15(8, 21, 12) : (x + z) & 1 ? RGB15(27, 8, 9) : RGB15(24, 6, 8));
            break;
        case PROP_TUB:
            part(0, 0, 0, 23, 20, 18, 36, TILE_PLANKS, RGB15(29, 23, 17));
            lit(0, 18, 0, 22, 2, 17, 32, TILE_WATER, RGB15(29, 18, 27));
            lit(6, 20, 3, 8, 5, 7, 14, TILE_SMOKE, WHITE);
            break;
        default: return false;
    }
    return true;
}

bool landmark_draw(PropId prop, int x, int z, int seed, int frame, bool simple)
{
    switch (prop)
    {
        case PROP_SOLID: break;
        case PROP_CATHEDRAL: cathedral(frame); break;
        case PROP_ARCH: arch(x, z); break;
        case PROP_STATUE: statue(); break;
        case PROP_FOUNTAIN: fountain(frame); break;
        case PROP_TALL_HOUSE: tall_house(mood(x, z), seed, simple); break;
        case PROP_BARREL_HOUSE: barrel_house(seed, simple); break;
        case PROP_BOOT_HOUSE: boot_house(seed, simple); break;
        case PROP_AQUEDUCT: aqueduct(); break;
        case PROP_SHIP: ship(seed, frame); break;
        case PROP_WINDMILL: windmill(frame); break;
        case PROP_CRANE: crane(seed); break;
        case PROP_DEAD_TREE: dead_tree(x, z, seed, simple); break;
        case PROP_EYE_FLOWER: eye_flower(seed, frame, simple); break;
        case PROP_RIBS: ribs(seed); break;
        case PROP_SPIRE: spire(seed, simple); break;
        case PROP_VENT:
            part(0, -4, 0, 19, 16, 19, 16, TILE_ROCK, RGB15(17, 13, 14));
            lit(0, 10, 0, 7, 3, 7, 26, TILE_LAVA, WHITE);
            break;
        case PROP_LAVAFALL: lavafall(frame); break;
        case PROP_BUTT: butt(seed, frame); break;
        case PROP_DRIFT: drift(seed, frame); break;
        case PROP_SMOKE_GATE: portal(false, x, z, frame); break;
        case PROP_EMBER_GATE: portal(true, x, z, frame); break;
        default: return draw_inside(prop, x, z, seed, frame);
    }
    return true;
}
