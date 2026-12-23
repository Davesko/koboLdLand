#define GFX_LISTS
#include "critters.h"

#include "content.h"
#include "creature.h"
#include "gfx.h"

#define P creature_part
#define YELLOW RGB15(31, 27, 4)
#define RED    RGB15(31, 4, 3)
#define BLACK  RGB15(3, 3, 4)
#define FLAME  RGB15(31, 17, 3)

static int swing(int frame, int speed, int size) { return sinLerp(frame * speed & 32767) * size / FX_ONE; }

static rgb angry(rgb color, bool warning) { return warning ? gfx_mix(color, RGB15(31, 20, 4), 18) : color; }

static void eyes(int side, int y, int z, int size, rgb color)
{
    gfx_glow(true);
    for (int i = -1; i <= 1; i += 2)
        P(i * side, y, z, size, size + 1, 1, 32, color);
    gfx_glow(false);
}

static void legs(int side, int length, int step, rgb color)
{
    for (int i = -1; i <= 1; i += 2)
        P(i * side, 0, i * step, 3, length, 4, 28, color);
}

static void frog(bool warning, int frame)
{
    rgb skin = angry(RGB15(9, 22, 7), warning);
    int puff = warning ? 6 : swing(frame, 500, 2) + 2;
    for (int i = -1; i <= 1; i += 2)
    {
        P(i * 12, 0, -5, 4, 7, 8, 22, skin);
        P(i * 9, 0, 9, 3, 6, 3, 26, skin);
        P(i * 6, 16, 5, 3, 6, 3, 26, skin);
    }
    P(0, 3, 0, 11, 9, 12, 26, skin);
    P(0, 10, 3, 9, 7, 9, 24, skin);
    P(0, 4, 12, 7, 5 + puff, 2 + puff, 24, RGB15(27, 28, 13)); // Torokhólyag
    eyes(6, 18, 8, 2, warning ? RED : YELLOW);
}

static void scrap(bool warning, int frame)
{
    rgb iron = angry(RGB15(16, 14, 14), warning), rust = RGB15(21, 10, 4);
    int step = swing(frame, 1100, 4);
    legs(8, 11, step, rust);
    P(0, 10, 0, 14, 20, 10, 30, iron);
    P(0, 15, 10, 8, 9, 1, 32, BLACK);
    gfx_glow(true);
    P(0, 16, 11, 6, 4 + (frame >> 3 & 3), 1, 20, FLAME);
    gfx_glow(false);
    P(-18, 9 - step / 2, 2, 4, 19, 4, 26, rust);
    P(19, warning ? 22 : 9 + step / 2, 4, 3, 20, 3, 32, iron); // Kályhacső a jobbja
    P(0, 30, 0, 8, 10, 7, 28, rust);
    P(5, 40, -2, 2, 9, 2, 32, iron);
    eyes(4, 34, 7, 2, warning ? RED : YELLOW);
}

static void scarecrow(bool warning, int frame)
{
    rgb straw = RGB15(29, 23, 8), coat = angry(RGB15(17, 8, 6), warning);
    int sway = swing(frame, 600, 4);
    P(0, 0, 0, 2, 16, 2, 32, RGB15(14, 9, 5));
    P(sway / 2, 13, 0, 9, 18, 6, 22, coat);
    P(sway / 2, 26, 0, 21, 4, 3, 32, coat);
    for (int i = -1; i <= 1; i += 2)
        P(i * 23 + sway / 2, warning ? 27 : 19, 2, 2, 9, 2, 14, straw);
    P(sway, 31, 0, 7, 11, 7, 27, straw);
    P(sway, 40, 0, 12, 2, 12, 32, BLACK);
    P(sway, 42, 0, 7, 7, 7, 22, BLACK);
    P(-20 + sway / 2, 13, 5, 2, 8, 2, 20, RGB15(6, 17, 8)); // Üveg
    eyes(3, 35, 7, 1, warning ? RED : BLACK);
}

static void soot(bool warning, int frame)
{
    rgb coal = warning ? RGB15(18, 6, 3) : RGB15(4, 4, 5);
    glTranslatef32(0, (10 + swing(frame, 700, 5)) * UNIT, 0);
    P(0, 0, 0, 12, 20, 12, 24, coal);
    P(0, 4, 0, 15, 12, 15, 26, gfx_mix(coal, WHITE, 3));
    for (int i = -1; i <= 1; i += 2)
    {
        P(i * 9, 20, -3 * i, 2, 6, 2, 0, coal);
        P(i * 5, 22, 4 * i, 1, 5, 1, 0, coal);
    }
    eyes(6, 9, 15, 3, warning ? RED : WHITE);
}

static void phoenix(bool warning, int frame)
{
    rgb ash = RGB15(12, 10, 11), fire = warning ? WHITE : FLAME;
    int flap = swing(frame, 1500, 7);
    P(0, 12, 0, 6, 14, 8, 22, ash);
    P(0, 24, 5, 4, 8, 5, 26, ash);
    P(0, 26, 12, 1, 3, 3, 10, YELLOW);
    gfx_glow(true);
    for (int i = -1; i <= 1; i += 2)
    {
        P(i * 13, 18 + flap / 2, -1, 8, 3, 7, 24, RGB15(24, 8, 3));
        P(i * 24, 20 + flap, -2, 6, 2, 6, 14, fire);
    }
    P(0, 32, 4, 2, 7, 3, 0, fire);
    P(0, 9, -14, 4, 4, 8, 10, fire);
    gfx_glow(false);
    legs(3, 12, 0, YELLOW);
    eyes(3, 28, 10, 1, warning ? RED : BLACK);
}

static void shard(bool warning, int frame)
{
    rgb glass = angry(RGB15(16, 28, 29), warning);
    int turn = swing(frame, 500, 3);
    P(0, 3 + turn / 2, 0, 6, 38, 5, 4, glass);
    for (int i = -1; i <= 1; i += 2)
    {
        P(i * 9, 8 - turn, 3 * i, 4, 23, 3, 3, gfx_mix(glass, WHITE, 8));
        P(i * 15, 14 + turn * i, 0, 2, 13, 3, 2, gfx_mix(glass, RGB15(20, 10, 31), 12));
    }
    eyes(3, 19 + turn / 2, 5, 1, warning ? RED : BLACK);
}

static void walrus(bool warning, int frame)
{
    rgb hide = angry(RGB15(17, 12, 11), warning);
    int heave = swing(frame, 700, 2);
    P(0, 0, -12, 12, 15 + heave, 16, 22, hide);
    P(0, 0, 6, 13, 24 + heave, 9, 26, hide);
    P(0, 1, -30, 9, 5, 6, 20, hide);
    for (int i = -1; i <= 1; i += 2)
    {
        P(i * 16, 0, 8, 6, 4, 6, 20, hide);
        P(i * 4, 11 + heave, 21, 1, 14, 1, 32, WHITE);
    }
    P(0, 22 + heave, 9, 9, 13, 9, 26, hide);
    P(0, 23 + heave, 18, 8, 5, 3, 26, RGB15(26, 21, 17)); // Bajusz
    eyes(5, 30 + heave, 18, 1, warning ? RED : BLACK);
}

static void eye(bool warning, int frame)
{
    int step = swing(frame, 1500, 4), blink = !warning && (frame & 127) < 7;
    legs(5, 13, step, RGB15(26, 17, 17));
    P(0, 11, 0, 14, 26, 14, 27, blink ? RGB15(26, 17, 17) : RGB15(30, 29, 28));
    if (blink)
        return;
    gfx_glow(true);
    P(0, 16, 14, 8, 15, 1, 28, warning ? RED : RGB15(6, 20, 26));
    P(0, 20, 15, 4, 8, 1, 28, BLACK);
    P(2, 25, 16, 1, 2, 1, 32, WHITE);
    gfx_glow(false);
}

static void leech(bool warning, int frame)
{
    rgb skin = angry(RGB15(15, 5, 11), warning);
    for (int i = 0; i < 4; i++)
        P(swing(frame * 700 + i * 5000, 1, 4), 0, -20 + i * 9, 5 + i, 6 + i * 2, 6, 25, i & 1 ? skin : gfx_mix(skin, WHITE, 4));
    int rise = warning ? 14 : 5;
    P(0, 4, 13, 7, 14 + rise, 6, 28, skin);
    P(0, 8 + rise, 19, 5, 9, 1, 30, RGB15(28, 9, 12));
    for (int i = -1; i <= 1; i += 2)
        P(i * 3, 13 + rise, 20, 1, 4, 1, 32, WHITE);
}

static void skull(bool warning, int frame)
{
    rgb bone = angry(RGB15(29, 28, 23), warning);
    int hop = swing(frame, 1300, 3), jaw = warning ? 6 : 2;
    hop = hop < 0 ? -hop : hop;
    P(0, hop, 2, 8, 6, 9, 28, bone);
    P(0, 6 + jaw + hop, 0, 13, 20, 13, 25, bone);
    for (int i = -1; i <= 1; i += 2)
    {
        P(i * 5, 13 + jaw + hop, 13, 4, 7, 1, 28, BLACK);
        P(i * 3, 5 + jaw + hop, 12, 1, 4, 1, 32, WHITE);
    }
    P(0, 10 + jaw + hop, 13, 2, 3, 1, 0, BLACK);
    eyes(5, 15 + jaw + hop, 14, 1, warning ? RED : RGB15(10, 31, 14));
}

static void candle(bool warning, int frame)
{
    rgb wax = RGB15(30, 28, 22);
    int lean = swing(frame, 500, 2), lick = frame >> 2 & 3;
    P(0, 0, 0, 13, 3, 13, 30, RGB15(24, 18, 6));
    P(0, 3, 0, 8, 28, 8, 31, wax);
    P(7, 16, 4, 2, 11, 2, 26, wax); // Lecsurgó viasz
    P(-6, 9, 6, 2, 14, 2, 26, wax);
    P(lean, 31, 0, 1, 4, 1, 32, BLACK);
    gfx_glow(true);
    P(lean, 34, 0, 4, 11 + lick + (warning ? 7 : 0), 4, 0, warning ? RED : FLAME);
    P(lean, 34, 0, 2, 6 + lick, 2, 0, RGB15(31, 30, 18));
    gfx_glow(false);
    P(0, 14, 8, 3, 2, 1, 32, BLACK);
    eyes(4, 21, 8, 1, warning ? RED : BLACK);
}

static void gargoyle(bool warning, int frame)
{
    rgb stone = angry(RGB15(11, 11, 14), warning);
    int breath = swing(frame, 400, 1), wide = warning ? 9 : 0;
    legs(9, 11, 0, stone);
    P(0, 8, -1, 12, 18 + breath, 10, 24, stone);
    for (int i = -1; i <= 1; i += 2)
    {
        P(i * 14, 4, 7, 4, 20, 4, 26, stone);
        P(i * (17 + wide), 20, -9, 8 + wide / 2, 20, 2, 8, gfx_mix(stone, 0, 6));
        P(i * 6, 40 + breath, 4, 2, 9, 2, 0, stone);
    }
    P(0, 25 + breath, 6, 9, 15, 9, 26, stone);
    P(0, 26 + breath, 16, 5, 6, 3, 24, gfx_mix(stone, WHITE, 5));
    eyes(5, 34 + breath, 15, 1, warning ? RED : FLAME);
}

static void mirror(bool warning, int frame)
{
    rgb gold = RGB15(25, 18, 6);
    int lean = swing(frame, 500, 2);
    legs(9, 7, swing(frame, 1300, 3), gold);
    P(lean, 6, 0, 16, 42, 3, 30, gold);
    P(lean, 10, 3, 12, 33, 1, 30, warning ? RGB15(31, 15, 11) : RGB15(20, 27, 31));
    P(lean - 5, 18, 4, 2, 20, 1, 32, WHITE);
    P(lean, 48, 0, 6, 5, 3, 8, gold);
    P(lean, 18, 4, 6, warning ? 6 : 2, 1, 24, BLACK);
    eyes(5, 31, 4, 2, warning ? RED : BLACK);
}

static void keg(bool warning, int frame)
{
    rgb wood = angry(RGB15(19, 11, 5), warning), hoop = RGB15(12, 12, 13);
    int rock = swing(frame, 900, 2);
    legs(7, 6, swing(frame, 1300, 4), BLACK);
    gfx_box(&(Box){ rock, 5, 0, 13, 28, 13, 28, TILE_BARK, TILE_BARK, TILE_PLANKS }, wood);
    P(rock, 9, 0, 14, 3, 14, 32, hoop);
    P(rock, 24, 0, 14, 3, 14, 32, hoop);
    P(rock, 14, 15, 2, 3, 4, 28, YELLOW); // Csap
    gfx_glow(true);
    P(rock + 3, 33, 2, 6, 3 + (frame >> 3 & 3), 5, 22, WHITE);
    P(rock - 5, 33, -3, 4, 5 + (warning ? 7 : 0), 4, 20, RGB15(31, 30, 22));
    gfx_glow(false);
    eyes(5, 19, 14, 2, warning ? RED : YELLOW);
}

static void mug(bool warning, int frame)
{
    rgb clay = angry(RGB15(24, 15, 8), warning);
    int step = swing(frame, 1300, 4);
    legs(6, 8, step, RGB15(14, 8, 4));
    P(0, 7, 0, 12, 24, 12, 30, clay);
    P(0, 29, 0, 13, 3, 13, 32, gfx_mix(clay, WHITE, 6));
    P(17, 13, 0, 2, 13, 2, 32, clay); // Füle
    P(14, 24, 0, 4, 3, 2, 32, clay);
    P(14, 12, 0, 4, 3, 2, 32, clay);
    P(0, 12, 12, 7, warning ? 7 : 3, 1, 24, BLACK);
    P(0, 32, 0, 10, 1, 10, 32, BLACK);
    eyes(5, 21, 12, 2, warning ? RED : WHITE);
}

static void dragonet(bool warning, int frame)
{
    rgb scale = angry(RGB15(26, 17, 7), warning), belly = RGB15(30, 26, 15);
    int flap = swing(frame, 1000, 7), step = swing(frame, 1300, 3);
    for (int i = -1; i <= 1; i += 2)
    {
        P(i * 8, 0, 7 + i * step, 3, 10, 4, 26, scale);
        P(i * 8, 0, -8 - i * step, 3, 10, 4, 26, scale);
        P(i * 16, 25 + flap / 2, -3, 8, 2, 9, 26, RGB15(21, 7, 4));
        P(i * 28, 27 + flap, -5, 6, 2, 7, 10, RGB15(21, 7, 4));
        P(i * 4, 37, 17, 1, 7, 1, 0, belly);
    }
    P(0, 8, 0, 10, 15, 14, 24, scale);
    P(0, 7, 2, 7, 3, 12, 32, belly);
    P(0, 18, 13, 5, 14, 5, 26, scale);
    P(0, 27, 19, 6, 10, 8, 24, scale);
    P(swing(frame, 800, 4), 7, -21, 3, 6, 9, 10, scale);
    if (warning)
    {
        gfx_glow(true);
        P(0, 27, 31, 3, 5, 5, 30, FLAME);
        gfx_glow(false);
    }
    eyes(5, 32, 26, 1, warning ? RED : BLACK);
}

static void ant(bool warning, int frame)
{
    rgb shell = angry(RGB15(17, 5, 4), warning);
    int step = swing(frame, 2100, 3);
    for (int i = -1; i <= 1; i += 2)
    {
        for (int k = -1; k <= 1; k++)
            P(i * 11, 0, k * 7 + (k ? step : -step) * i, 5, 9, 1, 14, shell);
        P(i * 4, 24, 17, 1, 10, 1, 32, shell);
        P(i * 4, 9, 24, 1, 3, 4, 14, YELLOW);
    }
    P(0, 7, -13, 9, 13, 10, 20, shell);
    P(0, 8, 1, 5, 8, 6, 26, shell);
    P(0, 9, 13, 8, 14, 7, 26, shell);
    P(0, 13, 20, 4, 3, 1, 0, WHITE); // Gallér
    eyes(6, 17, 19, 1, warning ? RED : WHITE);
}

static void trap(bool warning, int frame)
{
    rgb stem = RGB15(7, 19, 6), flesh = angry(RGB15(26, 6, 13), warning);
    int sway = swing(frame, 500, 3), open = warning ? 9 : 3;
    for (int i = -1; i <= 1; i += 2)
    {
        P(i * 13, 1, 0, 9, 3, 5, 14, stem);
        P(0, 1, i * 12, 5, 3, 8, 14, stem);
    }
    P(sway / 2, 0, 0, 3, 24, 3, 28, stem);
    P(sway, 21, 4, 12, 5, 13, 28, flesh);
    P(sway, 26 + open, 2, 12, 8, 13, 20, gfx_mix(stem, WHITE, 3));
    for (int i = -2; i <= 2; i++)
    {
        P(sway + i * 5, 26, 16, 1, 5, 1, 0, WHITE);
        P(sway + i * 5, 23 + open, 15, 1, 4, 1, 32, WHITE);
    }
    eyes(6, 29 + open, 15, 2, warning ? RED : YELLOW);
}

static void lighter(bool warning, int frame)
{
    rgb shell = warning ? RGB15(31, 12, 5) : RGB15(5, 16, 26), steel = RGB15(24, 25, 27);
    legs(5, 6, swing(frame, 1500, 4), steel);
    P(0, 5, 0, 10, 28, 7, 32, shell);
    P(0, 9, 7, 7, 8, 1, 32, gfx_mix(shell, WHITE, 8));
    P(0, 33, 0, 10, 7, 7, 32, steel);
    P(6, 40, 0, 3, 5, 3, 26, steel);
    gfx_glow(true);
    P(-3, 40, 0, 3, 10 + (frame >> 2 & 3) + (warning ? 9 : 0), 3, 0, FLAME);
    gfx_glow(false);
    eyes(4, 23, 7, 2, warning ? RED : WHITE);
}

static void jelly(bool warning, int frame)
{
    rgb skin = angry(RGB15(24, 13, 28), warning);
    int pulse = swing(frame, 600, 3);
    glTranslatef32(0, (14 + pulse) * UNIT, 0);
    for (int i = 0; i < 4; i++)
        P(i & 1 ? 7 : -7, -10 + pulse * (i & 2 ? 1 : -1), i & 2 ? 6 : -6, 1, 16, 1, 32, gfx_mix(skin, WHITE, 8));
    P(0, 5, 0, 16 - pulse, 7, 16 - pulse, 27, skin);
    P(0, 12, 0, 12 - pulse, 9, 12 - pulse, 14, gfx_mix(skin, WHITE, 6));
    gfx_glow(true);
    P(0, 1, 0, 5, 4, 5, 32, warning ? RED : RGB15(16, 31, 28));
    gfx_glow(false);
    eyes(6, 7, 16 - pulse, 1, warning ? RED : BLACK);
}

// A három család: öltöny, kalap és kobold orr. A színük és a kezük különbözik.
static void suit(bool warning, int frame, rgb cloth, rgb trim, rgb skin)
{
    int step = swing(frame, 900, 3);
    cloth = angry(cloth, warning);
    legs(5, 12, step, gfx_mix(cloth, BLACK, 12));
    P(0, 11, 0, 11, 17, 8, 24, cloth);
    P(0, 14, 8, 3, 13, 1, 20, RGB15(29, 29, 27)); // Ingmell
    P(0, 15, 9, 1, 10, 1, 14, trim);              // Nyakkendő
    P(-14, 12 - step / 2, 1, 3, 15, 4, 28, cloth);
    P(0, 28, 1, 8, 10, 8, 26, skin);
    P(0, 29, 10, 4, 4, 5, 22, skin); // Orr
    for (int i = -1; i <= 1; i += 2)
        P(i * 9, 31, -1, 3, 8, 2, 12, skin);
    P(0, 37, 1, 13, 2, 12, 32, BLACK);
    P(0, 39, 0, 8, 6, 8, 26, cloth);
    P(0, 39, 0, 9, 2, 9, 32, trim);
    eyes(4, 33, 9, 1, warning ? RED : YELLOW);
}

static void hand(bool warning, int frame)
{
    suit(warning, frame, RGB15(6, 7, 13), RGB15(24, 24, 28), RGB15(17, 13, 20));
    P(15, warning ? 24 : 12, warning ? 8 : 2, 5, 9, 5, 24, RGB15(29, 29, 30)); // Fehér kesztyű
}

static void spoon(bool warning, int frame)
{
    suit(warning, frame, RGB15(17, 9, 4), RGB15(28, 21, 5), RGB15(20, 15, 7));
    int lift = warning ? 14 : 0;
    P(16, 10 + lift, 4, 1, 22, 1, 32, RGB15(22, 22, 24));
    P(16, 30 + lift, 4, 5, 9, 2, 22, RGB15(25, 25, 27));
}

static void sock(bool warning, int frame)
{
    suit(warning, frame, RGB15(20, 5, 14), RGB15(31, 22, 28), RGB15(12, 18, 13));
    int swinging = warning ? 12 : swing(frame, 700, 4);
    P(15, 14, 3, 2, 12, 3, 28, RGB15(31, 22, 28)); // Kővel tömött zokni
    P(15 + swinging / 3, 5, 3 + swinging, 5, 10, 6, 22, RGB15(31, 22, 28));
}

static const struct { void (*draw)(bool warning, int frame); uint8_t kind, height; } critters[] = {
    { frog, MOB_FROG, 30 }, { scrap, MOB_SCRAP, 54 }, { scarecrow, MOB_SCARECROW, 54 }, { soot, MOB_SOOT, 44 },
    { phoenix, MOB_PHOENIX, 46 }, { shard, MOB_SHARD, 48 }, { walrus, MOB_WALRUS, 44 }, { eye, MOB_EYE, 44 },
    { leech, MOB_LEECH, 38 }, { skull, MOB_SKULL, 38 }, { candle, MOB_CANDLE, 54 }, { gargoyle, MOB_GARGOYLE, 56 },
    { mirror, MOB_MIRROR, 58 }, { keg, MOB_KEG, 46 }, { mug, MOB_MUG, 40 }, { dragonet, MOB_DRAGONET, 50 },
    { ant, MOB_ANT, 40 }, { trap, MOB_TRAP, 50 }, { lighter, MOB_LIGHTER, 58 }, { jelly, MOB_JELLY, 44 },
    { hand, MOB_HAND, 52 }, { spoon, MOB_SPOON, 52 }, { sock, MOB_SOCK, 52 },
};

static int find(int kind)
{
    for (unsigned i = 0; i < sizeof(critters) / sizeof(critters[0]); i++)
        if (critters[i].kind == kind)
            return i;
    return -1;
}

int critter_height(int kind)
{
    int i = find(kind);
    return i < 0 ? 0 : critters[i].height;
}

void critter_draw(int kind, bool warning, int frame)
{
    int i = find(kind);
    if (i >= 0)
        critters[i].draw(warning, frame);
}
