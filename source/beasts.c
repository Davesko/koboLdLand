#include "beasts.h"

#include "gfx.h"
#include "pets.h"

#define SKIN RGB15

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

static void eyes(int side, int y, int z, int size, rgb color)
{
    for (int i = -1; i <= 1; i += 2)
        lit(i * side, y, z, 1, size, size, 32, TILE_PLAIN, color);
}

// Négy láb, átlósan lépnek.
static void legs(int side, int front, int height, int size, int step, int tile, rgb color)
{
    for (int i = -1; i <= 1; i += 2)
        for (int k = -1; k <= 1; k += 2)
            part(i * side, 0, k * front + i * k * step, size, height, size, 26, tile, color);
}

static void saddle(int y, int z, int wide)
{
    part(0, y, z, wide, 3, 7, 30, TILE_LEATHER, SKIN(28, 14, 8));
    part(0, y + 2, z - 6, wide - 1, 4, 2, 24, TILE_LEATHER, SKIN(31, 20, 8));
}

// Szárny két részből: a külső fele később csap.
static void wings(int x, int y, int z, int inner, int outer, int depth, int angle, int bend, int tile, rgb color, rgb tip)
{
    for (int i = -1; i <= 1; i += 2)
    {
        glPushMatrix();
        glTranslatef32(i * x * UNIT, y * UNIT, z * UNIT);
        glRotateZi(i * angle);
        part(i * inner, 0, 0, inner, 2, depth, 30, tile, color);
        glTranslatef32(i * inner * 2 * UNIT, 0, 0);
        glRotateZi(i * bend);
        part(i * outer, 0, -3, outer, 1, depth - 4, 22, tile, tip);
        glPopMatrix(1);
    }
}

static void boar(int step, int frame)
{
    rgb fur = SKIN(18, 12, 9), dark = SKIN(10, 7, 6);
    legs(7, 11, 10, 3, step, TILE_HAIR, dark);
    part(0, 8, -1, 11, 15, 18, 26, TILE_HAIR, fur);
    part(0, 21, 3, 3, 6, 14, 12, TILE_HAIR, dark); // Sörény
    part(0, 8, 21, 8, 13, 8, 24, TILE_HAIR, fur);
    part(0, 9, 30, 4, 6, 4, 30, TILE_PLAIN, SKIN(27, 17, 16));
    for (int i = -1; i <= 1; i += 2)
    {
        part(i * 6, 9, 29, 1, 9, 1, 6, TILE_PLAIN, SKIN(31, 30, 24));
        part(i * 7, 20, 18, 2, 6, 2, 0, TILE_HAIR, dark);
    }
    part(0, 14 + sinLerp(frame * 500 & 32767) / FX_ONE, -20, 1, 7, 2, 16, TILE_HAIR, dark);
    eyes(8, 16, 24, 2, SKIN(31, 24, 5));
    saddle(22, -3, 9);
}

static void gander(int step, bool afloat, int frame)
{
    rgb beak = SKIN(31, 16, 3), down = SKIN(30, 30, 28);
    int nod = sinLerp(frame * 260 & 32767) * 2 / FX_ONE;
    if (!afloat)
        for (int i = -1; i <= 1; i += 2)
            part(i * 6, 0, i * step, 3, 13, 4, 20, TILE_PLAIN, beak);
    part(0, 11, -2, 13, 18, 19, 22, TILE_SNOW, down);
    part(0, 17, -22, 7, 8, 6, 12, TILE_SNOW, down);
    for (int i = -1; i <= 1; i += 2)
        part(i * 14, 15, -3, 2, 10, 13, 20, TILE_SNOW, SKIN(24, 25, 26));
    part(0, 24, 15, 4, 27, 4, 26, TILE_SNOW, down);
    part(0, 49 + nod, 18, 6, 9, 8, 24, TILE_SNOW, down);
    part(0, 50 + nod, 28, 3, 3, 6, 18, TILE_PLAIN, beak);
    eyes(6, 53 + nod, 21, 2, SKIN(2, 3, 5));
    part(0, 38, 15, 5, 3, 5, 32, TILE_LEATHER, SKIN(31, 6, 5)); // Kantár
    saddle(28, -3, 9);
}

static void lizard(int step, int frame)
{
    rgb scale = SKIN(12, 21, 11), plate = SKIN(21, 24, 14);
    int sway = sinLerp(frame * 300 & 32767) * 4 / FX_ONE;
    legs(12, 13, 8, 4, step, TILE_SKIN, SKIN(8, 15, 8));
    part(0, 6, 0, 13, 13, 20, 26, TILE_SKIN, scale);
    for (int k = -1; k <= 1; k += 2)
        part(0, 18, k * 14, 9, 6, 4, 8, TILE_ROCK, plate);
    part(0, 8, 26, 9, 11, 9, 24, TILE_SKIN, scale);
    part(0, 8, 37, 7, 6, 5, 26, TILE_SKIN, scale);
    part(0, 19, 25, 7, 5, 4, 4, TILE_ROCK, plate);
    part(sway / 2, 7, -26, 7, 8, 9, 26, TILE_SKIN, scale);
    part(sway, 6, -40, 4, 5, 8, 22, TILE_SKIN, scale);
    part(sway, 5, -51, 6, 8, 5, 20, TILE_ROCK, plate); // Buzogányfarok
    eyes(9, 14, 29, 2, SKIN(31, 27, 4));
    saddle(18, 0, 10);
}

static void stag(int step, int frame)
{
    rgb haze = SKIN(18, 22, 28), pale = SKIN(26, 28, 31);
    legs(6, 12, 21, 2, step, TILE_SNOW, haze);
    part(0, 20, 0, 9, 14, 17, 27, TILE_SNOW, haze);
    part(0, 28, 17, 5, 18, 6, 24, TILE_SNOW, haze);
    part(0, 43, 21, 5, 8, 8, 24, TILE_SNOW, pale);
    part(0, 44, 30, 3, 4, 4, 26, TILE_SNOW, haze);
    for (int i = -1; i <= 1; i += 2)
    {
        lit(i * 6, 50, 17, 1, 19, 1, 12, TILE_GEM, SKIN(17, 31, 29)); // Agancs
        lit(i * 11, 57, 17, 5, 2, 1, 20, TILE_GEM, SKIN(17, 31, 29));
        lit(i * 14, 59, 17, 1, 11, 1, 6, TILE_GEM, SKIN(17, 31, 29));
    }
    for (int k = 0; k < 3; k++) // Füstcsóva farok helyett
    {
        int lift = sinLerp((frame * 420 + k * 7000) & 32767) * 3 / FX_ONE;
        part(lift, 27 + k * 3 + lift, -19 - k * 8, 6 - k, 8, 5, 18, TILE_SNOW, gfx_mix(haze, WHITE, 8 + k * 6));
    }
    eyes(6, 46, 24, 2, SKIN(12, 31, 30));
    saddle(33, -2, 8);
}

static void owl(int step, bool aloft, int flap, int frame)
{
    rgb down = SKIN(21, 15, 11), pale = SKIN(29, 25, 19);
    int turn = aloft ? 0 : sinLerp(frame * 120 & 32767) * 3 / FX_ONE;
    for (int i = -1; i <= 1; i += 2)
        part(i * 6, aloft ? 4 : 0, aloft ? -8 : i * step, 3, 9, 4, 22, TILE_PLAIN, SKIN(29, 20, 7));
    part(0, 7, -3, 13, 24, 17, 24, TILE_STRAW, down);
    part(0, 9, 13, 9, 17, 3, 22, TILE_STRAW, pale);
    part(0, 12, -23, 9, 4, 8, 24, TILE_STRAW, down);
    part(turn, 27, 14, 12, 15, 10, 26, TILE_STRAW, down);
    for (int i = -1; i <= 1; i += 2)
    {
        part(turn + i * 6, 30, 24, 5, 9, 1, 28, TILE_PLAIN, pale);
        lit(turn + i * 6, 32, 25, 3, 5, 1, 32, TILE_PLAIN, SKIN(31, 26, 3));
        part(turn + i * 6, 33, 26, 1, 3, 1, 32, TILE_PLAIN, SKIN(2, 2, 3));
        part(turn + i * 9, 41, 13, 2, 7, 2, 0, TILE_STRAW, down);
    }
    part(turn, 29, 26, 2, 4, 2, 10, TILE_PLAIN, SKIN(30, 19, 4));
    if (aloft)
        wings(11, 27, -2, 14, 15, 13, flap, flap / 2, TILE_STRAW, down, pale);
    else
        for (int i = -1; i <= 1; i += 2)
            part(i * 15, 9, -5, 2, 20, 14, 22, TILE_STRAW, SKIN(17, 12, 9));
    saddle(30, -5, 9);
}

static void roc(int step, bool aloft, int flap, int frame)
{
    rgb storm = SKIN(9, 12, 22), edge = SKIN(20, 27, 31);
    int spark = frame >> 3 & 3;
    for (int i = -1; i <= 1; i += 2)
        part(i * 6, aloft ? 4 : 0, aloft ? -10 : i * step, 2, 13, 3, 22, TILE_PLAIN, SKIN(28, 22, 9));
    part(0, 12, -2, 11, 17, 20, 23, TILE_HAIR, storm);
    part(0, 20, 17, 6, 17, 7, 24, TILE_HAIR, storm);
    part(0, 34, 21, 7, 10, 9, 24, TILE_HAIR, edge);
    part(0, 34, 32, 3, 6, 6, 10, TILE_PLAIN, SKIN(31, 23, 5));
    for (int k = 0; k < 3; k++) // Bóbita
        lit(0, 43 + k, 17 - k * 5, 1, 9 - k * 2, 2, 4, TILE_GEM, k == spark ? WHITE : SKIN(18, 26, 31));
    for (int i = -1; i <= 1; i++)
        part(i * 7, 17, -29, 3, 2, 13, 26, TILE_HAIR, i ? storm : edge);
    eyes(7, 38, 24, 2, SKIN(24, 31, 31));
    if (aloft)
        wings(9, 27, 0, 17, 19, 12, flap, flap * 2 / 3, TILE_HAIR, storm, edge);
    else
        for (int i = -1; i <= 1; i += 2)
            part(i * 13, 15, -7, 2, 14, 18, 18, TILE_HAIR, SKIN(6, 9, 17));
    saddle(28, -4, 8);
}

static void dragon(int step, bool aloft, int flap, int frame)
{
    rgb tar = SKIN(9, 6, 9), belly = SKIN(24, 10, 4), wing = SKIN(23, 6, 5);
    int sway = sinLerp(frame * 260 & 32767) * 5 / FX_ONE;
    if (aloft)
        for (int i = -1; i <= 1; i += 2)
            for (int k = -1; k <= 1; k += 2)
                part(i * 9, 7, k * 12 - 4, 3, 8, 5, 22, TILE_SKIN, tar);
    else
        legs(10, 13, 14, 4, step, TILE_SKIN, tar);
    part(0, 11, 0, 12, 19, 21, 24, TILE_SKIN, tar);
    lit(0, 10, 2, 8, 3, 17, 30, TILE_LAVA, belly);
    part(0, 21, 21, 7, 15, 8, 24, TILE_SKIN, tar);
    part(0, 31, 28, 6, 13, 7, 25, TILE_SKIN, tar);
    part(0, 40, 35, 7, 9, 11, 25, TILE_SKIN, tar);
    lit(0, 39, 42, 4, 2, 5, 32, TILE_LAVA, WHITE); // Parázsló száj
    for (int i = -1; i <= 1; i += 2)
        part(i * 5, 48, 28, 2, 10, 2, 4, TILE_BLADE, SKIN(27, 24, 20));
    for (int k = 0; k < 3; k++)
        part(0, 29 - k * 3, -8 - k * 9, 2, 7 - k, 3, 0, TILE_ROCK, belly);
    part(sway / 2, 14, -29, 7, 11, 10, 25, TILE_SKIN, tar);
    part(sway, 14, -47, 4, 7, 10, 24, TILE_SKIN, tar);
    lit(sway * 3 / 2, 13, -61, 5, 9, 5, 6, TILE_LAVA, SKIN(31, 20, 10));
    eyes(7, 44, 38, 2, SKIN(31, 25, 3));
    if (aloft)
        wings(10, 27, 1, 19, 22, 15, flap, flap * 2 / 3, TILE_LEATHER, wing, SKIN(29, 11, 5));
    else
        for (int i = -1; i <= 1; i += 2) // Összecsukva feláll
            part(i * 14, 20, -8, 2, 25, 14, 12, TILE_LEATHER, wing);
    saddle(29, 4, 8);
}

static void moth(int frame)
{
    int flap = sinLerp(frame * 2600 & 32767) * 5000 / FX_ONE;
    glTranslatef32(0, (26 + sinLerp(frame * 400 & 32767) * 3 / FX_ONE) * UNIT, 0);
    part(0, 0, 0, 3, 6, 6, 24, TILE_HAIR, SKIN(27, 23, 17));
    lit(0, 0, -7, 3, 5, 4, 20, TILE_PLAIN, SKIN(31, 28, 10)); // Lámpás
    wings(2, 4, 0, 4, 3, 6, flap, flap / 2, TILE_CLOTH, SKIN(31, 25, 17), SKIN(31, 17, 12));
    eyes(3, 3, 5, 2, SKIN(3, 4, 6));
}

static void cub(rgb coat, rgb dark, rgb tail, int tail_size, int step)
{
    legs(3, 6, 6, 1, step, TILE_HAIR, dark);
    part(0, 5, 0, 4, 7, 9, 27, TILE_HAIR, coat);
    part(0, 8, 10, 5, 8, 5, 26, TILE_HAIR, coat);
    part(0, 8, 16, 2, 4, 3, 26, TILE_HAIR, dark);
    for (int i = -1; i <= 1; i += 2)
        part(i * 3, 15, 9, 2, 5, 1, 2, TILE_HAIR, dark);
    part(0, 8, -11, tail_size, tail_size * 2, 5, 18, TILE_HAIR, tail);
    eyes(5, 11, 12, 1, SKIN(31, 27, 4));
}

static void turtle(int step)
{
    rgb skin = SKIN(17, 22, 10);
    legs(8, 7, 4, 2, step, TILE_SKIN, skin);
    part(0, 3, 0, 10, 7, 11, 24, TILE_ROCK, SKIN(14, 18, 9));
    part(0, 9, -1, 6, 8, 6, 32, TILE_PLAIN, SKIN(30, 26, 20)); // A háza szó szerint ház
    part(0, 17, -1, 8, 7, 8, 0, TILE_CLOTH, SKIN(30, 7, 5));
    part(0, 9, 5, 2, 5, 1, 32, TILE_BARK, WHITE);
    part(0, 5, 13, 4, 6, 4, 26, TILE_SKIN, skin);
    eyes(4, 8, 15, 1, SKIN(2, 3, 3));
}

static void magpie(int frame)
{
    int flap = sinLerp(frame * 1500 & 32767) * 4200 / FX_ONE;
    rgb black = SKIN(4, 5, 9);
    glTranslatef32(0, (30 + sinLerp(frame * 500 & 32767) * 2 / FX_ONE) * UNIT, 0);
    part(0, 0, 0, 4, 6, 7, 24, TILE_HAIR, SKIN(30, 30, 31));
    part(0, 4, 6, 3, 6, 4, 26, TILE_HAIR, black);
    part(0, 5, 11, 1, 2, 3, 12, TILE_PLAIN, SKIN(20, 20, 22));
    part(0, 2, -12, 2, 2, 8, 24, TILE_HAIR, SKIN(6, 13, 20));
    lit(0, 1, 13, 2, 3, 1, 32, TILE_PLAIN, SKIN(31, 26, 4)); // Lopott garas
    wings(3, 5, 0, 5, 4, 5, flap, flap / 2, TILE_HAIR, black, SKIN(28, 29, 31));
    eyes(3, 7, 7, 1, SKIN(31, 31, 31));
}

static void mole(int step, int frame)
{
    rgb fur = SKIN(11, 9, 12), pink = SKIN(31, 19, 19);
    int sniff = sinLerp(frame * 1400 & 32767) / FX_ONE;
    part(0, 1, 0, 7, 9, 10, 23, TILE_HAIR, fur);
    part(0, 3, 11, 4, 5, 4, 22, TILE_HAIR, fur);
    part(0, 4 + sniff, 16, 2, 3, 2, 26, TILE_PLAIN, pink);
    for (int i = -1; i <= 1; i += 2)
        part(i * 8, 0, 6 + i * step, 3, 3, 5, 26, TILE_PLAIN, pink);
    part(0, 9, 5, 6, 4, 6, 18, TILE_PLATE, SKIN(31, 25, 6)); // Bányászsisak
    lit(0, 10, 11, 2, 3, 1, 32, TILE_PLAIN, WHITE);
}

static void ghost(int frame)
{
    rgb mist = SKIN(13, 12, 24);
    int sway = sinLerp(frame * 420 & 32767) * 2 / FX_ONE;
    glTranslatef32(0, (15 + sinLerp(frame * 350 & 32767) * 3 / FX_ONE) * UNIT, 0);
    part(sway, 0, 0, 3, 8, 3, 50, TILE_SNOW, mist);
    part(0, 7, 0, 7, 13, 7, 22, TILE_SNOW, gfx_mix(mist, WHITE, 5));
    eyes(3, 12, 7, 3, SKIN(23, 31, 31));
}

bool beast_floats(int pet)
{
    return pet == PET_MOTH || pet == PET_MAGPIE || pet == PET_GHOST;
}

void beast_draw(int animal, int32_t x, int32_t y, int32_t z, int16_t yaw, int16_t stride,
                int moving, bool aloft, int frame)
{
    int step = fx_mul(sinLerp(stride), moving * FX_ONE / 6) / FX_ONE;
    // Siklik, és közben nagyokat csap. Emelkedve sűrűbben is látszik.
    int flap = sinLerp(frame * 750 & 32767) * 3600 / FX_ONE - 500;
    glPushMatrix();
    gfx_translate(x, y, z);
    glRotateYi(yaw);
    if (animal >> 4)
        glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(7) | POLY_FOG);
    else
        glPolyFmt(POLY_ALPHA(animal == PET_GHOST ? 20 : 31) | POLY_CULL_BACK | POLY_ID(8) | POLY_FOG);
    switch (animal >> 4)
    {
        case MOUNT_BOAR:   boar(step, frame); break;
        case MOUNT_GANDER: gander(step, y <= FX(-0.3), frame); break;
        case MOUNT_LIZARD: lizard(step, frame); break;
        case MOUNT_STAG:   stag(step, frame); break;
        case MOUNT_OWL:    owl(step, aloft, flap, frame); break;
        case MOUNT_ROC:    roc(step, aloft, flap, frame); break;
        case MOUNT_DRAGON: dragon(step, aloft, flap, frame); break;
    }
    switch (animal >> 4 ? 0 : animal)
    {
        case PET_MOTH:   moth(frame); break;
        case PET_WOLF:   cub(SKIN(20, 21, 24), SKIN(12, 13, 16), SKIN(20, 21, 24), 2, step / 2); break;
        case PET_FOX:    cub(SKIN(30, 15, 5), SKIN(9, 6, 7), SKIN(27, 26, 29), 4, step / 2); break;
        case PET_TURTLE: turtle(step / 2); break;
        case PET_MAGPIE: magpie(frame); break;
        case PET_MOLE:   mole(step / 2, frame); break;
        case PET_GHOST:  ghost(frame); break;
    }
    glPopMatrix(1);
}
