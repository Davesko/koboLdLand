#define GFX_LISTS
#include "fauna.h"

#include "content.h"
#include "creature.h"
#include "critters.h"
#include "gfx.h"

#define P creature_part
#define YELLOW RGB15(31, 27, 4)
#define RED    RGB15(31, 4, 3)
#define BLACK  RGB15(3, 3, 4)

bool fauna_kind(int kind) { return (kind >= MOB_RABBIT && kind <= MOB_JELLY) || (kind >= MOB_HAND && kind <= MOB_SOCK); }

static int swing(int frame, int speed, int size) { return sinLerp(frame * speed & 32767) * size / FX_ONE; }

static void eyes(int side, int y, int z, int size, rgb color)
{
    gfx_glow(true);
    for (int i = -1; i <= 1; i += 2)
        P(i * side, y, z, size, size + 1, 1, 32, color);
    gfx_glow(false);
}

// Négylábú: minden méret félszélesség, magasság, félhossz. 0, ami nincs neki.
typedef struct
{
    uint8_t leg, thick;                 // A láb hossza és vastagsága
    uint8_t body_w, body_h, body_d;
    uint8_t neck;                       // Ennyivel ül magasabban a feje
    uint8_t head_w, head_h, head_d, snout;
    uint8_t ear, horn, tail, hump;
    rgb coat, dark;                     // dark: láb, fül, orr
    uint8_t height;
} Beast4;

static const Beast4 *four(int kind)
{
    static const Beast4 table[] = {
        [MOB_RABBIT - MOB_RABBIT] = { 3, 2, 5, 8, 7, 3, 4, 7, 4, 1, 10, 0, 2, 0, RGB15(22, 17, 12), RGB15(28, 23, 18), 28 },
        [MOB_DEER - MOB_RABBIT] = { 15, 2, 5, 10, 12, 12, 3, 8, 5, 4, 5, 9, 2, 0, RGB15(23, 14, 7), RGB15(13, 8, 4), 48 },
        [MOB_SHEEP - MOB_RABBIT] = { 7, 2, 9, 14, 12, 2, 4, 9, 5, 2, 3, 0, 2, 0, RGB15(29, 28, 26), RGB15(7, 6, 7), 32 },
        [MOB_GOAT - MOB_RABBIT] = { 10, 2, 6, 11, 11, 7, 4, 8, 5, 4, 3, 11, 2, 0, RGB15(26, 25, 23), RGB15(14, 12, 11), 44 },
        [MOB_CAMEL - MOB_RABBIT] = { 19, 3, 8, 12, 15, 14, 4, 8, 7, 4, 3, 0, 5, 9, RGB15(27, 20, 10), RGB15(18, 12, 6), 58 },
        [MOB_BOAR - MOB_RABBIT] = { 7, 3, 9, 14, 14, 0, 7, 11, 6, 6, 5, 0, 3, 4, RGB15(15, 10, 7), RGB15(8, 5, 4), 34 },
        [MOB_BEAR - MOB_RABBIT] = { 10, 5, 13, 20, 18, 2, 8, 13, 7, 5, 4, 0, 0, 3, RGB15(15, 9, 5), RGB15(9, 5, 3), 46 },
        [MOB_FOX - MOB_RABBIT] = { 7, 2, 5, 9, 11, 3, 5, 8, 5, 5, 6, 0, 10, 0, RGB15(30, 12, 3), RGB15(12, 4, 3), 34 },
        [MOB_POLAR_BEAR - MOB_RABBIT] = { 10, 5, 13, 21, 19, 2, 7, 12, 8, 6, 3, 0, 0, 3, RGB15(29, 30, 31), RGB15(20, 24, 28), 46 },
        [MOB_HYENA - MOB_RABBIT] = { 11, 2, 6, 11, 12, 4, 5, 9, 5, 5, 6, 0, 4, 4, RGB15(23, 18, 10), RGB15(9, 6, 4), 38 },
        [MOB_CROCODILE - MOB_RABBIT] = { 3, 3, 9, 8, 18, 0, 6, 6, 6, 13, 0, 0, 18, 0, RGB15(8, 15, 6), RGB15(5, 9, 4), 22 },
        [MOB_RAT - MOB_RABBIT] = { 3, 2, 6, 9, 9, 0, 4, 7, 5, 4, 4, 0, 13, 0, RGB15(13, 11, 12), RGB15(26, 15, 16), 24 },
        [MOB_BADGER - MOB_RABBIT] = { 5, 3, 9, 11, 13, 0, 5, 8, 6, 5, 3, 0, 5, 0, RGB15(17, 17, 18), RGB15(5, 5, 6), 30 },
        [MOB_IBEX - MOB_RABBIT] = { 12, 2, 7, 12, 11, 6, 4, 8, 5, 4, 3, 17, 2, 0, RGB15(19, 13, 8), RGB15(9, 6, 4), 52 },
        [MOB_OTTER - MOB_RABBIT] = { 3, 2, 5, 7, 14, 2, 4, 7, 5, 3, 2, 0, 14, 0, RGB15(14, 9, 6), RGB15(23, 17, 11), 26 },
        [MOB_HEDGEHOG - MOB_RABBIT] = { 3, 2, 8, 9, 9, 0, 4, 6, 4, 6, 2, 0, 0, 5, RGB15(12, 9, 7), RGB15(23, 17, 11), 28 },
        [MOB_SALAMANDER - MOB_RABBIT] = { 4, 3, 8, 7, 17, 0, 7, 7, 7, 4, 0, 0, 20, 0, RGB15(5, 4, 5), RGB15(31, 15, 2), 24 },
        [MOB_YAK - MOB_RABBIT] = { 9, 4, 13, 21, 17, 0, 8, 13, 6, 5, 3, 8, 5, 6, RGB15(9, 6, 5), RGB15(20, 16, 13), 50 },
        [MOB_MOOSE - MOB_RABBIT] = { 18, 3, 9, 16, 15, 9, 5, 10, 7, 7, 4, 14, 3, 5, RGB15(14, 8, 4), RGB15(8, 5, 3), 66 },
        [MOB_RHINO - MOB_RABBIT] = { 9, 5, 14, 20, 20, 0, 8, 13, 8, 9, 4, 0, 5, 3, RGB15(15, 13, 13), RGB15(9, 8, 9), 44 },
        [MOB_SQUIRREL - MOB_RABBIT] = { 4, 2, 5, 9, 8, 4, 5, 8, 5, 2, 4, 0, 14, 0, RGB15(27, 11, 3), RGB15(29, 24, 17), 34 },
        [MOB_DREAMSHEEP - MOB_RABBIT] = { 7, 2, 10, 15, 12, 2, 4, 9, 5, 2, 3, 0, 2, 0, RGB15(24, 19, 31), RGB15(9, 6, 16), 34 },
    };
    unsigned i = kind - MOB_RABBIT;
    return i < sizeof(table) / sizeof(table[0]) && table[i].leg ? &table[i] : NULL;
}

static void walker(const Beast4 *b, int kind, bool warning, int frame)
{
    int step = swing(frame, 1500, b->leg / 3 + 1);
    rgb coat = warning ? gfx_mix(b->coat, RGB15(31, 20, 4), 20) : b->coat;
    int legs = b->body_w - b->thick, reach = b->body_d - b->thick - 1, back = b->leg + b->body_h;
    for (int i = -1; i <= 1; i += 2)
        for (int k = -1; k <= 1; k += 2)
            P(i * legs, 0, k * reach + i * k * step, b->thick, b->leg + 1, b->thick, 30, b->dark);
    P(0, b->leg, 0, b->body_w, b->body_h, b->body_d, 25, coat);
    if (b->hump)
        P(0, back - 1, kind == MOB_CAMEL ? -1 : b->body_d / 3, b->body_w - 2, b->hump, b->body_d / 2, 14, gfx_mix(coat, 0, 5));
    int y = back + b->neck - b->head_h * 2 / 3, z = b->body_d + b->head_d / 2 + 1;
    if (b->neck > 5)
        P(0, back - 5, b->body_d - 2, 2, b->neck + 5, 3, 28, coat);
    P(0, y, z, b->head_w, b->head_h, b->head_d, 27, kind == MOB_SHEEP || kind == MOB_DREAMSHEEP ? b->dark : coat);
    P(0, y, z + b->head_d + b->snout / 2, b->head_w * 2 / 3, b->head_h / 2 + 1, b->snout / 2 + 1, 27, b->dark);
    for (int i = -1; i <= 1; i += 2)
    {
        if (b->ear)
            P(i * (b->head_w - 1), y + b->head_h - 1, z - 2, kind == MOB_RAT ? 3 : 1, b->ear, 1, kind == MOB_RABBIT ? 26 : 8, b->dark);
        if (b->horn)
        {
            P(i * 3, y + b->head_h, z, 1, b->horn, 1, 20, RGB15(28, 23, 14));
            if (kind == MOB_DEER)
                P(i * 6, y + b->head_h + 5, z, 3, 2, 1, 26, RGB15(28, 23, 14));
            if (kind == MOB_MOOSE)
                P(i * 11, y + b->head_h + 5, z, 8, 9, 2, 32, RGB15(28, 23, 14));
            if (kind == MOB_YAK)
                P(i * 11, y + b->head_h, z, 4, 3, 2, 26, RGB15(28, 23, 14));
        }
        if (kind == MOB_BOAR)
            P(i * 5, y + 2, z + b->head_d + 4, 1, 7, 1, 6, WHITE);
        if (kind == MOB_BADGER)
            P(i * 3, y + 2, z, 1, b->head_h - 1, b->head_d + 1, 30, WHITE);
        if (kind == MOB_YAK)
            P(i * b->body_w, 3, 0, 2, b->body_h, b->body_d - 1, 28, gfx_mix(coat, 0, 5)); // Lelógó szőr
        if (kind == MOB_CROCODILE)
            P(i * 3, y + 4, z + b->head_d + 7, 1, 2, 5, 10, WHITE);
        if (kind == MOB_HYENA)
            P(i * b->body_w, b->leg + 4, -3, 1, 4, 3, 20, b->dark);
    }
    if (b->tail)
        P(swing(frame, 800, 3), b->leg + b->body_h / 2, -b->body_d - b->tail / 2, kind == MOB_CROCODILE ? 5 : 2,
          kind == MOB_FOX ? 7 : 4, b->tail / 2 + 1, 16, kind == MOB_FOX ? WHITE : kind == MOB_RAT ? b->dark : coat);
    if (kind == MOB_RHINO)
        P(0, y + b->head_h - 3, z + b->head_d + 6, 2, 15, 2, 4, WHITE), P(0, y + b->head_h, z + 4, 2, 7, 2, 4, WHITE);
    if (kind == MOB_SQUIRREL)
        P(0, b->leg + 8, -b->body_d - 10, 4, 26, 5, 30, coat), P(0, b->leg + 28, -b->body_d - 5, 4, 7, 6, 22, coat);
    if (kind == MOB_SALAMANDER)
        for (int i = -1; i <= 1; i++)
            P(i * 3, back - 1, i * 9, 3, 2, 3, 26, b->dark);
    if (kind == MOB_HEDGEHOG)
        for (int i = 0; i < 6; i++)
            P(i % 2 * 9 - 4, back - 4, i / 2 * 7 - 9, 3, 12, 3, 0, i & 1 ? b->dark : gfx_mix(coat, WHITE, 5));
    if (kind == MOB_CROCODILE)
        for (int i = -1; i <= 1; i++)
            P(0, back - 1, i * 11, 2, 5, 4, 0, b->dark);
    eyes(b->head_w - 1, y + b->head_h * 3 / 5, z + b->head_d, 1, warning ? RED : kind == MOB_SHEEP || kind == MOB_SALAMANDER || kind == MOB_DREAMSHEEP ? WHITE : BLACK);
}

// Madarak: két lábon, a szárnyuk az oldalukon.
static void bird(int kind, bool warning, int frame)
{
    int step = swing(frame, 1500, 2), flap = warning ? 9 : 0;
    rgb body = RGB15(29, 30, 31), wing = RGB15(17, 19, 22), beak = RGB15(31, 20, 3), head = body;
    int size = 6, tall = 14, bill = 3, neck = 0;
    if (kind == MOB_PENGUIN)
        body = RGB15(30, 30, 30), wing = head = RGB15(4, 5, 8), size = 7, tall = 20;
    else if (kind == MOB_TOUCAN)
        body = RGB15(4, 4, 6), wing = RGB15(3, 9, 24), head = RGB15(31, 29, 20), bill = 8;
    else if (kind == MOB_VULTURE)
        body = RGB15(10, 7, 6), wing = RGB15(6, 4, 5), head = RGB15(29, 16, 14), size = 9, tall = 20, neck = 5, bill = 4;
    else if (kind == MOB_OWL)
        body = RGB15(15, 12, 17), wing = RGB15(9, 7, 13), head = RGB15(19, 16, 20), size = 9, tall = 22, bill = 1;
    if (warning)
        body = gfx_mix(body, RGB15(31, 20, 4), 16);
    for (int i = -1; i <= 1; i += 2)
    {
        P(i * size / 2, 0, 1 + i * step, 2, 5, 3, 26, beak);
        P(i * (size + 1 + flap), 7 + flap / 2, -1, flap ? 8 : 1, flap ? 3 : tall - 5, size - 1, 20, wing);
    }
    P(0, 4, 0, size, tall, size, 24, body);
    P(0, 5, -size - 3, size / 2, 5, 4, 14, wing);
    if (neck)
        P(0, tall + 1, 4, 2, neck + 3, 2, 28, head), P(0, tall, 2, 6, 4, 6, 20, WHITE);
    int y = tall + 3 + neck, big = kind == MOB_OWL ? 8 : 5;
    P(0, y, neck ? 5 : 1, big, big + 4, big, 26, head);
    P(0, y + 2, (neck ? 5 : 1) + big + bill, kind == MOB_TOUCAN ? 3 : 2, kind == MOB_TOUCAN ? 6 : 3, bill, 22, beak);
    if (kind == MOB_OWL)
        for (int i = -1; i <= 1; i += 2)
            P(i * 6, y + 11, 1, 2, 6, 2, 0, wing);
    eyes(big - 2, y + 5, (neck ? 5 : 1) + big, kind == MOB_OWL ? 2 : 1, warning ? RED : kind == MOB_OWL ? YELLOW : BLACK);
}

static void turtle(int frame)
{
    int step = swing(frame, 700, 2);
    rgb skin = RGB15(14, 20, 8), shell = RGB15(17, 12, 6);
    for (int i = -1; i <= 1; i += 2)
        for (int k = -1; k <= 1; k += 2)
            P(i * 10, 0, k * 9 + i * k * step, 4, 5, 4, 26, skin);
    P(0, 4, 0, 14, 6, 15, 29, gfx_mix(shell, 0, 7));
    P(0, 10, 0, 13, 10, 14, 15, shell);
    P(0, 14, 0, 4, 7, 5, 18, RGB15(23, 18, 8));
    P(0, 6, 19, 4, 8, 6, 26, skin);
    eyes(3, 10, 25, 1, BLACK);
}

static void fish(int frame)
{
    rgb scale = RGB15(21, 26, 31);
    int wag = swing(frame, 1700, 4);
    glTranslatef32(0, (16 + swing(frame, 300, 4)) * UNIT, 0);
    P(0, 0, 0, 3, 11, 10, 22, scale);
    P(0, 2, 10, 2, 7, 4, 22, gfx_mix(scale, 0, 5));
    P(wag, 0, -14, 1, 12, 4, 30, RGB15(31, 17, 6));
    P(0, 10, -1, 1, 6, 5, 12, RGB15(31, 17, 6));
    eyes(2, 6, 12, 1, BLACK);
}

// A háza egy pipa.
static void snail(int frame)
{
    rgb skin = RGB15(25, 21, 14), wood = RGB15(17, 8, 4);
    int nod = swing(frame, 400, 2);
    P(0, 0, 0, 6, 5, 16, 24, skin);
    P(0, 3, 13 + nod / 2, 4, 12, 4, 24, skin);
    for (int i = -1; i <= 1; i += 2)
        P(i * 3, 14, 14 + nod / 2, 1, 7, 1, 32, skin);
    P(0, 4, -4, 8, 17, 9, 28, wood);
    P(0, 20, -4, 9, 3, 10, 32, gfx_mix(wood, WHITE, 5));
    gfx_glow(true);
    P(0, 23, -4, 5, 1, 6, 28, RGB15(31, 11, 2));
    P(nod, 27 + (frame >> 3 & 7), -4, 2, 3, 2, 20, RGB15(24, 24, 26));
    gfx_glow(false);
    eyes(3, 20, 15 + nod / 2, 1, BLACK);
}

static void snake(bool warning, int frame)
{
    rgb skin = warning ? RGB15(30, 22, 5) : RGB15(12, 21, 6), belly = RGB15(27, 26, 13);
    for (int i = 0; i < 4; i++)
        P(swing(frame * 900 + i * 7000, 1, 6), 0, -22 + i * 8, 2 + i / 2, 3 + i, 5, 26, i & 1 ? skin : gfx_mix(skin, 0, 9));
    P(0, 0, 9, 3, 22, 3, 30, belly);
    P(0, 14, 8, 8, 9, 2, 20, skin); // Csuklya
    P(0, 21, 11, 5, 6, 6, 26, skin);
    P(0, 22, 19, 1, 1, 4, 32, RED);
    eyes(4, 24, 16, 1, warning ? RED : YELLOW);
}

static void spider(bool warning, int frame)
{
    rgb hair = warning ? RGB15(28, 13, 5) : RGB15(9, 7, 9);
    int step = swing(frame, 1900, 3);
    for (int i = -1; i <= 1; i += 2)
        for (int k = 0; k < 4; k++)
        {
            int z = (k * 2 - 3) * 5 + (k & 1 ? step : -step) * i;
            P(i * 13, 11, z, 6, 2, 1, 32, hair);
            P(i * 19, 0, z, 1, 13, 1, 32, hair);
        }
    P(0, 6, -9, 11, 15, 11, 20, hair);
    P(0, 20, -9, 2, 2, 6, 26, WHITE); // Kereszt
    P(0, 20, -8, 5, 2, 2, 26, WHITE);
    P(0, 6, 8, 7, 9, 7, 25, gfx_mix(hair, WHITE, 4));
    eyes(2, 11, 15, 1, warning ? RED : RGB15(16, 31, 10));
    eyes(5, 9, 14, 1, warning ? RED : RGB15(16, 31, 10));
}

static void monkey(bool warning, int frame)
{
    rgb fur = warning ? RGB15(28, 15, 5) : RGB15(13, 9, 11), skin = RGB15(26, 18, 14);
    int step = swing(frame, 1200, 4);
    for (int i = -1; i <= 1; i += 2)
    {
        P(i * 6, 0, -5 - i * step, 4, 11, 4, 28, fur);
        P(i * 14, warning ? 25 : 0, 6 + i * step, 4, 24, 5, 24, fur);
    }
    P(0, 9, 0, 12, 21, 10, 28, fur);
    P(0, 12, 10, 8, 12, 1, 28, gfx_mix(fur, WHITE, 8));
    P(0, 28, 6, 7, 11, 7, 24, fur);
    P(0, 28, 13, 5, 6, 2, 26, skin);
    P(14, 23, 13, 2, 9, 2, 14, YELLOW); // Banán, fegyver
    eyes(3, 34, 13, 1, warning ? RED : WHITE);
}

// Homokban és vízben is a háta látszik csak, támadáskor kiemelkedik.
static void shark(bool warning, int frame)
{
    rgb skin = RGB15(13, 16, 20);
    int up = warning ? 12 : 2, wag = swing(frame, 1100, 4);
    P(0, 0, 0, 10, 9 + up, 18, 20, skin);
    P(0, 8 + up, -2, 1, 14, 7, 4, skin);
    P(wag, 4, -23, 1, 16, 5, 14, skin);
    P(0, up / 2, 20, 8, 8 + up / 2, 6, 18, gfx_mix(skin, WHITE, 6));
    if (warning)
        for (int i = -2; i <= 2; i++)
            P(i * 3, 5, 26, 1, 5, 1, 0, WHITE);
    eyes(7, 7 + up / 2, 22, 1, warning ? RED : BLACK);
}

static void cauldron(bool warning, int frame)
{
    rgb iron = warning ? RGB15(24, 9, 6) : RGB15(8, 8, 10);
    int hop = swing(frame, 900, 2);
    for (int i = -1; i <= 1; i += 2)
    {
        P(i * 9, 0, 5, 2, 7, 2, 32, iron);
        P(i * 16, 17, 0, 3, 4, 2, 30, iron);
    }
    P(0, 0, -9, 2, 7, 2, 32, iron);
    P(0, 6, 0, 14, 17, 14, 30, iron);
    P(0, 22, 0, 16, 4, 16, 32, gfx_mix(iron, WHITE, 5));
    gfx_glow(true);
    P(0, 26, 0, 13, 1, 13, 32, RGB15(11, 29, 6));
    P(5, 27, -3 + hop, 3, 4 + hop, 3, 18, RGB15(19, 31, 10));
    P(-5, 27, 3 - hop, 2, 5 - hop, 2, 18, RGB15(19, 31, 10));
    gfx_glow(false);
    P(0, 10, 14, 6, 3, 1, 32, RGB15(31, 14, 3));
    eyes(6, 16, 14, 2, warning ? RED : YELLOW);
}

static void teapot(bool warning, int frame)
{
    rgb china = warning ? RGB15(31, 17, 12) : RGB15(28, 29, 31), blue = RGB15(6, 11, 26);
    int puff = frame >> 2 & 7;
    for (int i = -1; i <= 1; i += 2)
        P(i * 6, 0, swing(frame, 1300, 3) * i, 3, 5, 4, 26, blue);
    P(0, 4, 0, 13, 18, 12, 22, china);
    P(0, 10, 0, 14, 3, 13, 31, blue);
    P(0, 22, 0, 8, 4, 8, 18, blue);
    P(0, 26, 0, 2, 4, 2, 26, china);
    P(0, 10, 16, 3, 5, 5, 22, china); // Kiöntő
    P(0, 14, 21, 2, 9, 2, 26, china);
    P(0, 9, -15, 2, 12, 2, 32, blue);
    gfx_glow(true);
    P(0, 23 + puff, 22, 2 + puff / 2, 4, 2 + puff / 2, 18, RGB15(27, 28, 30));
    gfx_glow(false);
    eyes(6, 14, 12, 2, warning ? RED : BLACK);
}

static void lost_sign(bool warning, int frame)
{
    rgb wood = warning ? RGB15(30, 18, 6) : RGB15(20, 13, 7);
    int lean = swing(frame, 900, 3), step = swing(frame, 1300, 4);
    for (int i = -1; i <= 1; i += 2)
        P(i * 3, 0, i * step, 2, 9, 3, 28, wood);
    gfx_box(&(Box){ 0, 8, 0, 3, 32, 3, 30, TILE_BARK, TILE_BARK, TILE_BARK }, wood);
    gfx_box(&(Box){ 7 + lean, 28, 3, 15, 8, 2, 31, TILE_PLANKS, TILE_PLANKS, TILE_PLANKS }, warning ? YELLOW : WHITE);
    gfx_box(&(Box){ -6 - lean, 16, 3, 14, 8, 2, 31, TILE_PLANKS, TILE_PLANKS, TILE_PLANKS }, WHITE);
    eyes(5, 31, 6, 1, warning ? RED : BLACK);
}

static void snowman(bool warning, int frame)
{
    rgb snow = warning ? RGB15(31, 24, 20) : RGB15(28, 30, 31), coal = BLACK;
    int sway = swing(frame, 500, 2);
    P(0, 0, 0, 13, 14, 13, 24, snow);
    P(sway / 2, 13, 0, 10, 12, 10, 25, snow);
    P(sway, 24, 0, 7, 11, 7, 25, snow);
    P(sway, 35, 0, 9, 2, 9, 32, coal);
    P(sway, 37, 0, 6, 8, 6, 30, coal);
    P(sway, 28, 10, 1, 2, 5, 10, RGB15(31, 15, 2));
    for (int i = -1; i <= 1; i += 2)
        P(i * 16, warning ? 26 : 18, 3, 7, 1, 1, 26, RGB15(15, 9, 5));
    P(sway / 2, 17, 10, 1, 2, 1, 32, coal);
    eyes(3, 31, 7, 1, warning ? RED : coal);
}

static void cactus(bool warning, int frame)
{
    rgb green = warning ? RGB15(28, 25, 6) : RGB15(8, 20, 8);
    int hug = warning ? 8 : 0, bob = swing(frame, 700, 2);
    for (int i = -1; i <= 1; i += 2)
    {
        P(i * 5, 0, i * bob, 3, 5, 5, 26, RGB15(19, 11, 5));
        P(i * 13, 17 + bob * i, hug, 5, 5, 4 + hug, 30, green);
        P(i * 16, 21 + bob * i, hug * 2, 3, 11, 3, 24, green);
    }
    P(0, 4, 0, 9, 34, 9, 25, green);
    for (int i = 0; i < 4; i++)
        P(i & 1 ? 9 : -9, 8 + i * 7, 5, 2, 1, 1, 0, WHITE);
    P(3, 37, 0, 4, 4, 4, 16, RGB15(31, 10, 18)); // Virág
    P(0, 19, 9, 4, 2, 1, 32, BLACK);
    eyes(4, 25, 9, 1, warning ? RED : BLACK);
}

static void gnome(bool warning, int frame)
{
    int step = swing(frame, 1500, 3);
    rgb coat = RGB15(7, 11, 25);
    for (int i = -1; i <= 1; i += 2)
    {
        P(i * 4, 0, i * step, 3, 6, 4, 28, RGB15(9, 6, 4));
        P(i * 10, 9, 2 - i * step, 2, 9, 3, 28, coat);
    }
    P(0, 5, 0, 8, 13, 7, 25, coat);
    P(0, 17, 1, 6, 8, 6, 28, RGB15(29, 20, 15));
    P(0, 11, 7, 6, 11, 2, 30, WHITE); // Szakáll
    P(0, 25, 0, 8, 17, 8, 0, warning ? RGB15(31, 22, 4) : RGB15(28, 4, 4));
    P(11, 0, 7, 1, 28, 1, 32, RGB15(17, 10, 5)); // Gereblye
    P(11, 27, 7, 5, 2, 1, 32, RGB15(19, 20, 22));
    eyes(3, 21, 7, 1, warning ? RED : BLACK);
}

static void wasp(bool warning, int frame)
{
    int buzz = frame & 1 ? 5 : 0;
    glTranslatef32(swing(frame, 700, 3) * UNIT, (16 + swing(frame, 450, 4)) * UNIT, 0);
    for (int i = 0; i < 4; i++)
        P(0, i / 2, 7 - i * 6, 7 - i, 11 - i * 2, 3, 28, i & 1 ? BLACK : warning ? RGB15(31, 13, 3) : YELLOW);
    P(0, 1, -16, 1, 2, 4, 8, BLACK);
    P(0, 2, 13, 5, 8, 4, 25, RGB15(24, 17, 3));
    for (int i = -1; i <= 1; i += 2)
        P(i * 11, 10 + buzz, 2, 8, 1, 4, 26, RGB15(25, 29, 31));
    P(5, 4, 18, 2, 5, 2, 28, RGB15(29, 21, 9)); // Korsó
    eyes(3, 6, 17, 2, warning ? RED : RGB15(28, 8, 8));
}

static void mummy(bool warning, int frame)
{
    rgb roll = warning ? RGB15(31, 24, 13) : RGB15(28, 26, 21), shadow = RGB15(18, 16, 12);
    int step = swing(frame, 700, 3);
    for (int i = -1; i <= 1; i += 2)
    {
        P(i * 5, 0, i * step, 4, 13, 4, 30, roll);
        P(i * 11, 23, 9 + i * step, 3, 5, 10, 30, roll);
    }
    P(0, 12, 0, 10, 17, 6, 28, roll);
    P(0, 17, 0, 11, 2, 7, 32, shadow);
    P(0, 24, 0, 10, 2, 7, 32, shadow);
    P(0, 29, 0, 7, 12, 7, 27, roll);
    P(0, 34, 1, 7, 4, 7, 32, shadow);
    P(9, 4, -5 - step, 2, 11, 1, 30, roll); // Lebomlott vége
    eyes(3, 35, 8, 1, warning ? RED : RGB15(12, 31, 14));
}

static void mimic(bool warning, int frame)
{
    int open = warning ? 13 : 3 + swing(frame, 300, 2);
    rgb gold = RGB15(31, 24, 5);
    gfx_box(&(Box){ 0, 0, 0, 17, 13, 11, 32, TILE_PLANKS, TILE_PLANKS, TILE_PLANKS }, RGB15(24, 14, 8));
    P(0, 12, 0, 15, 1, 10, 32, RGB15(21, 3, 6));
    for (int i = -2; i <= 2; i++)
    {
        P(i * 6, 12, 10, 2, 5, 1, 0, WHITE);
        P(i * 6 + 3, 9 + open, 10, 1, 5, 1, 32, WHITE);
    }
    P(0, 13, 15, 4, 1, 7, 28, RGB15(29, 10, 13)); // Nyelv
    gfx_box(&(Box){ 0, 13 + open, -1, 17, 9, 11, 24, TILE_PLANKS, TILE_PLANKS, TILE_PLANKS }, RGB15(24, 14, 8));
    P(0, 12 + open, 11, 3, 5, 1, 32, gold);
    for (int i = -1; i <= 1; i += 2)
        P(i * 15, 0, 1, 1, 14, 12, 32, gold);
    eyes(7, 17 + open, 11, 2, warning ? RED : YELLOW);
}

int fauna_height(int kind)
{
    const Beast4 *b = four(kind);
    if (b)
        return b->height;
    if (critter_height(kind))
        return critter_height(kind);
    switch (kind)
    {
        case MOB_TURTLE: case MOB_SHARK: return 26;
        case MOB_VULTURE: case MOB_MONKEY: case MOB_CACTUS: return 44;
        case MOB_OWL: case MOB_GNOME: case MOB_LOST_SIGN: case MOB_MUMMY: return 43;
        case MOB_SNOWMAN: return 48;
        case MOB_TEAPOT: case MOB_CAULDRON: return 36;
        default: return 34;
    }
}

void fauna_draw(int kind, bool warning, int frame)
{
    const Beast4 *b = four(kind);
    if (b)
    {
        walker(b, kind, warning, frame);
        return;
    }
    if (critter_height(kind))
    {
        critter_draw(kind, warning, frame);
        return;
    }
    switch (kind)
    {
        case MOB_GULL: case MOB_PENGUIN: case MOB_TOUCAN: case MOB_VULTURE: case MOB_OWL: bird(kind, warning, frame); break;
        case MOB_TURTLE: turtle(frame); break;
        case MOB_FISH: fish(frame); break;
        case MOB_SNAIL: snail(frame); break;
        case MOB_SNAKE: snake(warning, frame); break;
        case MOB_SPIDER: spider(warning, frame); break;
        case MOB_MONKEY: monkey(warning, frame); break;
        case MOB_SHARK: shark(warning, frame); break;
        case MOB_CAULDRON: cauldron(warning, frame); break;
        case MOB_TEAPOT: teapot(warning, frame); break;
        case MOB_LOST_SIGN: lost_sign(warning, frame); break;
        case MOB_SNOWMAN: snowman(warning, frame); break;
        case MOB_CACTUS: cactus(warning, frame); break;
        case MOB_GNOME: gnome(warning, frame); break;
        case MOB_WASP: wasp(warning, frame); break;
        case MOB_MUMMY: mummy(warning, frame); break;
        default: mimic(warning, frame); break;
    }
}
