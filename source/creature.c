#define GFX_LISTS
#include "creature.h"

#include <stdlib.h>

#include "effects.h"
#include "fauna.h"
#include "gfx.h"
#include "glide.h"
#include "ground.h"
#include "hall_draw.h"
#include "mini_draw.h"
#include "packs.h"
#include "regions.h"
#include "spells.h"
#include "feats.h"
#include "world.h"

#define SOLID (POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(5) | POLY_FOG)

#define FADED (POLY_ALPHA(9) | POLY_CULL_BACK | POLY_ID(10) | POLY_FOG)

#define YELLOW RGB15(31, 27, 4)
#define RED    RGB15(31, 4, 3)
#define PURPLE RGB15(24, 8, 31)

static rgb signal_color(int attack)
{
    return attack == ATTACK_RED ? RED : attack == ATTACK_PURPLE ? PURPLE : YELLOW;
}

// A rajta lévő hatás színe: találatkor fehér, lassítva kék, mérgezve zöld.
static rgb tint;
static int tinted;

static void plain(int x, int y, int z, int w, int h, int d, int top, rgb color)
{
    if (tinted)
        color = gfx_mix(color, tint, tinted);
    gfx_box(&(Box){ x, y, z, w, h, d, top, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN }, color);
}

void creature_part(int x, int y, int z, int w, int h, int d, int top, rgb color) { plain(x, y, z, w, h, d, top, color); }

static void eyes(int side, int y, int z, int size, rgb color)
{
    gfx_glow(true);
    for (int i = -1; i <= 1; i += 2)
        plain(i * side, y, z, size, size + 1, 1, 32, color);
    gfx_glow(false);
}

// Ugyanaz, mintás felülettel: bunda, páncél, kő.
static void hide(int x, int y, int z, int w, int h, int d, int top, int tile, rgb color)
{
    if (tinted)
        color = gfx_mix(color, tint, tinted);
    gfx_box(&(Box){ x, y, z, w, h, d, top, tile, tile, tile }, color);
}

static void slime(bool warning, int frame)
{
    // Lélegzik, ütés előtt összehúzza magát.
    int wave = sinLerp((frame * 500) & 32767) * 2 / FX_ONE;
    int flat = warning ? 4 : wave;
    rgb color = warning ? RGB15(28, 24, 6) : RGB15(12, 28, 12), light = gfx_mix(color, WHITE, 6), deep = gfx_mix(color, 0, 8);
    plain(0, 0, 0, 16 + flat, 2, 16 + flat, 28, deep); // Tócsa, amiben ül
    plain(0, 1, 0, 13 + flat, 8 - flat, 13 + flat, 29, color);
    plain(0, 9 - flat, 0, 12 + flat, 6, 12 + flat, 20, light);
    plain(0, 15 - flat, -1, 7 + flat, 2, 7 + flat, 20, gfx_mix(color, WHITE, 12));
    gfx_glow(true);
    plain(-6, 13 - flat, 7, 2, 2, 2, 20, WHITE); // Csillogás
    gfx_glow(false);
    plain(9, 2, 12 + flat, 2, 4, 2, 12, light); // Lecsorgó cseppek
    plain(-10, 1, 12 + flat, 2, 6, 2, 12, light);
    plain(0, 3 - flat / 2, 13 + flat, 4, 2, 1, 32, warning ? RGB15(20, 3, 3) : RGB15(4, 11, 4)); // Száj
    eyes(6, 7 - flat / 2, 13 + flat, 3, WHITE);
    for (int i = -1; i <= 1; i += 2)
        plain(i * 6 + (warning ? -i : 0), 7 - flat / 2, 14 + flat, 1, 3, 1, 32, warning ? RED : RGB15(3, 5, 3));
}

static void wolf(rgb coat, bool warning, int frame)
{
    int step = sinLerp((frame * 1600) & 32767) * 4 / FX_ONE, wag = sinLerp((frame * 900) & 32767) * 3 / FX_ONE;
    rgb fur = warning ? RGB15(28, 20, 8) : coat;
    rgb dark = gfx_mix(fur, 0, 11), pale = gfx_mix(fur, WHITE, 11);
    for (int i = -1; i <= 1; i += 2)
    {
        hide(i * 4, 3, 9 + i * step, 2, 8, 2, 38, TILE_STRANDS, dark);
        hide(i * 5, 3, -9 - i * step, 2, 9, 3, 32, TILE_STRANDS, dark);
        plain(i * 4, 0, 10 + i * step, 2, 3, 3, 28, pale); // Mancs
        plain(i * 5, 0, -8 - i * step, 2, 3, 3, 28, pale);
        plain(i * 4, 25, 13, 2, 6, 2, 0, dark); // Fül
        plain(i * 2, 13, 25, 1, 3, 1, 4, WHITE); // Agyar
    }
    hide(0, 8, -3, 6, 10, 11, 27, TILE_STRANDS, fur);
    hide(0, 8, 8, 8, 13, 5, 24, TILE_STRANDS, gfx_mix(fur, WHITE, 5)); // Sörény
    hide(0, 17, -4, 2, 4, 9, 12, TILE_STRANDS, dark); // Gerincszőr
    hide(0, 14, 14, 6, 11, 6, 26, TILE_STRANDS, fur);
    plain(0, 14, 22, 3, 5, 4, 26, pale);
    plain(0, 17, 26, 2, 2, 1, 26, RGB15(4, 3, 4)); // Orr
    hide(wag / 2, 12, -15, 2, 5, 5, 28, TILE_STRANDS, fur);
    hide(wag, 15, -20, 3, 7, 3, 8, TILE_STRANDS, pale);
    eyes(3, 20, 20, 1, warning ? RED : YELLOW);
}

static void crab(rgb color)
{
    rgb dark = gfx_mix(color, 0, 10), light = gfx_mix(color, WHITE, 6);
    hide(0, 3, 0, 14, 7, 11, 28, TILE_SCALES, color);
    hide(0, 10, -1, 12, 4, 9, 18, TILE_STUDS, light); // Páncél hátán bütykök
    plain(0, 2, 3, 11, 3, 9, 30, gfx_mix(color, WHITE, 14));
    for (int i = -1; i <= 1; i += 2)
    {
        hide(i * 14, 5, 6, 3, 4, 5, 28, TILE_SCALES, dark);
        hide(i * 16, 4, 13, 5, 9, 5, 22, TILE_SCALES, color); // Olló, két ágra nyílva
        plain(i * 13, 7, 20, 2, 5, 4, 10, light);
        plain(i * 19, 7, 20, 2, 5, 4, 10, light);
        for (int k = 0; k < 3; k++)
            plain(i * 15, 0, -8 + k * 5, 3, 6, 1, 14, dark);
        plain(i * 4, 13, 8, 1, 5, 1, 32, dark); // Szemnyél
    }
    eyes(4, 17, 8, 2, WHITE);
    for (int i = -1; i <= 1; i += 2)
        plain(i * 4, 18, 9, 1, 2, 1, 32, RGB15(4, 3, 4));
}

static void spore(rgb color)
{
    rgb pale = gfx_mix(color, WHITE, 12);
    hide(0, 0, 0, 8, 12, 8, 26, TILE_STEM, pale);
    plain(0, 9, 0, 10, 2, 10, 24, color); // Gallér
    for (int i = -1; i <= 1; i += 2)
    {
        plain(i * 5, -1, 5, 3, 3, 4, 26, pale); // Láb, kar
        plain(i * 10, 4, 2, 2, 5, 2, 20, pale);
    }
    plain(0, 11, 0, 13, 2, 13, 32, gfx_mix(color, 0, 9)); // Lemezek
    hide(0, 13, 0, 15, 6, 15, 26, TILE_CAP, WHITE);
    hide(0, 19, 0, 12, 5, 12, 10, TILE_CAP, WHITE);
    plain(0, 2, 8, 2, 2, 1, 32, RGB15(6, 2, 7));
    eyes(4, 5, 8, 2, WHITE);
}

static void ember(rgb color)
{
    gfx_glow(true);
    plain(0, 2, 0, 9, 11, 9, 28, color);
    hide(0, 13, 0, 8, 18, 8, 0, TILE_LAVA, WHITE);
    for (int i = -1; i <= 1; i += 2) // Oldalra csapó lángnyelvek
        hide(i * 7, 11, -2 * i, 3, 11, 3, 0, TILE_LAVA, WHITE);
    gfx_glow(false);
    hide(0, 0, 0, 11, 4, 11, 26, TILE_ROCK, RGB15(12, 9, 9)); // Megfeketedett kéreg
    for (int i = -1; i <= 1; i += 2)
        hide(i * 9, 6, 3, 3, 6, 4, 20, TILE_ROCK, RGB15(14, 10, 9));
    plain(0, 4, 9, 4, 2, 1, 32, RGB15(31, 29, 12));
    eyes(4, 7, 9, 2, RGB15(5, 2, 1));
}

// Kohótitán és Jégőr.
static void giant(rgb color)
{
    rgb dark = gfx_mix(color, 0, 12), light = gfx_mix(color, WHITE, 7);
    for (int i = -1; i <= 1; i += 2)
    {
        hide(i * 8, 0, 0, 7, 11, 8, 28, TILE_ROCK, dark);
        hide(i * 9, 0, 2, 8, 4, 10, 28, TILE_PLATE, light);
        hide(i * 22, 10, 3, 6, 14, 6, 38, TILE_ROCK, color); // Alkar, ököl
        hide(i * 22, 4, 3, 7, 8, 7, 28, TILE_RIVET, light);
        hide(i * 19, 24, 0, 8, 10, 9, 18, TILE_PLATE, dark); // Vállvas
        hide(i * 21, 32, 0, 2, 8, 2, 0, TILE_BLADE, WHITE);
        hide(i * 11, 42, 0, 3, 4, 3, 28, TILE_STEM, WHITE); // Szarv két darabból
        hide(i * 14, 44, 0, 3, 11, 3, 0, TILE_STEM, WHITE);
    }
    hide(0, 9, 0, 14, 12, 12, 40, TILE_ROCK, color);
    hide(0, 21, 0, 17, 11, 14, 24, TILE_ROCK, color);
    hide(0, 10, 0, 15, 3, 13, 32, TILE_LEATHER, RGB15(16, 11, 8));
    hide(0, 9, 13, 4, 5, 1, 32, TILE_PLATE, WHITE);
    gfx_glow(true);
    gfx_box(&(Box){ 0, 19, 13, 6, 10, 2, 16, TILE_GEM, TILE_GEM, TILE_GEM }, light); // A szíve izzik
    gfx_glow(false);
    hide(0, 31, 2, 10, 13, 10, 28, TILE_ROCK, light);
    plain(0, 40, 11, 9, 2, 2, 28, dark); // Szemöldök
    plain(0, 33, 12, 6, 2, 1, 32, RGB15(5, 3, 4));
    for (int i = -1; i <= 1; i += 2)
        plain(i * 4, 34, 12, 1, 4, 1, 4, WHITE);
    eyes(5, 37, 11, 2, WHITE);
}

static void goose(rgb color, bool warning, int frame)
{
    int step = sinLerp((frame * 1500) & 32767) * 3 / FX_ONE;
    for (int i = -1; i <= 1; i += 2)
    {
        plain(i * 3, 0, i * step, 2, 7, 3, 26, RGB15(31, 16, 3));
        hide(i * (warning ? 12 : 8), 9, -2, warning ? 6 : 1, 7, 8, 22, TILE_STRANDS, gfx_mix(color, 0, 4));
    }
    hide(0, 6, -1, 7, 11, 11, 22, TILE_STRANDS, color);
    hide(0, 13, -13, 4, 5, 3, 10, TILE_STRANDS, color); // Fartoll
    plain(0, 26, 9, 3, 2, 3, 32, RGB15(24, 5, 6)); // Behajtó-nyakkendő
    plain(0, 21, 11, 1, 6, 1, 20, RGB15(24, 5, 6));
    plain(0, 14, 8, 2, 17, 2, 28, color);
    plain(0, 29, 10, 4, 6, 5, 24, color);
    plain(0, 30, 16, 2, 2, 4, 20, RGB15(31, 16, 3));
    eyes(3, 32, 13, 1, warning ? RED : RGB15(3, 3, 4));
}

static void bones(bool warning, int frame)
{
    rgb bone = warning ? RGB15(31, 24, 12) : RGB15(28, 28, 23);
    int step = sinLerp((frame * 1100) & 32767) * 3 / FX_ONE;
    for (int i = -1; i <= 1; i += 2)
    {
        plain(i * 4, 0, i * step, 1, 12, 1, 32, bone);
        plain(i * 9, 11, 3 - i * step, 1, 13, 1, 32, bone);
    }
    plain(0, 11, 0, 5, 3, 3, 32, bone);
    plain(0, 14, 0, 2, 5, 2, 32, bone);
    for (int k = 0; k < 3; k++) // Bordák
        plain(0, 17 + k * 3, 0, 8 - (k == 0) * 2, 2, 4, 30, bone);
    plain(0, 17, 0, 1, 10, 2, 32, gfx_mix(bone, 0, 9));
    plain(0, 29, 1, 6, 8, 6, 28, bone);
    plain(0, 26, 2, 5, 3, 5, 32, gfx_mix(bone, 0, 6)); // Állkapocs
    plain(0, 29, 7, 1, 2, 1, 16, RGB15(5, 4, 5));
    plain(11, 16, 6, 4, 6, 1, 32, RGB15(31, 29, 20)); // A tartozása papíron
    eyes(3, 31, 7, 1, warning ? RED : RGB15(6, 26, 14));
}

// Kialvatlan árny: lefelé foszlik, csak a szeme éles.
static void shade(bool warning, int frame)
{
    int sway = sinLerp((frame * 420) & 32767) * 3 / FX_ONE;
    rgb dusk = warning ? RGB15(20, 8, 22) : RGB15(7, 6, 13);
    hide(sway, 4, 0, 7, 14, 6, 44, TILE_CLOTH, dusk);
    hide(0, 18, 0, 12, 17, 9, 24, TILE_CLOTH, dusk);
    plain(0, 33, 2, 8, 12, 8, 22, gfx_mix(dusk, WHITE, 3));
    for (int i = -1; i <= 1; i += 2)
        hide(i * 15, warning ? 26 : 14, 6 + i * sway, 3, 17, 3, 10, TILE_CLOTH, dusk);
    eyes(4, 37, 10, 2, warning ? RED : RGB15(31, 30, 15));
}

// Izzó gyűrűk egymás mögött, a feje felemelve.
static void magma(bool warning, int frame)
{
    rgb scale = warning ? RGB15(31, 22, 6) : RGB15(17, 8, 7);
    for (int i = 3; i >= 0; i--)
    {
        int swing = sinLerp((frame * 700 + i * 6000) & 32767) * 6 / FX_ONE;
        hide(swing, 0, -9 - i * 11, 8 - i, 12 - i * 2, 6, 24, TILE_SCALES, scale);
        gfx_glow(true);
        gfx_box(&(Box){ swing, 10 - i * 2, -9 - i * 11, 4, 4, 5, 10, TILE_LAVA, TILE_LAVA, TILE_LAVA }, WHITE);
        gfx_glow(false);
    }
    hide(0, 0, 3, 8, 24, 7, 26, TILE_SCALES, scale);
    hide(0, 21, 9, 9, 9, 11, 25, TILE_SCALES, scale);
    gfx_glow(true);
    plain(0, 20, 14, 6, 3, 8, 32, RGB15(31, 13, 2));
    gfx_glow(false);
    eyes(5, 26, 19, 2, warning ? RED : YELLOW);
}

// Lebegő tengerész a befagyott flottáról.
static void frost(bool warning, int frame)
{
    rgb ice = warning ? RGB15(31, 24, 12) : RGB15(16, 25, 31);
    int step = sinLerp((frame * 500) & 32767) * 3 / FX_ONE;
    gfx_box(&(Box){ 0, 0, 0, 5, 18, 5, 58, TILE_GEM, TILE_GEM, TILE_GEM }, ice);
    plain(0, 17, 0, 10, 13, 6, 28, gfx_mix(ice, 0, 9));
    plain(0, 30, 0, 7, 9, 7, 28, ice);
    plain(0, 38, 0, 12, 3, 9, 32, RGB15(8, 10, 16)); // Kalap
    plain(0, 41, 0, 7, 5, 6, 28, RGB15(8, 10, 16));
    for (int i = -1; i <= 1; i += 2)
        gfx_box(&(Box){ i * 13, 15 + i * step, 4, 3, 13, 3, 44, TILE_GEM, TILE_GEM, TILE_GEM }, ice);
    eyes(3, 33, 7, 1, warning ? RED : WHITE);
}

// Kifújt füst, ami nem oszlott el.
static void wisp(bool warning, int frame)
{
    rgb haze = warning ? RGB15(31, 17, 24) : RGB15(23, 19, 29);
    for (int i = 0; i < 4; i++)
    {
        int swing = sinLerp((frame * 380 + i * 7000) & 32767) * (6 - i) / FX_ONE;
        gfx_box(&(Box){ swing, i * 9, 0, 5 + i * 2, 11, 5 + i * 2, 36, TILE_SNOW, TILE_SNOW, TILE_SNOW },
                gfx_mix(haze, WHITE, i * 4));
    }
    eyes(4, 30, 12, 2, warning ? RED : RGB15(9, 4, 14));
    gfx_glow(true);
    plain(5, 26, 13, 1, 2, 7, 32, RGB15(31, 30, 26)); // Még ez is cigizik
    plain(5, 26, 21, 1, 2, 1, 32, RGB15(31, 9, 3));
    gfx_glow(false);
}

// A harmadik zongora: a fedele a szája, a billentyűk a fogai.
static void wild_piano(bool warning, int frame)
{
    int open = warning ? 14 : 5 + sinLerp((frame * 350) & 32767) * 3 / FX_ONE;
    int step = sinLerp((frame * 900) & 32767) * 4 / FX_ONE;
    rgb wood = RGB15(17, 8, 7);
    for (int i = 0; i < 4; i++)
        plain(i & 1 ? 19 : -19, 0, (i & 2 ? 9 : -9) + (i & 1 ? step : -step), 4, 14, 4, 24, gfx_mix(wood, 0, 8));
    gfx_box(&(Box){ 0, 13, -2, 28, 18, 17, 32, TILE_BARK, TILE_BARK, TILE_BARK }, RGB15(23, 12, 10));
    plain(0, 28, 11, 26, 3, 9, 32, RGB15(31, 30, 26));
    for (int i = -2; i <= 2; i++)
        plain(i * 10, 31, 9, 2, 2, 6, 32, RGB15(4, 3, 4));
    for (int i = -3; i <= 3; i++)
        plain(i * 7, 31 + open - 5, 17, 2, 6, 2, 32, RGB15(31, 30, 26));
    gfx_box(&(Box){ 0, 31 + open, -3, 29, 22, 15, 26, TILE_BARK, TILE_BARK, TILE_BARK }, RGB15(23, 12, 10));
    eyes(13, 39 + open, 12, 4, warning ? RED : YELLOW);
}

// Összegyúrt csikkekből álló óriás, parázsló fejjel.
static void stub_golem(bool warning, int frame)
{
    int step = sinLerp((frame * 600) & 32767) * 4 / FX_ONE;
    rgb paper = RGB15(29, 27, 23), filter = RGB15(30, 18, 8);
    for (int i = -1; i <= 1; i += 2)
    {
        plain(i * 9, 0, i * step, 6, 15, 7, 32, filter);
        plain(i * 23, 14 + i * step, 3, 6, 20, 6, 32, paper);
        plain(i * 23, 6 + i * step, 3, 7, 9, 7, 32, filter);
    }
    plain(0, 14, 0, 18, 24, 13, 27, paper);
    plain(0, 20, 0, 19, 4, 14, 32, filter);
    gfx_box(&(Box){ 0, 37, 1, 11, 14, 11, 30, TILE_ASH, TILE_ASH, TILE_ASH }, WHITE);
    gfx_glow(true);
    gfx_box(&(Box){ 0, 50, 1, 11, 9, 11, 10, TILE_LAVA, TILE_LAVA, TILE_LAVA }, warning ? WHITE : RGB15(29, 22, 18));
    gfx_glow(false);
    eyes(5, 42, 12, 2, warning ? RED : RGB15(31, 17, 3));
}

static void stump(bool warning, int frame)
{
    int step = sinLerp((frame * 1300) & 32767) * 4 / FX_ONE;
    rgb bark = warning ? RGB15(30, 20, 8) : RGB15(22, 15, 10);
    for (int i = -1; i <= 1; i += 2)
    {
        plain(i * 6, 0, i * step, 4, 8, 4, 26, bark);
        plain(i * 16, 14, 4 + i * step, 4, 4, 9, 14, bark); // Ágkar
        plain(i * 8, 32, 0, 2, 10, 2, 8, bark);
    }
    gfx_box(&(Box){ 0, 7, 0, 12, 22, 11, 28, TILE_BARK, TILE_BARK, TILE_LOG }, warning ? RGB15(31, 22, 9) : WHITE);
    gfx_box(&(Box){ 0, 29, 0, 14, 6, 13, 20, TILE_STRAW, TILE_STRAW, TILE_STRAW }, RGB15(31, 17, 4));
    plain(0, 12, 11, 6, 3, 1, 32, RGB15(4, 2, 2));
    eyes(5, 20, 11, 2, warning ? RED : YELLOW);
}

static void scorpion(bool warning, int frame)
{
    int step = sinLerp((frame * 1700) & 32767) * 3 / FX_ONE;
    rgb shell = warning ? RGB15(31, 18, 6) : RGB15(27, 17, 8), dark = gfx_mix(shell, 0, 9);
    hide(0, 4, 0, 10, 8, 14, 24, TILE_SCALES, shell);
    for (int i = -1; i <= 1; i += 2)
    {
        for (int k = 0; k < 3; k++)
            hide(i * 14, 0, (k - 1) * 8 + (k & 1 ? step : -step), 6, 5, 1, 20, TILE_SCALES, dark);
        hide(i * 11, 5, 18, 3, 4, 8, 28, TILE_SCALES, dark);
        hide(i * 12, 4, 27, 5, 7, 5, 14, TILE_SCALES, shell); // Olló
    }
    // A farok ívben a feje fölé hajlik, ütés előtt hátrahúzza.
    int back = warning ? 4 : 0;
    hide(0, 8, -16, 4, 9, 4, 28, TILE_SCALES, shell);
    hide(0, 16, -20, 4, 9, 4, 28, TILE_SCALES, shell);
    hide(0, 24, -17 - back, 3, 6, 6, 28, TILE_SCALES, shell);
    gfx_glow(true);
    plain(0, 24, -8 - back, 2, 4, 4, 6, warning ? RED : RGB15(20, 31, 6));
    gfx_glow(false);
    eyes(4, 9, 14, 1, warning ? RED : RGB15(4, 2, 2));
}

static void puffer(bool warning, int frame)
{
    // Ütés előtt felfújja magát.
    int puff = warning ? 6 : sinLerp((frame * 350) & 32767) * 2 / FX_ONE;
    rgb skin = warning ? RGB15(31, 17, 21) : RGB15(27, 24, 17);
    for (int i = -1; i <= 1; i += 2)
        plain(i * 6, 0, 2, 4, 5, 6, 28, RGB15(17, 13, 10));
    gfx_box(&(Box){ 0, 4, 0, 14 + puff, 17 + puff, 14 + puff, 24, TILE_CAP, TILE_CAP, TILE_CAP }, skin);
    plain(0, 20 + puff, 0, 6, 4, 6, 20, RGB15(10, 6, 9));
    plain(0, 9, 14 + puff, 5, 2, 1, 32, RGB15(5, 2, 3));
    eyes(6, 14, 14 + puff, 2, warning ? RED : RGB15(4, 6, 4));
}

static void bat(bool warning, int frame)
{
    int flap = sinLerp((frame * 1900) & 32767) * 3200 / FX_ONE, hover = sinLerp((frame * 500) & 32767) * 3 / FX_ONE;
    rgb fur = warning ? RGB15(29, 15, 9) : RGB15(15, 10, 17);
    glTranslatef32(0, (22 + hover) * UNIT, 0);
    hide(0, 0, 0, 7, 11, 7, 24, TILE_STRANDS, fur);
    hide(0, 9, 6, 6, 8, 6, 26, TILE_STRANDS, fur);
    for (int i = -1; i <= 1; i += 2)
    {
        hide(i * 4, 16, 5, 2, 8, 2, 0, TILE_STRANDS, fur);
        glPushMatrix();
        glTranslatef32(i * 6 * UNIT, 8 * UNIT, 0);
        glRotateZi(i * flap);
        plain(i * 13, 0, -2, 12, 1, 8, 30, gfx_mix(fur, RGB15(20, 6, 10), 12));
        glPopMatrix(1);
    }
    eyes(3, 12, 12, 1, warning ? RED : YELLOW);
}

static void angler(bool warning, int frame)
{
    int sway = sinLerp((frame * 700) & 32767) * 5 / FX_ONE, hover = sinLerp((frame * 300) & 32767) * 4 / FX_ONE;
    rgb skin = warning ? RGB15(30, 16, 10) : RGB15(9, 14, 20), dark = gfx_mix(skin, 0, 10);
    glTranslatef32(0, (14 + hover) * UNIT, 0);
    hide(0, 0, 0, 11, 18, 14, 24, TILE_SCALES, skin);
    hide(0, -2, 10, 10, 6, 10, 28, TILE_SCALES, dark);
    hide(sway, 5, -19, 2, 9, 7, 40, TILE_SCALES, dark);
    for (int i = -3; i <= 3; i += 2)
        plain(i * 3, 4, 19, 1, 5, 1, 8, WHITE);
    for (int i = -1; i <= 1; i += 2)
        hide(i * 13, 6, -2, 4, 2, 6, 14, TILE_SCALES, dark);
    hide(0, 17, 6, 1, 12, 1, 32, TILE_SCALES, dark);
    hide(0, 28, 12, 1, 1, 7, 32, TILE_SCALES, dark);
    gfx_glow(true);
    plain(0, 21, 19, 4, 7, 4, 10, warning ? RED : RGB15(20, 31, 24));
    gfx_glow(false);
    eyes(7, 11, 14, 2, warning ? RED : WHITE);
}

// Zsákkal a hátán menekül, a zsákból aranyat szór.
static void treasure_mole(int frame)
{
    int step = sinLerp((frame * 1500) & 32767) * 3 / FX_ONE;
    rgb fur = RGB15(12, 9, 11), pink = RGB15(30, 17, 18);
    for (int i = -1; i <= 1; i += 2)
    {
        plain(i * 9, 0, 8 + i * step, 4, 4, 5, 24, pink);
        hide(i * 8, 0, -8 - i * step, 4, 4, 4, 24, TILE_STRANDS, fur);
    }
    hide(0, 3, 0, 11, 13, 14, 20, TILE_STRANDS, fur);
    hide(0, 6, 15, 6, 7, 5, 16, TILE_STRANDS, fur);
    plain(0, 8, 20, 2, 3, 2, 20, pink);
    eyes(4, 13, 17, 1, WHITE);
    gfx_box(&(Box){ 0, 14, -5, 9, 13, 8, 12, TILE_CLOTH, TILE_CLOTH, TILE_CLOTH }, RGB15(26, 19, 10));
    gfx_glow(true);
    plain(0, 26, -5, 4, 3, 4, 10, RGB15(31, 26 + (frame >> 3 & 3), 6));
    gfx_glow(false);
}

// Az életcsíkja magassága.
static int bar_height(int kind)
{
    if (lord_kind(kind))
        return hall_boss_height(kind);
    if (fauna_kind(kind))
        return fauna_height(kind);
    switch (mob_base(kind))
    {
        case MOB_HART: return 48;
        case MOB_MOLE: return 36;
        case MOB_RIMEWOLF: return 37;
        case MOB_SCARAB: return 24;
        case MOB_SANDMAGE: return 47;
        case MOB_THUNDERBIRD: case MOB_LANTERN: return 42;
        case MOB_WOLF: case MOB_LYNX: return 37;
        case MOB_SPORE: return 32;
        case MOB_EMBER: return 38;
        case MOB_LAVA_GIANT: case MOB_WARDEN_ICE: return 60;
        case MOB_GOOSE: return 40;
        case MOB_BONES: return 42;
        case MOB_MINE_BRUTE: return 76;
        case MOB_SHADE: case MOB_FROST: return 50;
        case MOB_MAGMA: return 38;
        case MOB_WISP: return 46;
        case MOB_WILD_PIANO: case MOB_STUB: return 66;
        case MOB_STUMP: return 40;
        case MOB_SCORPION: case MOB_PUFFER: return 34;
        case MOB_BAT: case MOB_ANGLER: return 52;
        default: return 24;
    }
}

static void resident_draw(int kind, bool warning, int frame)
{
    rgb alert = RGB15(31, 20, 4);
    if (mini_kind(kind))
    {
        mini_scale(kind);
        if (!mini_own(kind)) // Felnagyított faj, a feje fölött koronával
            resident_draw(mob_base(kind), warning, frame);
        mini_draw(kind, warning, frame);
        return;
    }
    if (fauna_kind(kind))
    {
        fauna_draw(kind, warning, frame);
        return;
    }
    kind = mob_base(kind);
    switch (kind)
    {
        case MOB_HART: case MOB_RIMEWOLF:
            wolf(kind==MOB_HART?RGB15(15,20,7):RGB15(16,26,31),warning,frame);
            for(int s=-1;s<=1;s+=2)
            {
                if(kind==MOB_HART)
                {
                    plain(6*s,24,14,1,16,2,20,RGB15(28,19,8));
                    plain(9*s,31,14,4,3,1,26,RGB15(31,25,12));
                    plain(12*s,32,14,1,8,1,0,RGB15(31,25,12));
                }
                else plain(3*s,15,3,3,14,4,0,RGB15(7,20,31));
            }
            break;
        case MOB_SCARAB:
            crab(warning?alert:RGB15(8,14,11));
            for(int s=-1;s<=1;s+=2)
                plain(6*s,10,0,5,8,10,16,RGB15(31,17,3));
            plain(0,12,10,2,10,2,0,YELLOW);
            break;
        case MOB_SANDMAGE:
            hide(0,0,0,11,24,10,16,TILE_CLOTH,RGB15(26,13,6));
            plain(0,0,0,12,2,11,30,YELLOW);
            hide(0,10,0,8,3,8,32,TILE_STRIPES,RGB15(31,22,8));
            for(int s=-1;s<=1;s+=2) hide(9*s,14,3,3,8,4,20,TILE_CLOTH,RGB15(29,16,8));
            plain(0,22,0,8,12,7,30,warning?alert:RGB15(6,5,7));
            hide(0,21,1,9,5,8,28,TILE_CLOTH,RGB15(31,22,8)); // Kendő
            hide(0,32,0,12,4,11,30,TILE_STRIPES,RGB15(31,22,8));
            hide(0,36,0,9,8,8,4,TILE_CLOTH,RGB15(31,24,12));
            plain(12,0,3,1,30,1,32,RGB15(12,5,2));
            plain(12,29,3,3,7,3,4,RGB15(10,31,24));
            eyes(4,26,7,1,YELLOW);
            break;
        case MOB_LANTERN: case MOB_THUNDERBIRD:
        {
            bool moth=kind==MOB_LANTERN;
            int flap=sinLerp(frame*700&32767)*5/FX_ONE;
            rgb wing=warning?alert:moth?RGB15(8,29,17):RGB15(9,12,30);
            hide(0,10,0,5,13,7,25,TILE_STRANDS,wing);
            hide(0,11,-10,3,4,5,10,TILE_STRANDS,gfx_mix(wing,WHITE,8));
            for(int s=-1;s<=1;s+=2)
            {
                hide(10*s,15+flap/2,0,6,6,moth?9:5,20,TILE_STRANDS,wing);
                plain(18*s,16+flap,0,4,moth?8:3,5,12,moth?YELLOW:WHITE);
            }
            gfx_glow(true);
            plain(0,moth?6:14,moth?-3:9,3,6,4,10,warning?RED:YELLOW);
            gfx_glow(false);
            eyes(3,19,7,1,WHITE);
            break;
        }
        case MOB_WOLF:       wolf(RGB15(17, 18, 22), warning, frame); break;
        case MOB_LYNX:       wolf(RGB15(12, 24, 30), warning, frame); break;
        case MOB_REEF_CRAB:  crab(warning ? alert : RGB15(30, 8, 13)); break;
        case MOB_SPORE:      spore(warning ? alert : RGB15(24, 9, 29)); break;
        case MOB_EMBER:      ember(warning ? WHITE : RGB15(31, 12, 3)); break;
        case MOB_LAVA_GIANT: giant(warning ? alert : RGB15(31, 12, 3)); break;
        case MOB_WARDEN_ICE: giant(warning ? alert : RGB15(10, 25, 31)); break;
        case MOB_GOOSE:      goose(RGB15(30, 30, 28), warning, frame); break;
        case MOB_BONES:      bones(warning, frame); break;
        case MOB_SHADE:      shade(warning, frame); break;
        case MOB_MAGMA:      magma(warning, frame); break;
        case MOB_FROST:      frost(warning, frame); break;
        case MOB_WISP:       wisp(warning, frame); break;
        case MOB_WILD_PIANO: wild_piano(warning, frame); break;
        case MOB_STUB:       stub_golem(warning, frame); break;
        case MOB_STUMP:      stump(warning, frame); break;
        case MOB_SCORPION:   scorpion(warning, frame); break;
        case MOB_PUFFER:     puffer(warning, frame); break;
        case MOB_BAT:        bat(warning, frame); break;
        case MOB_ANGLER:     angler(warning, frame); break;
        case MOB_MOLE:       treasure_mole(frame); break;
        default:             slime(warning, frame); break;
    }
}

static void brute(const BossView *b, int frame)
{
    bool windup = b->state == BOSS_WINDUP;
    rgb skin = RGB15(17, 20, 13), cloth = RGB15(14, 9, 6);
    if (windup && (frame & 8))
        skin = cloth = gfx_mix(skin, signal_color(b->attack), 20);
    else if (b->phase == 3)
        skin = RGB15(24, 13, 9);

    int step = b->state == BOSS_CHASE ? sinLerp((frame * 900) & 32767) * 5 / FX_ONE : 0;
    if (b->state == BOSS_DOWN)
    {
        // A hátán fekszik.
        glTranslatef32(0, 14 * UNIT, 24 * UNIT);
        glRotateXi(-7600);
    }
    else if (b->state == BOSS_SLEEP)
        glRotateXi(600);

    for (int i = -1; i <= 1; i += 2)
        gfx_box(&(Box){ i * 9, 0, i * step, 6, 14, 7, 32, TILE_LEATHER, TILE_LEATHER,
                        TILE_LEATHER }, WHITE);
    gfx_box(&(Box){ 0, 13, 0, 18, 24, 13, 27, TILE_CLOTH, TILE_CLOTH, TILE_CLOTH }, cloth);
    gfx_box(&(Box){ 0, 15, 1, 19, 4, 14, 32, TILE_LEATHER, TILE_LEATHER, TILE_LEATHER }, WHITE);
    hide(0, 36, 3, 13, 16, 12, 28, TILE_SKIN, skin);                 // Fej
    plain(0, 38, 17, 7, 6, 4, 26, gfx_mix(skin, 0, 5));    // Orr
    for (int i = -1; i <= 1; i += 2)
        hide(i * 17, 43, 2, 5, 5, 2, 12, TILE_SKIN, skin);           // Fül
    gfx_box(&(Box){ 0, 50, 3, 15, 8, 14, 20, TILE_PLATE, TILE_PLATE, TILE_PLATE },
            RGB15(31, 25, 9));                             // Sisak
    gfx_glow(true);
    plain(0, 52, 16, 4, 5, 3, 32, b->state == BOSS_DOWN ? RGB15(9, 9, 7) : RGB15(31, 31, 22));
    gfx_glow(false);
    if (b->state != BOSS_DOWN && b->state != BOSS_SLEEP)
        eyes(6, 44, 15, 2, windup ? WHITE : RGB15(31, 9, 3));

    // A bal karja lóg, a jobban a csákány. A nyíl felé lendül fel, aztán lecsap.
    hide(-22, 14 , step, 5, 21, 6, 32, TILE_SKIN, skin);
    glPushMatrix();
    glTranslatef32(22 * UNIT, 34 * UNIT, 0);
    int angle = -3500;
    if (windup)
        angle = -3500 - 11500 * (b->span - b->timer) / (b->span ? b->span : 1);
    else if (b->state == BOSS_RECOVER)
        angle = -2400;
    glRotateXi(angle);
    hide(0, -20, 0, 5, 22, 5, 32, TILE_SKIN, skin);
    gfx_box(&(Box){ 0, -48, 0, 2, 44, 2, 32, TILE_LOG, TILE_LOG, TILE_LOG }, WHITE);
    gfx_box(&(Box){ 0, -50, 0, 5, 7, 18, 24, TILE_BLADE, TILE_BLADE, TILE_BLADE },
            windup ? signal_color(b->attack) : WHITE);
    glPopMatrix(1);
}

static void bar(int y, int half, int height, int value, int max, rgb color)
{
    int w = max > 0 ? half * value / max : 0;
    plain(0, y - 1, -1, half + 1, height + 2, 1, 32, RGB15(4, 3, 3));
    if (value > 0)
    {
        if (w < 1)
            w = 1;
        plain(w - half, y, 1, w, height, 1, 32, color);
    }
}

// --- Hely és irány -----------------------------------------------------------

static struct
{
    int32_t x, z;
    int16_t yaw;
    uint8_t kind;
    Glide glide;
} spots[MOB_COUNT];

void creature_place(int index, int32_t *x, int32_t *z)
{
    *x = spots[index].x;
    *z = spots[index].z;
}

void creature_spot(int index, int32_t *x, int32_t *z, int16_t *yaw)
{
    creature_place(index, x, z);
    *yaw = spots[index].yaw;
}

void creature_wake(int index, int kind, int32_t x, int32_t z, int16_t yaw)
{
    spots[index].x = x;
    spots[index].z = z;
    spots[index].yaw = yaw;
    spots[index].kind = kind;
}

void creature_push_out(const HostPacket *view, int32_t *x, int32_t *z)
{
    for (int i = 0; i < MOB_COUNT; i++)
    {
        const ArenaMob *m = &view->mobs[i];
        if (!m->hp || spots[i].kind != m->kind)
            continue;
        int32_t limit = lord_kind(m->kind) || giant_kind(m->kind) || i == BOSS ? FX(0.95) : FX(0.55);
        int32_t dx = *x - spots[i].x, dz = *z - spots[i].z;
        if (fx_beyond(dx, dz, limit))
            continue;
        // Lágyan tol, mert a szörny maga is jön: különben rángatná a hőst.
        int32_t d = fx_length(dx, dz), push = (limit - d) / 3;
        if (!d)
            dz = d = 1;
        *x += dx * push / d;
        *z += dz * push / d;
    }
}

int32_t creature_height(int kind) { return bar_height(kind) * UNIT * 2; }

#define ELITE_SIZE  FX(1.4)
#define LEAP_FLIGHT 14 // Az előjel utolsó ennyi képkockájában van a levegőben

static bool leaping(const ArenaMob *m)
{
    return m->warning && m->span == LEAP_SPAN && feat_leaps(m->kind);
}

// A gazda 1/16 mezőnként lépteti őket, itt lesz belőle folyamatos mozgás.
// Akivel egy kalandor verekszik, az őfelé néz.
static bool rover_foe(const HostPacket *view, int mob, int32_t *dx, int32_t *dz)
{
    for (int s = 0; s < ROVER_SLOTS; s++)
    {
        const RoverView *r = &view->live.rovers[s];
        if (!r->who || r->foe != mob + 1)
            continue;
        *dx = r->x * 256 - spots[mob].x;
        *dz = r->y * 256 - spots[mob].z;
        return true;
    }
    return false;
}

void creature_update(const HostPacket *view)
{
    for (int i = 0; i < MOB_COUNT; i++)
    {
        const ArenaMob *m = &view->mobs[i];
        int32_t x = m->x * 256, z = m->y * 256;
        int32_t dx = x - spots[i].x, dz = z - spots[i].z;
        // A homokjós nem sétál oda, hanem felbukkan.
        if (m->hp && m->kind == MOB_SANDMAGE && spots[i].kind == m->kind
            && fx_length(dx, dz) > FX(2))
        {
            for (int k = 0; k < 3; k++)
            {
                effects_puff(spots[i].x, world_height(spots[i].x, spots[i].z) + FX(0.5), spots[i].z);
                effects_puff(x, world_height(x, z) + FX(0.5), z);
            }
            spots[i].x = x;
            spots[i].z = z;
            continue;
        }
        if (m->hp && leaping(m) && spots[i].kind == m->kind)
        {
            // Guggol, aztán egy ívben odaér. Végig oda néz.
            if (fx_length(dx, dz) > 200)
                spots[i].yaw += fx_turn(spots[i].yaw, fx_heading(dx, dz)) / 4;
            if (m->warning <= LEAP_FLIGHT)
            {
                spots[i].x += dx / m->warning;
                spots[i].z += dz / m->warning;
            }
            continue;
        }
        if (spots[i].kind != m->kind || dx > FX(4) || dx < -FX(4) || dz > FX(4) || dz < -FX(4))
        {
            spots[i].x = x;
            spots[i].z = z;
            spots[i].kind = m->kind;
            continue;
        }
        glide_step(&spots[i].glide, &spots[i].x, &spots[i].z, x, z);
        if (!m->hp || m->state & MOB_STUNNED || (m->warning && feat_shelled(m->kind)))
            continue;

        int16_t wanted = spots[i].yaw;
        if (i == BOSS ? view->boss.state != BOSS_SLEEP : m->state & MOB_ANGRY)
        {
            // A legközelebbi játékosra néz, a főellenség a kiválasztottra.
            int best = INT32_MAX;
            for (int k = 0; k < NET_MAX_PLAYERS; k++)
            {
                const PlayerPacket *a = &view->players[k];
                int32_t px = a->x * 256 - spots[i].x, pz = a->y * 256 - spots[i].z;
                int d = i == BOSS && view->boss.target == k ? 0 : fx_length(px, pz);
                if (a->id && d < best)
                {
                    best = d;
                    wanted = fx_heading(px, pz);
                }
            }
        }
        else if (rover_foe(view, i, &dx, &dz))
            wanted = fx_heading(dx, dz);
        else if (i == BOSS)
            wanted = 0; // Alszik, délnek fordulva
        else if (dx > 200 || dx < -200 || dz > 200 || dz < -200)
            wanted = fx_heading(dx, dz);
        spots[i].yaw += fx_turn(spots[i].yaw, wanted) / 8;
    }
}

void creature_beast(int kind, rgb hue, int size, int32_t x, int32_t y, int32_t z, int16_t yaw, int frame)
{
    tint = hue;
    tinted = 21;
    size = size * FX_ONE / 1000;
    glPolyFmt(SOLID);
    glPushMatrix();
    gfx_translate(x, y, z);
    glRotateYi(yaw);
    glScalef32(size, size, size);
    resident_draw(kind, false, frame);
    glPopMatrix(1);
    tinted = 0;
}

static void badges(const ArenaMob *m, int32_t x, int32_t y, int32_t z, int frame)
{
    gfx_glow(true);
    if (m->state & MOB_MARKED)
    {
        gfx_color(RED, 31);
        gfx_billboard(x, y + FX(0.35) + sinLerp((frame * 500) & 32767) / 24, z, 520, TILE_GEM);
    }
    if (m->state & MOB_STUNNED)
        for (int i = 0; i < 3; i++)
        {
            int turn = (frame * 700 + i * 10923) & 32767;
            gfx_color(YELLOW, 31);
            gfx_billboard(x + sinLerp(turn) / 3, y + 200, z + cosLerp(turn) / 3, 420, TILE_SPARK);
        }
    gfx_glow(false);
}

static void warn(const ArenaMob *m, int32_t x, int32_t z)
{
    int done = (m->span - m->warning) * 256 / (m->span ? m->span : 1);
    if (feat_howling(m))
    {
        // Nem üt: táguló hangkörök, amíg félbe nem szakítják.
        gfx_glow(true);
        glPolyFmt(POLY_ALPHA(20) | POLY_CULL_NONE | POLY_ID(62) | POLY_FOG);
        for (int k = 0; k < 2; k++)
        {
            int32_t r = FX(0.4) + (done * 2 + k * 64) % 128 * FX(2.4) / 128;
            ground_ring(x, z, r - FX(0.12), r, 330, RGB15(16, 24, 31));
        }
        gfx_glow(false);
        return;
    }
    if (leaping(m))
    {
        x = m->x * 256;
        z = m->y * 256;
    }
    ground_warning(x, z, feat_radius(m) * 256, done, mob_habits(m->kind) == MOB_PUFFER && m->span == FUSE_SPAN ? RED : YELLOW);
}

// A tetem a hátán fekszik, a világ megállt számára.
void creature_corpse(int kind, bool elite, int32_t x, int32_t z, int32_t lift)
{
    glPolyFmt(SOLID);
    glPushMatrix();
    gfx_translate(x, world_height(x, z) + lift, z);
    glRotateYi((x ^ z) & 32767);
    if (elite)
        glScalef32(ELITE_SIZE, ELITE_SIZE, ELITE_SIZE);
    tinted = 0;
    glTranslatef32(0, 9 * UNIT, 14 * UNIT);
    glRotateXi(-7400);
    resident_draw(kind, false, 0);
    glPopMatrix(1);
}

static bool floating(int kind)
{
    int base = mob_base(kind);
    return base == MOB_THUNDERBIRD || base == MOB_LANTERN || base == MOB_SPORE || base == MOB_EMBER || base == MOB_WISP
           || base == MOB_FROST;
}

// Messziről előre elkészített alakok: távolodva egyre kevesebb apró részlettel, a
// lépés négy mozdulatával. Hamis, ha élőben kell megrajzolni.
#define POSES 4
#define READY FX(9)
static bool ready_shape(int kind, int32_t x, int32_t z, int frame)
{
    static const uint8_t least[3] = { 2, 4, 7 };
    static GfxList (*looks)[3][POSES]; // Csak ott foglal helyet, ahol van rá memória
    int32_t away = fx_length(x - gfx_origin[0], z - gfx_origin[2]);
    if (away < READY || !list_works() || (!looks && !(looks = calloc(256, sizeof(*looks)))))
        return false;
    int step = away < FX(14) ? 0 : away < FX(20) ? 1 : 2, pose = step < 2 ? frame >> 4 & (POSES - 1) : 0;
    GfxList *list = &looks[kind & 255][step][pose];
    if (!list_ready(list) || list->light != gfx_light())
    {
        gfx_smallest(least[step]);
        list_begin();
        resident_draw(kind, false, pose << 4);
        list_end(list);
        gfx_detail_all();
    }
    if (!list_ready(list))
        return false;
    list_draw(list);
    return true;
}

void creature_still(int kind, bool elite, int32_t x, int32_t z, int16_t yaw, int frame)
{
    glPolyFmt(SOLID);
    glPushMatrix();
    gfx_translate(x, world_height(x, z) + (floating(kind) ? FX(0.4) : 0), z);
    glRotateYi(yaw);
    if (elite)
        glScalef32(ELITE_SIZE, ELITE_SIZE, ELITE_SIZE);
    tinted = 0;
    if (!ready_shape(kind, x, z, frame))
        resident_draw(kind, false, frame);
    glPopMatrix(1);
}

void creature_draw(const HostPacket *view, int index, const Camera *camera, bool target, int frame)
{
    const ArenaMob *m = &view->mobs[index];
    if (!m->hp)
        return;
    const BossView *b = &view->boss;
    int32_t x = spots[index].x, z = spots[index].z;
    bool boss = index == BOSS;
    int flash = spells_flash(index);

    // Az előjel: mekkora körben üt, és mikor.
    bool lord = lord_kind(m->kind); // Az ő csapásait a hall_draw jelzi
    if (m->warning && !boss && !lord && !fx_beyond(x - gfx_origin[0], z - gfx_origin[2], FX(12)))
        warn(m, x, z);
    if (target)
    {
        gfx_glow(true);
        glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(11) | POLY_FOG);
        int32_t r = (boss || lord ? FX(1.6) : FX(0.7)) + sinLerp((frame * 600) & 32767) / 24;
        ground_ring(x, z, r - 360, r, 350, RGB15(31, 24, 5));
        gfx_glow(false);
    }

    // Találatkor hátrahőköl.
    if (flash && !boss)
    {
        x -= sinLerp(spots[index].yaw) * flash / 40;
        z -= cosLerp(spots[index].yaw) * flash / 40;
    }
    int32_t y = world_height(x, z);
    if (floating(m->kind))
        y += FX(0.4) + sinLerp((frame * 320) & 32767) / 7; // Lebeg
    if (leaping(m) && m->warning <= LEAP_FLIGHT)
        y += m->warning * (LEAP_FLIGHT - m->warning) * FX(1.3) / (LEAP_FLIGHT * LEAP_FLIGHT / 4);
    bool elite = mob_elite(m) && !boss && !lord;
    if (elite && frame % 9 == index % 9)
        effects_rise(x, y + FX(0.2), z, FX(0.5), 1, RGB15(31, 24, 6));

    // Az elem nyoma: a színéből látszik, mivel érdemes reagáltatni.
    static const rgb aura_colors[ELEMENTS] = { 0, RGB15(31, 12, 2), RGB15(18, 28, 31), RGB15(31, 30, 12),
                                               RGB15(10, 29, 5), RGB15(20, 16, 11), RGB15(5, 14, 31) };
    int aura = element_on(view, index);
    if (aura && (frame + index * 3) % 14 == 0)
        effects_rise(x, y + FX(0.4), z, FX(0.35), 1, aura_colors[aura]);

    tint = flash > 2 ? WHITE : m->state & MOB_SLOWED ? RGB15(8, 20, 31) : RGB15(8, 29, 4);
    tinted = flash > 2 ? 26 : m->state & (MOB_SLOWED | MOB_POISONED) ? 14 : 0;

    const TameView *tame = &view->live.tame;
    if (tame->slot == index + 1)
    {
        // Ritka színű: messziről is feltűnik.
        if (flash <= 2)
        {
            tint = beast_color(tame->hue);
            tinted = 21;
        }
        if (frame % 9 == 0)
            effects_rise(x, y + FX(0.3), z, FX(0.6), 1, beast_color(tame->hue));
    }

    // A kamera és a játékos (a gazdapont) közé kerülve átlátszó.
    int32_t dx = x - camera->x, dz = z - camera->z;
    int32_t s = sinLerp(camera->yaw), c = cosLerp(camera->yaw);
    int32_t side = fx_mul(dx, c) - fx_mul(dz, s), reach = boss ? FX(1.3) : FX(0.5);
    bool blocks = side > -reach && side < reach
                  && fx_mul(dx, s) + fx_mul(dz, c)
                         < fx_length(gfx_origin[0] - camera->x, gfx_origin[2] - camera->z) - FX(0.2);
    glPolyFmt(blocks ? FADED : SOLID);
    glPushMatrix();
    gfx_translate(x, y, z);
    glRotateYi(spots[index].yaw);
    if (elite)
        glScalef32(ELITE_SIZE, ELITE_SIZE, ELITE_SIZE);
    if (!boss && !lord)
        gfx_detail(x, z, elite ? ELITE_SIZE : FX_ONE);
    if (boss)
        brute(b, frame);
    else if (lord && !mini_kind(m->kind))
        hall_boss_shape(m, frame);
    else if (lord)
        resident_draw(m->kind, m->warning, frame);
    else if (tinted || m->warning || m->state & MOB_STUNNED || !ready_shape(m->kind, x, z, frame + index * 19))
        resident_draw(m->kind, m->warning, m->state & MOB_STUNNED ? index * 19 : frame + index * 19);
    glPopMatrix(1);
    gfx_detail_all();
    tinted = 0;

    if (lord && view->hall.shield)
        hall_shield_draw(m, x, y, z);
    glPolyFmt(SOLID);
    // A kamera orra előtt a csík kitakarná a fél képernyőt.
    if (gfx_depth(x, z) < FX(2.2))
        return;
    int32_t height = creature_height(m->kind);
    if (elite)
        height = fx_mul(height, ELITE_SIZE);
    badges(m, x, y + height + FX(0.15), z, frame);
    glPushMatrix();
    gfx_translate(x, y, z);
    glRotateYi(camera->yaw + 16384); // A kamera felé fordul
    gfx_glow(true);
    rgb life = target ? RGB15(31, 26, 6) : RGB15(30, 6, 6);
    if (!boss)
    {
        // A nyugodt, ép ellenfél fölött nincs csík.
        if (target || m->hp < m->max_hp || m->state & MOB_ANGRY)
            bar(fx_clamp(height / (2 * UNIT), 0, 120), lord ? 30 : elite ? 18 : 12, lord ? 5 : 3, m->hp, m->max_hp, elite && !target ? RGB15(31, 15, 3) : life);
    }
    else if (b->state != BOSS_SLEEP)
    {
        bar(76, 30, 4, m->hp, m->max_hp, life);
        // Alatta a tartása. Kiütve a hátralévő idő fogy vissza.
        if (b->state == BOSS_DOWN)
            bar(69, 30, 3, b->timer, BOSS_BROKEN, frame & 4 ? WHITE : RGB15(8, 28, 31));
        else
            bar(69, 30, 3, b->poise, BOSS_POISE, RGB15(8, 24, 31));
    }
    gfx_glow(false);
    glPopMatrix(1);
}

// --- Talaj -----------------------------------------------------------------

static void rails(const BossView *b, int frame)
{
    bool coming = b->cart > 0;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(6) | POLY_FOG);
    for (int y = CART_TOP + 16; y < CART_BOTTOM; y += 12)
        ground_strip(BOSS_HOME_X - 9, BOSS_HOME_X + 9, y, y + 4, 70, RGB15(13, 8, 4));
    gfx_glow(coming);
    rgb steel = coming && (frame & 8) ? RGB15(31, 14, 3) : RGB15(20, 21, 23);
    for (int i = -1; i <= 1; i += 2)
        ground_strip(BOSS_HOME_X + i * 6 - 1, BOSS_HOME_X + i * 6 + 1, CART_TOP + 8, CART_BOTTOM,
                     150, steel);
    if (coming)
    {
        glPolyFmt(POLY_ALPHA(10) | POLY_CULL_NONE | POLY_ID(61) | POLY_FOG);
        ground_strip(BOSS_HOME_X - CART_HALF, BOSS_HOME_X + CART_HALF, CART_TOP, CART_BOTTOM, 210,
              RGB15(31, 13, 2));
    }
    gfx_glow(false);
}

static void cart(const BossView *b, int frame)
{
    if (!b->cart || b->cart >= CART_RUN)
        return;
    int32_t x = BOSS_HOME_X * 256, z = boss_cart_y(b->cart) * 256;
    int32_t y = world_height(x, z);
    glPolyFmt(SOLID);
    glPushMatrix();
    gfx_translate(x, y, z);
    gfx_box(&(Box){ 0, 7, 0, 15, 20, 20, 32, TILE_PLANKS, TILE_PLANKS, TILE_ORE }, WHITE);
    gfx_box(&(Box){ 0, 9, 0, 16, 3, 21, 32, TILE_PLATE, TILE_PLATE, TILE_PLATE }, WHITE);
    gfx_box(&(Box){ 0, 27, 0, 12, 9, 16, 12, TILE_ORE, TILE_ORE, TILE_ORE }, WHITE);
    for (int i = 0; i < 4; i++)
        plain(i & 1 ? 12 : -12, 0, i & 2 ? 12 : -12, 2, 9, 4, 32, RGB15(8, 8, 9));
    glPopMatrix(1);
    if (frame % 3 == 0)
        effects_dust(x, y, z - FX(0.6));
}

void creature_ground(const BossView *b, int frame)
{
    // Csak akkor kell, ha a pálya környéke be van töltve és látszik.
    int32_t dx = gfx_origin[0] - BOSS_HOME_X * 256;
    int32_t dz = gfx_origin[2] - (CART_TOP + CART_BOTTOM) * 128;
    if (dx < -FX(12) || dx > FX(12) || dz < -FX(16) || dz > FX(16))
        return;
    rails(b, frame);
    cart(b, frame);
    if (b->state != BOSS_WINDUP)
        return;

    // A belső kör nő: amikor kitölti a külsőt, lecsap.
    int32_t x = b->mark_x * 256, z = b->mark_y * 256;
    int32_t radius = (b->attack == ATTACK_PURPLE ? BOSS_SHARE_R
                      : b->attack == ATTACK_RED ? 30 : BOSS_HIT_R) * 256;
    ground_warning(x, z, radius, (b->span - b->timer) * 256 / (b->span ? b->span : 1),
                   signal_color(b->attack));
}

// --- Események --------------------------------------------------------------

static void blast(int mx, int my, rgb color)
{
    int32_t x = mx * 256, z = my * 256, y = world_height(x, z);
    effects_burst(x, y + FX(0.3), z, color);
    for (int i = 0; i < 6; i++)
        effects_dust(x, y, z);
}

const char *creature_events(const HostPacket *view, int local)
{
    static uint8_t landed, broken, dodged[NET_MAX_PLAYERS], last_attack;
    static int dodge_left;
    const BossView *b = &view->boss;
    const ArenaMob *m = &view->mobs[BOSS];
    const PlayerPacket *me = &view->players[local];

    if (b->landed != landed && m->hp)
        blast(b->mark_x, b->mark_y, signal_color(last_attack));
    if (b->broken != broken && m->hp)
    {
        blast(m->x, m->y, RGB15(10, 28, 31));
        blast(m->x, m->y, WHITE);
    }
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &view->players[i];
        if (a->id && b->dodged[i] != dodged[i])
        {
            int32_t x = a->x * 256, z = a->y * 256;
            effects_puff(x, world_height(x, z), z);
            if (i == local)
                dodge_left = 45;
        }
        dodged[i] = b->dodged[i];
    }
    landed = b->landed;
    broken = b->broken;
    if (b->attack)
        last_attack = b->attack;
    if (dodge_left)
        dodge_left--;

    if (!m->hp || b->state == BOSS_SLEEP || fx_span2(me->x, me->y, m->x, m->y) > 176 * 176)
        return NULL;
    if (b->state == BOSS_DOWN)
        return "Kiütve! Üssétek!";
    if (b->attack == ATTACK_RED)
        return b->need > 1 ? "PIROS: két képesség kell" : "PIROS: képességet rá!";
    if (b->attack == ATTACK_PURPLE)
        return "LILA: álljatok össze!";
    if (dodge_left)
        return "Szép kitérés, +füst";
    if (b->attack == ATTACK_YELLOW)
        return "SÁRGA: gurulj el!";
    if (b->cart)
        return "Csille! Le a sínről!";
    return "Bányarém";
}
