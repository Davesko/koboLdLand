#include "quest_draw.h"

#include <stdlib.h>

#include "effects.h"
#include "gear.h"
#include "gfx.h"
#include "kobold.h"
#include "quest_ink.h"
#include "story_game.h"

#define SOLID (POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(7) | POLY_FOG)

static void part(int x, int y, int z, int w, int h, int d, int top, int tile, rgb color)
{
    gfx_box(&(Box){ x, y, z, w, h, d, top, tile, tile, tile }, color);
}

static void plain(int x, int y, int z, int w, int h, int d, rgb color) { part(x, y, z, w, h, d, 32, TILE_PLAIN, color); }

// --- A kisjátékok táblái ---------------------------------------------------------

static const rgb tag_color[LIMBS] = { RGB15(31, 9, 9), RGB15(10, 18, 31), RGB15(12, 28, 8), RGB15(31, 26, 6) };
static const rgb coat_color[4] = { RGB15(18, 12, 7), RGB15(29, 6, 5), RGB15(30, 29, 25), RGB15(31, 24, 5) };

#define BOARD_W 40 // Fél szélesség
#define BOARD_H 42

static void board(rgb back)
{
    part(0, -2, -3, BOARD_W + 3, BOARD_H + 5, 1, 32, TILE_PLANKS, RGB15(24, 16, 9));
    plain(0, 0, -1, BOARD_W, BOARD_H, 1, back);
}

static void draw_find(const QuestClue *c, int frame)
{
    bool ice = c->game == TASK_ICE;
    board(ice ? RGB15(12, 20, 28) : RGB15(5, 14, 5));
    rgb line = ice ? RGB15(18, 26, 31) : RGB15(8, 19, 7);
    for (int k = 1; k < 4; k++)
        plain(-BOARD_W + k * BOARD_W / 2, 0, 1, 1, BOARD_H, 1, line);
    for (int k = 1; k < 3; k++)
        plain(0, k * BOARD_H / 3, 1, BOARD_W, 1, 1, line);
    int x = -BOARD_W + c->at_x * 2 * BOARD_W / 256, y = BOARD_H - c->at_y * BOARD_H / 256;
    int beat = (frame & 31) < 8;
    if (ice)
    {
        plain(x - 3, y - 1, 2, 3 + beat, 6, 2, RGB15(31, 6, 8));
        plain(x + 3, y - 1, 2, 3 + beat, 6, 2, RGB15(31, 6, 8));
        plain(x, y - 5, 2, 4 + beat, 5, 2, RGB15(31, 6, 8));
        return;
    }
    rgb cloth = RGB15(26, 22, 31);
    plain(x, y + 1, 2, 7, 5, 1 + beat, cloth);
    plain(x - 4, y - 6, 2, 3, 8, 1 + beat, cloth);
    plain(x + 4, y - 6, 2, 3, 8, 1 + beat, cloth);
}

static void draw_skeleton(const QuestClue *c, int frame)
{
    board(RGB15(6, 7, 11));
    rgb bone = RGB15(30, 29, 24), faint = RGB15(14, 15, 18);
    #define HAVE(k) (c->placed >> (k) & 1 ? bone : faint)
    plain(0, 31, 2, 6, 8, 2, HAVE(0));
    plain(0, 28, 2, 4, 3, 2, HAVE(0));
    plain(-3, 34, 4, 1, 2, 1, RGB15(2, 2, 3));
    plain(3, 34, 4, 1, 2, 1, RGB15(2, 2, 3));
    plain(0, 17, 1, 1, 11, 1, HAVE(1));
    for (int k = 0; k < 3; k++)
        plain(0, 18 + k * 3, 2, 7 - k / 2, 1, 1, HAVE(1));
    plain(0, 13, 2, 6, 3, 1, HAVE(2));
    #undef HAVE
    for (int k = 0; k < LIMBS; k++)
    {
        int x = k & 1 ? k < 2 ? 14 : 6 : k < 2 ? -14 : -6;
        bool done = c->placed >> (3 + c->tag[k]) & 1;
        plain(x, k < 2 ? 13 : 2, 2, 2, 11, 1, done ? bone : tag_color[c->tag[k]]);
        if (!done) // A cédula messzebbről is látszik
            plain(x + (k & 1 ? 9 : -9), k < 2 ? 15 : 4, 2 + (frame >> 4 & 1), 5, 7, 1, tag_color[c->tag[k]]);
    }
}

static void draw_code(const QuestClue *c)
{
    static const uint16_t faces[6] = { 0x010, 0x044, 0x054, 0x145, 0x155, 0x16d };
    board(RGB15(14, 8, 4));
    for (int i = 0; i < 3; i++)
    {
        int x = -26 + i * 26;
        plain(x, 10, 1, 11, 22, 1, RGB15(30, 29, 25));
        for (int k = 0; k < 9; k++)
            if (faces[c->code[i]] >> k & 1)
                plain(x + (k % 3 - 1) * 7, 26 - k / 3 * 7, 2, 2, 4, 1, RGB15(4, 3, 5));
    }
}

static void draw_pattern(const QuestClue *c)
{
    board(RGB15(3, 3, 4));
    for (int y = 0; y < GATE_H; y++)
        for (int x = 0; x < GATE_W; x++)
        {
            // Az egyforma szomszédok egy lapban mennek ki.
            int wide = 1;
            while (x + wide < GATE_W && c->want[y][x + wide] == c->want[y][x])
                wide++;
            plain(-36 + x * 8 + (wide - 1) * 4, 36 - y * 8, 1, wide * 4, 8, 1, coat_color[c->want[y][x]]);
            x += wide - 1;
        }
    for (int x = 1; x < GATE_W; x++) // Rács, hogy számolni lehessen
        plain(-40 + x * 8, 4, 2, 0, 40, 1, RGB15(3, 3, 4));
}

static void draw_eyes(const QuestClue *c, int frame)
{
    board(RGB15(9, 16, 6));
    int open = c->eye == 2 ? 16 : c->eye ? 4 + (frame >> 2 & 1) * 3 : 0;
    for (int s = -1; s <= 1; s += 2)
    {
        int x = 19 * s;
        if (!open)
        {
            plain(x, 18, 1, 13, 3, 1, RGB15(3, 6, 2));
            continue;
        }
        plain(x, 20 - open / 2, 1, 13, open, 1, RGB15(31, 31, 27));
        plain(x, 20 - open / 2, 2, 4, open, 1, c->eye == 2 ? RGB15(31, 4, 3) : RGB15(8, 5, 3));
    }
    if (c->eye == 2) // Összevont szemöldök
        for (int s = -1; s <= 1; s += 2)
            plain(19 * s, 31, 2, 14, 4, 1, RGB15(3, 6, 2));
}

// --- A főszál játékainak táblái ------------------------------------------------------

// Egy kis kép a táblán, két egységnyi pontokból.
static void sketch(int kind, int x, int y, int z, rgb color)
{
    for (int row = 0; row < 8; row++)
        for (int k = 0; k < 8; k++)
        {
            int run = 0;
            while (k + run < 8 && quest_icons[kind][row] >> (7 - k - run) & 1)
                run++;
            if (run)
                plain(x + (k * 2 + run) - 8, y + 14 - row * 2, z, run, 2, 1, color);
            k += run;
        }
}

static void draw_memory(const QuestClue *c)
{
    board(story_colors[8]);
    for (int y = 0; y < PICTURE_SIDE; y++)
        for (int x = 0; x < PICTURE_SIDE; x++)
        {
            int color = picture_at(c->list[0], x, y), wide = 1;
            while (x + wide < PICTURE_SIDE && picture_at(c->list[0], x + wide, y) == color)
                wide++;
            plain(-36 + x * 6 + wide * 3, 38 - y * 3, 1, wide * 3, 3, 1, story_colors[color]);
            x += wide - 1;
        }
    for (int k = 1; k < 3; k++) // A kilenc szilánk határa
    {
        plain(-36 + k * 24, 5, 2, 0, 36, 1, story_colors[7]);
        plain(0, 5 + k * 12, 2, 36, 0, 1, story_colors[7]);
    }
}

static void draw_wanted(const QuestClue *c)
{
    board(RGB15(30, 27, 21));
    for (int k = 0; k < 3; k++) // Amit keres; a megtalált elhalványul
        sketch(c->list[k], -26 + k * 26, 13, 2, c->linked >> k & 1 ? RGB15(24, 21, 16) : RGB15(9, 4, 3));
}

static void draw_suspect(const QuestClue *c)
{
    board(c->show ? RGB15(9, 12, 20) : RGB15(24, 25, 28));
    if (!c->show) // Az Atya elé felhő úszik
    {
        for (int k = 0; k < 4; k++)
            plain(-21 + k * 14, 13 + (k & 1) * 4, 1, 10, 13, 1, RGB15(30, 30, 31));
        return;
    }
    plain(0, 6, 1, 14, 24, 1, RGB15(10, 22, 9));
    for (int s = -1; s <= 1; s += 2)
        plain(18 * s, 19, 1, 7, 4, 1, RGB15(9, 19, 8));
    sketch(c->list[0], 0, 24, 2, RGB15(9, 17, 29));
    sketch(c->list[1], 0, 13, 3, RGB15(3, 3, 4));
    sketch(c->list[2], 0, 4, 2, RGB15(10, 6, 4));
}

static void draw_beat(const QuestClue *c, int frame)
{
    board(RGB15(4, 5, 11));
    for (int s = 0; s < 2; s++)
        plain(s ? 16 : -16, 2, 1, 12, 4 + (frame >> 3 & 1), 1, s ? RGB15(9, 17, 29) : RGB15(29, 7, 6));
    for (int k = c->length - 1; k >= 0; k--) // Fentről hullik, alul kell ütni
    {
        int left = (c->list[k] & 127) * 3, y = 4 + left * 34 / 110;
        if (y <= 37)
            plain(c->list[k] >> 7 ? 16 : -16, y, 2, 7, 4, 1, k ? RGB15(31, 25, 6) : RGB15(31, 31, 24));
    }
}

static void draw_waves(const QuestClue *c, int frame)
{
    board(RGB15(3, 5, 8));
    for (int w = 0; w < 2; w++)
    {
        int pitch = w ? c->now : c->goal;
        rgb color = c->show ? RGB15(12, 31, 12) : w ? RGB15(31, 25, 6) : RGB15(13, 27, 29);
        for (int k = 0; k < 24; k++)
        {
            int a = (k * (500 + pitch * 40) + frame * 500) & 32767;
            plain(-37 + k * 3 + w, 20 + (sinLerp(a) * 14 >> 12), 1 + w, 1, 3, 1, color);
        }
    }
}

static void draw_gauge(const QuestClue *c, int frame)
{
    board(RGB15(8, 8, 13));
    int high = c->now * 34 / 100, shake = c->now > 60 ? frame & 1 : 0;
    plain(shake, 3, 1, 10, 36, 1, RGB15(3, 3, 4));
    plain(shake, 4, 2, 8, 1 + high, 1, c->now > 60 ? RGB15(31, 8, 4) : RGB15(31, 25, 6));
    for (int k = 1; k < 4; k++)
        plain(15 + shake, 3 + k * 9, 2, 4, 1, 1, RGB15(31, 31, 24));
}

static void draw_shove(const QuestClue *c, int frame)
{
    board(RGB15(10, 6, 4));
    int side = c->goal < 0 ? -1 : 1, x = c->now * 24 / 100;
    plain(0, 6, 1, 30, 2, 1, RGB15(15, 16, 21));
    plain(x, 8, 2, 4, 8, 1, RGB15(31, 25, 6)); // Merre csúszik a tálca
    if (!c->goal)
        return;
    int push = frame >> 3 & 3; // Aki mindjárt meglöki
    plain(side * (push - 6), 24, 2, 12, 5, 1, RGB15(31, 13, 3));
    for (int k = 0; k < 4; k++)
        plain(side * (8 + k * 2 + push), 20 + k, 2, 1, 13 - k * 2, 1, RGB15(31, 13, 3));
}

static void draw_recipe(const QuestClue *c, int frame)
{
    board(RGB15(30, 27, 21));
    if (c->step >= c->length)
        return;
    int step = c->list[c->step], turn = step >> 7 ? 1 : -1;
    if (!c->show)
        sketch(step & 127, 0, 14, 2, RGB15(9, 4, 3));
    else
        for (int k = 0; k < 6; k++) // Körbe futó nyíl
        {
            int a = (turn * (frame * 300 + k * 1500)) & 32767;
            plain(sinLerp(a) * 14 >> 12, 19 - (cosLerp(a) * 12 >> 12), 2, 1 + k / 2, 2 + k / 2, 1, RGB15(29, 7, 6));
        }
    for (int k = 0; k < c->length; k++)
        plain(-18 + k * 12, 3, 2, 4, 4, 1, k < c->step ? RGB15(10, 22, 9) : RGB15(20, 17, 13));
}

static void draw_listen(const QuestClue *c, int frame)
{
    board(RGB15(8, 8, 13));
    for (int k = 0; k < 9; k++) // Skála
        plain(-32 + k * 8, 34 - abs(k - 4), 1, 1, 4, 1, k == 8 ? RGB15(12, 31, 12) : RGB15(20, 20, 24));
    int x = -32 + c->now * 64 / 100 + (c->now && !c->show ? (frame >> 1 & 1) : 0);
    for (int k = 0; k < 6; k++)
        plain(x * (k + 1) / 6, 6 + k * 5, 2, 1, 5, 1, c->show ? RGB15(12, 31, 12) : RGB15(31, 13, 3));
    plain(0, 3, 2, 4, 5, 1, RGB15(15, 16, 21));
}

static void draw_steps(const QuestClue *c, int frame)
{
    board(RGB15(4, 5, 11));
    #define PEG_X(i) (-22 + (i) % 3 * 22)
    #define PEG_Y(i) (33 - (i) / 3 * 13)
    int at = frame / 24 % (c->length + 2);
    for (int i = 0; i < 9; i++)
        plain(PEG_X(i), PEG_Y(i), 1, 2, 4, 1, RGB15(15, 16, 21));
    for (int k = 0; k + 1 < c->length; k++)
    {
        int a = c->list[k], b = c->list[k + 1];
        for (int n = 1; n < 6; n++)
            plain(PEG_X(a) + (PEG_X(b) - PEG_X(a)) * n / 6, PEG_Y(a) + 1 + (PEG_Y(b) - PEG_Y(a)) * n / 6, 1, 1, 2, 1, RGB15(21, 10, 26));
    }
    plain(PEG_X(c->list[0]), PEG_Y(c->list[0]) - 1, 2, 4, 6, 1, RGB15(10, 22, 9)); // Innen indul
    if (at < c->length)
        plain(PEG_X(c->list[at]), PEG_Y(c->list[at]) - 1, 3, 3, 6, 1, RGB15(31, 25, 6));
    #undef PEG_X
    #undef PEG_Y
}

static void draw_heaven(const QuestClue *c)
{
    board(RGB15(4, 5, 11));
    #define SKY_X(i) (-BOARD_W + c->star[i][0] * 2 * BOARD_W / 256)
    #define SKY_Y(i) (BOARD_H - 2 - (c->star[i][1] - TOP) * (BOARD_H - 4) / (BOTTOM - TOP))
    for (int k = 0; k < LINKS; k++)
    {
        int a = c->link[k][0], b = c->link[k][1];
        rgb color = c->linked >> k & 1 ? RGB15(10, 22, 9) : RGB15(31, 25, 6);
        for (int n = 1; n < 9; n++)
            plain(SKY_X(a) + (SKY_X(b) - SKY_X(a)) * n / 9, SKY_Y(a) + (SKY_Y(b) - SKY_Y(a)) * n / 9, 1, 1, 1, 1, color);
    }
    for (int i = 0; i < STARS; i++)
        plain(SKY_X(i), SKY_Y(i) - 1, 2, 2, 3, 1, RGB15(31, 31, 28));
    #undef SKY_X
    #undef SKY_Y
}

void quest_draw_clue(const QuestClue *c, int32_t x, int32_t y, int32_t z, int16_t yaw, int frame)
{
    if (c->game == TASK_PEEL || c->game == TASK_SIGN)
        return; // Itt a kéz számít, nincs mit megnézni
    glPolyFmt(SOLID);
    gfx_glow(true);
    glPushMatrix();
    gfx_translate(x, y + FX(1.0), z);
    glRotateYi((yaw + 16384) & 32767);
    glScalef32(FX(1.35), FX(1.35), FX(1.35));
    switch (c->game)
    {
        case TASK_SCRUB: case TASK_ICE: draw_find(c, frame); break;
        case TASK_BONES: draw_skeleton(c, frame); break;
        case TASK_LOCK:  draw_code(c); break;
        case TASK_PAINT: draw_pattern(c); break;
        case TASK_PUZZLE: draw_memory(c); break;
        case TASK_LAMP:  draw_wanted(c); break;
        case TASK_FACE:  draw_suspect(c); break;
        case TASK_DRUM:  draw_beat(c, frame); break;
        case TASK_TUNE:  draw_waves(c, frame); break;
        case TASK_PIPES: draw_gauge(c, frame); break;
        case TASK_BALANCE: draw_shove(c, frame); break;
        case TASK_MIX:   draw_recipe(c, frame); break;
        case TASK_CRACK: draw_listen(c, frame); break;
        case TASK_RUNE:  draw_steps(c, frame); break;
        case TASK_STARS: draw_heaven(c); break;
        default:         draw_eyes(c, frame); break;
    }
    glPopMatrix(1);
    gfx_glow(false);
}

// --- Díszletek ---------------------------------------------------------------------

void quest_draw_sleeper(int32_t x, int32_t y, int32_t z, int16_t yaw, int frame)
{
    static const KoboldLook look = { .skin = 5, .build = BUILD_ROUND, .hair = HAIR_BALD, .beard = BEARD_FULL,
                                     .ears = 2, .eyes = 4 };
    static const Item worn[SLOT_COUNT] = {
        [SLOT_BODY] = { .base_id = ITEM_LEATHER_BODY, .level = 1, .affixes[EXTRA_SEED].extra = SEED_RAG },
    };
    kobold_draw(&look, worn, &(KoboldPose){ .sitting = true }, x, y, z, yaw, frame / 3);
    if (frame % 40 == 0)
        effects_rise(x, y + FX(1.4), z, FX(0.1), 1, RGB15(22, 25, 31));
}

void quest_draw_barrier(bool painted, int32_t x, int32_t y, int32_t z)
{
    glPolyFmt(SOLID);
    glPushMatrix();
    gfx_translate(x, y, z);
    part(0, 0, 0, 5, 34, 5, 28, TILE_LOG, RGB15(22, 15, 9));
    part(0, 34, 0, 7, 3, 7, 12, TILE_PLATE, RGB15(18, 18, 21));
    glTranslatef32(0, 26 * UNIT, 6 * UNIT);
    glRotateZi(5200);
    part(0, -16, 0, 5, 12, 5, 32, TILE_ROCK, RGB15(17, 17, 19)); // Ellensúly
    for (int k = 0; k < 6; k++)
        part(0, -4 + k * 15, 0, 3, 15, 2, 32, painted ? TILE_PLAIN : TILE_PLANKS, painted ? coat_color[1 + (k & 1)] : coat_color[0]);
    glPopMatrix(1);
}

static void wheel(int x, int z, int turn, rgb wood)
{
    glPushMatrix();
    glTranslatef32(x * UNIT, 9 * UNIT, z * UNIT);
    glRotateXi(turn);
    part(0, -9, 0, 2, 18, 9, 32, TILE_LOG, wood);
    part(x < 0 ? -2 : 2, -2, 0, 1, 4, 8, 32, TILE_PLATE, RGB15(16, 16, 19));
    part(x < 0 ? -2 : 2, -8, 0, 1, 16, 2, 32, TILE_PLATE, RGB15(16, 16, 19));
    glPopMatrix(1);
}

// A ló lelépett a rablás elején, ezért a fuvaros magát fogta be.
void quest_draw_cart(int health, int32_t x, int32_t y, int32_t z, int16_t yaw, bool moving, int frame)
{
    static const KoboldLook look = { .skin = 1, .build = BUILD_THIN, .hair = HAIR_MONK, .beard = BEARD_MUSTACHE, .ears = 3 };
    static const Item worn[SLOT_COUNT] = {
        [SLOT_BODY] = { .base_id = ITEM_CLOTH_BODY, .level = 1 }, [SLOT_LEGS] = { .base_id = ITEM_CLOTH_LEGS, .level = 1 },
    };
    int turn = moving ? frame * 260 & 32767 : 0;
    rgb wood = RGB15(25, 16, 8);
    glPolyFmt(SOLID);
    glPushMatrix();
    gfx_translate(x, y, z);
    glRotateYi(yaw);
    if (!health)
        glRotateZi(2600); // Felborult
    part(0, 11, -4, 15, 3, 24, 32, TILE_PLANKS, wood);
    part(-14, 14, -4, 1, 8, 24, 32, TILE_PLANKS, wood);
    part(14, 14, -4, 1, 8, 24, 32, TILE_PLANKS, wood);
    part(0, 14, -27, 15, 8, 1, 32, TILE_PLANKS, wood);
    part(-9, 13, 34, 1, 2, 15, 32, TILE_LOG, wood);
    part(9, 13, 34, 1, 2, 15, 32, TILE_LOG, wood);
    // A rakomány is fogy, ahogy hordják.
    part(-6, 14, -16, 6, 15, 6, 28, TILE_LOG, RGB15(28, 18, 9));
    if (health > 25)
        part(7, 14, -14, 6, 13, 6, 28, TILE_LOG, RGB15(24, 15, 8));
    if (health > 50)
        part(-5, 14, 4, 8, 11, 8, 20, TILE_STRAW, RGB15(30, 26, 14));
    if (health > 75)
        part(8, 14, 6, 5, 9, 6, 32, TILE_PLANKS, RGB15(31, 21, 11));
    if (health > 40) // A ponyvát is elviszik
    {
        part(0, 22, -15, 16, 14, 12, 31, TILE_CLOTH, RGB15(29, 24, 17));
        part(0, 36, -15, 11, 6, 12, 31, TILE_CLOTH, RGB15(31, 26, 19));
    }
    wheel(-18, -16, turn, wood);
    wheel(18, -16, turn, wood);
    wheel(-18, 10, turn, wood);
    wheel(18, 10, turn, wood);
    glPopMatrix(1);
    kobold_draw(&look, worn, &(KoboldPose){ .moving = moving ? 14 : 0, .stride = moving ? frame * 700 & 32767 : 0 },
                x + fx_mul(sinLerp(yaw), FX(1.45)), y, z + fx_mul(cosLerp(yaw), FX(1.45)), yaw, frame);
}
