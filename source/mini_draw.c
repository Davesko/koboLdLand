#include "mini_draw.h"

#include "content.h"
#include "creature.h"
#include "fauna.h"
#include "gfx.h"
#include "packs.h"

#define P creature_part
#define YELLOW RGB15(31, 27, 6)
#define RED    RGB15(31, 4, 3)
#define WOOD   RGB15(22, 14, 8)
#define IRON   RGB15(15, 16, 19)
#define BRASS  RGB15(29, 21, 7)

static const struct { uint8_t top, size; } own[] = { // Magasság, nagyítás tizede
    { 44, 16 }, { 46, 16 }, { 62, 15 }, { 58, 15 }, { 56, 16 }, { 60, 15 },
    { 58, 16 }, { 60, 15 }, { 60, 17 }, { 52, 17 }, { 56, 16 }, { 54, 17 },
}, big[] = {
    { 50, 18 }, { 34, 22 }, { 30, 24 }, { 42, 24 }, { 28, 27 }, { 34, 25 }, { 40, 23 }, { 32, 20 }, { 46, 22 }, { 44, 21 },
};

bool mini_own(int kind) { return kind < MOB_BIG_YAK; }

static int tall(int kind) { return mini_own(kind) ? own[kind - MOB_COMPOST].top : big[kind - MOB_BIG_YAK].top; }
static int size(int kind) { return mini_own(kind) ? own[kind - MOB_COMPOST].size : big[kind - MOB_BIG_YAK].size; }

int mini_height(int kind) { return (tall(kind) + (mini_own(kind) ? 0 : 14)) * size(kind) / 10; }

void mini_scale(int kind)
{
    int32_t s = size(kind) * FX_ONE / 10;
    glScalef32(s, s, s);
}

static void box(int x, int y, int z, int w, int h, int d, int top, int tile, rgb color)
{
    gfx_box(&(Box){ x, y, z, w, h, d, top, tile, tile, tile }, color);
}

static void eyes(int side, int y, int z, int s, rgb color)
{
    gfx_glow(true);
    for (int i = -1; i <= 1; i += 2)
        P(i * side, y, z, s, s + 1, 1, 32, color);
    gfx_glow(false);
}

static void glow(int x, int y, int z, int w, int h, int d, int top, rgb color)
{
    gfx_glow(true);
    P(x, y, z, w, h, d, top, color);
    gfx_glow(false);
}

static void crown(int y, int frame)
{
    y += 3 + sinLerp(frame * 260 & 32767) * 2 / FX_ONE;
    gfx_glow(true);
    P(0, y, 0, 6, 3, 6, 34, YELLOW);
    for (int i = 0; i < 4; i++)
        P(i & 1 ? 5 : -5, y + 3, i & 2 ? 5 : -5, 1, 4, 1, 6, YELLOW);
    P(0, y + 1, 6, 1, 2, 1, 20, RED);
    gfx_glow(false);
}

void mini_draw(int kind, bool warning, int frame)
{
    int sway = sinLerp(frame * 260 & 32767) * 3 / FX_ONE, step = sinLerp(frame * 700 & 32767) * 3 / FX_ONE;
    rgb eye = warning ? RED : YELLOW;
    switch (kind)
    {
        case MOB_COMPOST: // Rohadó domb, vasvillával a kezében
            box(0, 0, 0, 22 + sway, 14, 20, 26, TILE_MOSS, RGB15(20, 15, 8));
            box(0, 13, 0, 16, 13, 15, 22, TILE_ASH, RGB15(23, 17, 9));
            box(0, 25, 0, 10, 9, 9, 12, TILE_LEAVES, RGB15(17, 25, 8));
            P(-8, 26, 8, 3, 3, 3, 20, RGB15(29, 10, 8)); // Almacsutka
            P(9, 14, 14, 4, 2, 2, 26, RGB15(30, 27, 10)); // Banánhéj
            box(22, 0, 4, 1, 40, 1, 32, TILE_LOG, WOOD);
            for (int i = -1; i <= 1; i++)
                P(22 + i * 3, warning ? 44 : 38, 4, 1, 9, 1, 4, IRON);
            eyes(5, 19, 15, 2, eye);
            break;
        case MOB_BELLOWS: // Összenyomódó bőrzsák két falap közt, lángoló orral
        {
            int breath = warning ? 13 : 7 + sway;
            for (int i = -1; i <= 1; i += 2)
                P(i * 9, 0, 0, 4, 8, 5, 26, IRON);
            box(0, 7, 0, 18, 4, 14, 32, TILE_PLANKS, WOOD);
            for (int i = 0; i < 3; i++)
                box(0, 11 + i * breath, 0, i & 1 ? 13 : 16, breath, 12, 26, TILE_LEATHER, RGB15(24, 13, 9));
            box(0, 11 + 3 * breath, 0, 18, 4, 14, 32, TILE_PLANKS, WOOD);
            box(0, 14, 16, 4, 6, 7, 20, TILE_PLATE, IRON);
            glow(0, 15, 24, 3, 5, 2, 4, RGB15(31, 16, 3));
            eyes(8, 14 + 2 * breath, 13, 2, eye);
            break;
        }
        case MOB_COFFIN: // Álló koporsó, a fedele nyitva, bent csak két szem
            box(0, 0, 0, 13, 40, 8, 38, TILE_PLANKS, WOOD);
            box(0, 39, 0, 16, 16, 8, 20, TILE_PLANKS, WOOD);
            P(0, 5, 8, 9, 42, 1, 34, RGB15(3, 2, 4));
            glPushMatrix();
            glTranslatef32(-15 * UNIT, 0, 8 * UNIT);
            glRotateYi(warning ? -9000 : -5200 - sway * 200);
            box(13, 2, 0, 13, 50, 1, 28, TILE_PLANKS, RGB15(25, 16, 9));
            P(13, 26, 2, 2, 16, 1, 32, BRASS);
            P(13, 34, 2, 6, 3, 1, 32, BRASS);
            glPopMatrix(1);
            for (int i = -1; i <= 1; i += 2)
                box(i * 18, 18 + i * sway, 8, 3, 14, 4, 26, TILE_RIBS, WHITE);
            eyes(4, 37, 10, 2, eye);
            break;
        case MOB_DIVER: // Réz búvársisak, ólomcipő
            for (int i = -1; i <= 1; i += 2)
            {
                box(i * 7, 0, i * step, 6, 6, 8, 30, TILE_PLATE, IRON);
                box(i * 7, 6, i * step, 4, 10, 4, 34, TILE_CLOTH, RGB15(17, 15, 10));
                box(i * 17, warning ? 28 : 16, 3, 4, 17, 5, 26, TILE_CLOTH, RGB15(19, 17, 11));
            }
            box(0, 15, 0, 13, 20, 10, 28, TILE_CLOTH, RGB15(20, 18, 12));
            box(0, 34, 0, 14, 4, 12, 26, TILE_PLATE, BRASS);
            box(0, 37, 0, 12, 18, 12, 22, TILE_PLATE, BRASS);
            P(0, 41, 12, 8, 9, 1, 30, RGB15(5, 12, 15));
            for (int i = -1; i <= 1; i++)
                P(i * 5, 41, 13, 1, 9, 1, 32, BRASS);
            P(0, 54, 0, 3, 4, 3, 24, IRON);
            eyes(3, 44, 13, 2, eye);
            break;
        case MOB_CENSER: // Láncon lógó füstölő, inog és ég
            glPushMatrix();
            glTranslatef32(0, 56 * UNIT, 0);
            glRotateZi(sway * (warning ? 700 : 300));
            for (int i = -1; i <= 1; i += 2)
                P(i * 7, -26, 0, 1, 26, 1, 8, BRASS);
            box(0, -30, 0, 12, 8, 12, 14, TILE_ENGRAVED, BRASS);
            box(0, -44, 0, 10, 14, 10, 46, TILE_ENGRAVED, BRASS);
            P(0, -49, 0, 4, 5, 4, 44, BRASS);
            gfx_glow(true);
            for (int i = -1; i <= 1; i++)
                P(i * 7, -39, 12, 2, 6, 1, 14, RGB15(31, 17, 4));
            gfx_glow(false);
            eyes(5, -27, 12, 2, eye);
            glPopMatrix(1);
            for (int i = 0; i < 3; i++)
                P((i - 1) * 9, 30 + (frame + i * 14) % 34, -8, 3, 4, 3, 24, RGB15(18, 17, 20));
            break;
        case MOB_SPYGLASS: // Háromlábú távcső, a lencséje a szeme
            for (int i = -1; i <= 1; i += 2)
                box(i * 11, 0, 6 + i * step, 2, 30, 2, 22, TILE_LOG, WOOD);
            box(0, 0, -11, 2, 30, 2, 22, TILE_LOG, WOOD);
            P(0, 28, 0, 6, 6, 6, 26, IRON);
            glPushMatrix();
            glTranslatef32(0, 42 * UNIT, 0);
            glRotateXi(warning ? 2200 : sway * 150);
            box(0, -6, -14, 6, 12, 9, 32, TILE_PLATE, BRASS);
            box(0, -8, 3, 8, 16, 10, 32, TILE_PLATE, RGB15(20, 9, 8));
            box(0, -10, 15, 10, 20, 4, 32, TILE_PLATE, BRASS);
            glow(0, -7, 19, 7, 14, 1, 32, warning ? RED : RGB15(16, 26, 31));
            P(0, -3, 20, 3, 6, 1, 32, RGB15(2, 2, 4));
            glPopMatrix(1);
            break;
        case MOB_SCALES: // Patikamérleg, a serpenyői billegnek
        {
            int tilt = warning ? 9 : sway * 2;
            box(0, 0, 0, 15, 6, 12, 26, TILE_PLATE, IRON);
            box(0, 6, 0, 4, 40, 4, 26, TILE_PLATE, BRASS);
            P(0, 46, 0, 28, 3, 2, 32, BRASS);
            P(0, 48, 0, 4, 7, 4, 10, YELLOW);
            for (int i = -1; i <= 1; i += 2)
            {
                P(i * 26, 22 + i * tilt, 0, 1, 25 - i * tilt, 1, 8, IRON);
                box(i * 26, 18 + i * tilt, 0, 11, 4, 11, 38, TILE_PLATE, BRASS);
                P(i * 26, 22 + i * tilt, 0, 5, i < 0 ? 9 : 5, 5, 24, i < 0 ? IRON : YELLOW);
            }
            eyes(5, 34, 5, 3, eye);
            break;
        }
        case MOB_CABINET: // Iratszekrény, a fiókjai harapnak
            box(0, 0, 0, 17, 54, 13, 32, TILE_PLATE, RGB15(15, 19, 16));
            for (int i = 0; i < 4; i++)
            {
                int out = warning ? 9 - i * 2 : (frame / 24 % 4 == i) * 5;
                box(0, 3 + i * 13, 5 + out, 14, 10, 9, 32, TILE_PLATE, RGB15(20, 25, 21));
                P(0, 7 + i * 13, 15 + out, 5, 2, 1, 32, IRON);
                if (out)
                    P(2, 12 + i * 13, 4 + out, 9, 4, 5, 32, RGB15(30, 29, 24)); // Kilógó papírok
            }
            for (int i = -1; i <= 1; i += 2)
                P(i * 7, 54, 0, 4, 5, 6, 30, RGB15(28, 26, 20));
            eyes(6, 46, 16, 2, eye);
            break;
        case MOB_TAP: // Sörcsap: hordó has, réz nyak, habos száj
            box(0, 0, 0, 18, 10, 16, 36, TILE_PLANKS, WOOD);
            box(0, 10, 0, 20, 12, 18, 30, TILE_PLANKS, WOOD);
            P(0, 9, 0, 21, 3, 19, 32, IRON);
            box(0, 22, 0, 7, 27, 7, 28, TILE_PLATE, BRASS);
            box(0, 38, 13, 5, 6, 9, 32, TILE_PLATE, BRASS);
            P(0, 30, 19, 3, 9, 3, 40, BRASS);
            glow(0, 30 - (warning ? 22 : 8 + sway), 19, 2, warning ? 22 : 8 + sway, 2, 32, RGB15(31, 24, 8));
            for (int i = -1; i <= 1; i += 2)
                P(i * 13, warning ? 44 : 36 + i * sway, 0, 6, 4, 2, 32, IRON);
            P(0, 49, 0, 3, 11, 3, 44, RGB15(25, 6, 6)); // Fogantyú
            eyes(4, 45, 8, 2, eye);
            break;
        case MOB_DRILL: // Lánctalpas bányafúró, lámpával
            for (int i = -1; i <= 1; i += 2)
                box(i * 15, 0, -2, 5, 11, 18, 28, TILE_RIVET, IRON);
            box(0, 8, -4, 13, 24, 14, 28, TILE_PLATE, RGB15(29, 20, 5));
            P(0, 32, -6, 9, 12, 9, 26, RGB15(24, 16, 4));
            glPushMatrix();
            glTranslatef32(0, 19 * UNIT, 10 * UNIT);
            glRotateXi(8192);
            glRotateYi((warning ? frame * 2600 : frame * 500) & 32767);
            box(0, 0, 0, 10, 12, 10, 24, TILE_ORE, RGB15(24, 25, 28));
            box(0, 12, 0, 8, 16, 8, 2, TILE_ORE, WHITE);
            glPopMatrix(1);
            glow(0, 44, 0, 3, 4, 3, 24, YELLOW);
            eyes(5, 36, 4, 2, eye);
            break;
        case MOB_SHAKER: // Sószóró csuhában, glóriával
            box(0, 0, 0, 15, 26, 13, 24, TILE_CLOTH, RGB15(21, 24, 28));
            box(0, 25, 0, 11, 18, 11, 32, TILE_GEM, RGB15(27, 30, 31));
            box(0, 42, 0, 12, 8, 12, 18, TILE_PLATE, RGB15(24, 25, 27));
            for (int i = 0; i < 3; i++)
                P(i * 5 - 5, 48, 3, 1, 3, 1, 32, RGB15(4, 4, 5));
            for (int i = -1; i <= 1; i += 2)
                box(i * 17, warning ? 30 : 14 + i * sway, 5, 4, 14, 5, 24, TILE_CLOTH, RGB15(18, 21, 26));
            gfx_glow(true);
            for (int i = 0; i < 4; i++)
                P(i & 1 ? 0 : i ? 9 : -9, 55, i & 1 ? i - 2 > 0 ? 9 : -9 : 0, i & 1 ? 9 : 1, 2, i & 1 ? 1 : 9, 32, YELLOW);
            gfx_glow(false);
            eyes(4, 32, 11, 2, eye);
            break;
        default: // MOB_CHANDELIER: csillár, a karjain járkál
            P(0, 40, 0, 2, 14, 2, 32, BRASS);
            box(0, 24, 0, 9, 16, 9, 18, TILE_GEM, RGB15(27, 24, 31));
            box(0, 14, 0, 6, 10, 6, 48, TILE_GEM, RGB15(22, 20, 31));
            for (int i = 0; i < 6; i++)
            {
                int turn = i * 32768 / 6, lift = i & 1 ? step : -step;
                int x = sinLerp(turn) * 24 / FX_ONE, z = cosLerp(turn) * 24 / FX_ONE;
                P(x / 2, 26, z / 2, 2 + (x < 0 ? -x : x) / 4, 2, 2 + (z < 0 ? -z : z) / 4, 32, BRASS);
                P(x, lift > 0 ? lift : 0, z, 2, 27, 2, 40, BRASS);
                P(x, 29, z, 2, 7, 2, 28, RGB15(30, 29, 25));
                glow(x, 36, z, 2, warning ? 9 : 5, 2, 2, warning ? RED : RGB15(31, 22, 6));
            }
            eyes(4, 30, 9, 2, eye);
            break;
        case MOB_BIG_YAK: case MOB_BIG_JELLY: case MOB_BIG_SALAMANDER: case MOB_BIG_EYE: case MOB_BIG_MIMIC:
        case MOB_BIG_SQUIRREL: case MOB_BIG_KEG: case MOB_BIG_BAT: case MOB_BIG_CACTUS: case MOB_BIG_DRAGONET:
            crown(tall(kind), frame);
            break;
    }
}
