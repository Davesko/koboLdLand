#include "casino_draw.h"

#include <nds.h>
#include <stdio.h>

#include "blackjack.h"
#include "casino_cards.h"
#include "casino_signs.h"
#include "casino_ui.h"
#include "gfx.h"
#include "kobold.h"
#include "names.h"
#include "poker.h"
#include "roulette.h"
#include "ui.h"

// --- Lapok a síkon ----------------------------------------------------------------
// Ami később jön, az van fölül: minden rajz egy hajszállal közelebb kerül.

#define CREAM  RGB15(31, 29, 24)
#define YELLOW RGB15(31, 25, 10)
#define GREY   RGB15(19, 18, 20)
#define RED    RGB15(31, 14, 11)
#define DARK   RGB15(3, 2, 4)
#define P(n)   ((n) * 64) // Képpontból a színpad egysége
#define FAR    (-7 * 4096)

enum { TEX_CARDS, TEX_SIGNS };
enum { CELL_WHITE = 37, CELL_FELT, CELL_WOOD, CELL_VELVET, CELL_BALL, CELL_GOLD }; // A cards lap 16x16-os mezői
enum { SIGN_LAMP = 32, SIGN_CHIP, SIGN_SPARK, SIGN_FRAME };                         // A signs lap 32x32-es mezői
static const uint8_t first_sign[SLOTS] = { 0, 9, 22 };
static const rgb seat_tint[PUNTERS] = { RGB15(31, 25, 12), RGB15(23, 28, 14), RGB15(15, 25, 30), RGB15(26, 20, 31) };

static int textures[2];
static bool ready;
static int depth, bound, tick;

bool casino_draw_init(void)
{
    static const struct { const void *bitmap, *palette; int length; } sheets[] = {
        { casino_cardsBitmap, casino_cardsPal, casino_cardsPalLen }, { casino_signsBitmap, casino_signsPal, casino_signsPalLen } };
    vramSetBankB(VRAM_B_TEXTURE);
    // Az A bankban a textúralap, a festékek és a névtáblák maradnak.
    glLockVRAMBank(VRAM_A);
    glGenTextures(2, textures);
    ready = true;
    for (int i = 0; i < 2; i++)
    {
        glBindTexture(0, textures[i]);
        ready &= glTexImageNtr2D(GL_RGB256, 256, 256, TEXGEN_TEXCOORD | GL_TEXTURE_COLOR0_TRANSPARENT, sheets[i].bitmap, NULL)
                 && glColorTableNtr(sheets[i].length / 2, sheets[i].palette);
    }
    glUnlockVRAMBank(VRAM_A);
    return ready;
}

static void use(int sheet)
{
    if (bound == sheet)
        return;
    bound = sheet;
    glBindTexture(0, textures[sheet]);
}

static void corner(int x, int y, int u, int v) // x, y: 1/64 képpont, u, v: 1/16
{
    glTexCoord2t16(u, v);
    glVertex3v16(x, P(192) - y, depth);
}

static void next(void)
{
    depth += 8;
    gfx_count++;
}

// Négyszög a megadott sarkokkal: bal felső, jobb felső, jobb alsó, bal alsó.
static void shape(const int at[4][2], int u, int v, int w, int h, rgb top, rgb bottom)
{
    next();
    glBegin(GL_QUADS);
    glColor(top);
    corner(at[0][0], at[0][1], u, v);
    corner(at[1][0], at[1][1], u + w, v);
    glColor(bottom);
    corner(at[2][0], at[2][1], u + w, v + h);
    corner(at[3][0], at[3][1], u, v + h);
    glEnd();
}

static void rect(int x, int y, int w, int h, int u, int v, int uw, int vh, rgb top, rgb bottom)
{
    int at[4][2] = { { x, y }, { x + w, y }, { x + w, y + h }, { x, y + h } };
    shape(at, u * 16, v * 16, uw * 16, vh * 16, top, bottom);
}

static void fill(int x, int y, int w, int h, rgb top, rgb bottom)
{
    use(TEX_CARDS);
    rect(P(x), P(y), P(w), P(h), CELL_WHITE % 16 * 16 + 4, CELL_WHITE / 16 * 16 + 4, 8, 8, top, bottom);
}

static void cell(int id, int x, int y, int w, int h, rgb tint)
{
    use(TEX_CARDS);
    rect(P(x), P(y), P(w), P(h), id % 16 * 16, id / 16 * 16, 16, 16, tint, tint);
}

// Jel középponttal és mérettel, 1/64 képpontban.
static void sign(int id, int x, int y, int size, rgb tint)
{
    use(TEX_SIGNS);
    rect(x - size / 2, y - size / 2, size, size, id % 8 * 32, id / 8 * 32, 32, 32, tint, tint);
}

static int text_width(const char *text, int scale) { return ui_text_width(text) * scale; }

static void letters(int x, int y, const char *text, rgb tint, int scale)
{
    use(TEX_SIGNS);
    while (*text)
    {
        int width, glyph = ui_glyph(&text, &width);
        if (glyph)
            rect(P(x), P(y), P(width * scale), P(11 * scale), glyph % 32 * 8, 160 + glyph / 32 * 11, width, 11, tint, tint);
        x += (width + 1) * scale;
    }
}

static void write_big(int x, int y, const char *text, rgb tint, int scale) // x: a közepe
{
    x -= text_width(text, scale) / 2;
    letters(x + 1, y + 1, text, DARK, scale);
    letters(x, y, text, tint, scale);
}

static void print_at(int x, int y, const char *text, rgb tint) { write_big(x, y, text, tint, 1); }

// Igazi kobold a színpadon. x, y: a talpa képpontban, size: 4096 az a méret, ahol egy mező 32 képpont.
static void figure(const KoboldLook *look, const Item *worn, const KoboldPose *pose, int x, int y, int size, int16_t yaw, int frame)
{
    int room = size * 2 / 5;
    depth += room;
    gfx_atlas();
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(4));
    glPushMatrix();
    glTranslatef32(P(x), P(192 - y), depth);
    glScalef32(size, size, size);
    kobold_draw(look, worn, pose, 0, 0, 0, yaw, frame);
    glPopMatrix(1);
    depth += room;
    bound = -1;
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(2));
}

static int pulse(int speed) { return (sinLerp(tick * speed & 32767) + 4096) / 2; } // 0-4096

// --- A terem: kopott arany, lila függöny, pislákoló lámpák ----------------------------

static void lamps(int y)
{
    for (int i = 0; i < 16; i++)
    {
        // Lassan körbejáró fény. Az egyik körte haldoklik.
        int glow = (cosLerp((i * 4096 - tick * 160) & 32767) + 4096) * 14 / 8192;
        if (i == 11)
            glow = tick / 23 % 5 == 1 ? 2 : glow / 3;
        sign(SIGN_LAMP, P(8 + i * 16), P(y), P(9), RGB15(17 + glow, 11 + glow, 4 + glow / 2));
    }
}

static void curtain(int bottom)
{
    use(TEX_CARDS);
    for (int i = 0; i < 8; i++)
        rect(P(i * 32), 0, P(32), P(bottom), CELL_VELVET % 16 * 16, CELL_VELVET / 16 * 16, 16, 16, RGB15(24, 20, 31), RGB15(11, 8, 16));
}

static void header(const char *text, rgb tint)
{
    fill(0, 0, 256, 18, RGB15(20, 13, 5), RGB15(9, 5, 3));
    fill(0, 18, 256, 1, RGB15(27, 20, 8), RGB15(27, 20, 8));
    lamps(5);
    fill(127 - text_width(text, 1) / 2 - 5, 1, text_width(text, 1) + 11, 15, RGB15(6, 3, 6), RGB15(10, 5, 9));
    print_at(128, 3, text, tint);
}

static void name_of(const HostPacket *v, int i, int local, char out[NAME_TEXT])
{
    if (i == local)
        snprintf(out, NAME_TEXT, "Te");
    else
        name_text(v->players[i].name, out);
}

// --- Rulett ------------------------------------------------------------------------------

#define WHEEL_X 90
#define WHEEL_Y 109
#define SEGMENT(i) ((i) * 32768 / 37)

static void on_wheel(int radius, int angle, int out[2]) // radius: 1/64 képpont
{
    out[0] = P(WHEEL_X) + (radius * sinLerp(angle & 32767) >> 12);
    out[1] = P(WHEEL_Y) - ((radius * cosLerp(angle & 32767) >> 12) * 13 >> 4);
}

static void ring_piece(int inner, int outer, int from, int to, int id, rgb far, rgb near)
{
    int at[4][2];
    on_wheel(P(outer), from, at[0]);
    on_wheel(P(outer), to, at[1]);
    on_wheel(P(inner), to, at[2]);
    on_wheel(P(inner), from, at[3]);
    use(TEX_CARDS);
    int trim = id < 37 ? 0 : 32; // Az anyagok közepe: a szélükön átütne a szomszéd mező
    shape(at, id % 16 * 256 + trim, id / 16 * 256 + trim, 256 - trim * 2, 256 - trim * 2, far, near);
}

static void wheel(const RouletteView *r)
{
    static const int settle = RT_SPIN_TIME - 40;
    int turn = tick * 64, t = casino_age();
    for (int i = 0; i < 24; i++) // Az álló fakeret
    {
        int from = i * 32768 / 24, to = (i + 1) * 32768 / 24, shine = (cosLerp((from - 4000) & 32767) + 4096) * 10 / 8192;
        ring_piece(77, 86, from, to, CELL_WOOD, RGB15(21 + shine, 21 + shine, 21 + shine), RGB15(14 + shine, 14 + shine, 14 + shine));
        ring_piece(73, 77, from, to, CELL_WHITE, RGB15(17 + shine, 12 + shine, 4), RGB15(9, 6, 3));
    }
    for (int i = 0; i < 37; i++)
    {
        int n = roulette_wheel(i), from = turn + SEGMENT(i), to = turn + SEGMENT(i + 1);
        bool won = r->phase == RT_PAY && n == r->result;
        int glow = won ? pulse(700) * 12 / 4096 : 0;
        rgb pocket = !n ? RGB15(2, 13, 6) : roulette_red(n) ? RGB15(18, 3, 4) : RGB15(5, 4, 6);
        ring_piece(56, 73, from, to, n, won ? RGB15(31, 31, 19 + glow) : WHITE, WHITE);
        ring_piece(41, 56, from, to, CELL_WHITE, won ? YELLOW : pocket, won ? RGB15(20, 12, 3) : gfx_mix(pocket, DARK, 16));
        ring_piece(41, 57, from - 50, from + 50, CELL_WHITE, RGB15(27, 21, 9), RGB15(14, 10, 4)); // Aranyozott rekeszfal
    }
    for (int i = 0; i < 12; i++)
    {
        int from = turn + i * 32768 / 12, to = turn + (i + 1) * 32768 / 12, shine = (cosLerp((from - 4000) & 32767) + 4096) * 12 / 8192;
        ring_piece(9, 41, from, to, CELL_WOOD, RGB15(12 + shine, 12 + shine, 12 + shine), RGB15(19 + shine, 19 + shine, 17 + shine));
    }
    // A forgatókereszt és a közepén a gomb.
    for (int i = 0; i < 4; i++)
    {
        int at[2];
        ring_piece(4, 25, turn + i * 8192 - 700, turn + i * 8192 + 700, CELL_WHITE, YELLOW, RGB15(18, 12, 4));
        on_wheel(P(26), turn + i * 8192, at);
        sign(SIGN_LAMP, at[0], at[1], P(9), YELLOW);
    }
    sign(SIGN_LAMP, P(WHEEL_X), P(WHEEL_Y - 3), P(20), RGB15(30, 23, 10));

    // A golyó: szemből fut a peremen, lassul, becsúszik, pattog, és a kipörgetett rekeszben marad.
    int number = r->phase == RT_BET ? (r->history[0] == NO_CARD ? 0 : r->history[0]) : r->result, at[2];
    int angle = turn + SEGMENT(roulette_place(number)) + 32768 / 74, radius = P(49);
    if (r->phase == RT_SPIN && t < settle)
    {
        int left = settle - t;
        angle -= left * left * 11 / 16;
        if (left > 110)
            radius = P(75);
        else
        {
            int hop = sinLerp((left * 1300) & 16383) * left / 110;
            radius = P(49) + P(26) * left / 110 + hop * 5 / 64;
        }
    }
    on_wheel(radius, angle, at);
    sign(SIGN_LAMP, at[0] + 40, at[1] + 70, P(9), RGB15(4, 3, 4));
    sign(SIGN_LAMP, at[0], at[1], P(9), WHITE);
}

static void draw_wheel(const Hero heroes[], const HostPacket *v)
{
    const CasinoView *c = &v->casino;
    const RouletteView *r = &c->roulette;
    char text[40];
    fill(0, 0, 256, 192, RGB15(4, 12, 7), RGB15(2, 6, 4));
    fill(178, 19, 78, 173, RGB15(12, 5, 14), RGB15(5, 2, 7));
    wheel(r);
    // Az utolsó nyolc szám, elöl a legutóbbi.
    for (int i = 0; i < 8; i++)
    {
        int x = 183 + i % 4 * 17, y = 24 + i / 4 * 17;
        if (r->history[i] < 37)
            cell(r->history[i], x, y, 16, 16, i ? RGB15(21, 21, 21) : WHITE);
        else
            fill(x, y, 16, 16, RGB15(7, 4, 9), RGB15(7, 4, 9));
    }
    if (r->phase == RT_PAY && r->result < 37)
    {
        int grow = casino_age() < 12 ? casino_age() : 12;
        fill(217 - grow - 2, 78 - grow - 2, grow * 2 + 4, grow * 2 + 4, YELLOW, RGB15(20, 12, 3));
        cell(r->result, 217 - grow, 78 - grow, grow * 2, grow * 2, WHITE);
    }
    // Akik az asztalnál vannak: alattuk a tétjük, kifizetéskor a nyereményük.
    int at = 0;
    for (int i = 0; i < PUNTERS; i++)
    {
        int sum = 0, back = roulette_back(r, i);
        for (int k = 0; k < ROULETTE_SPOTS; k++)
            sum += r->sum[i][k];
        if (!v->players[i].id || (!casino_seated(c, TABLE_ROULETTE, i) && !sum))
            continue;
        int x = 198 + at % 2 * 37, y = 128 + at / 2 * 50;
        at++;
        bool happy = r->phase == RT_PAY && back;
        gfx_paint_use(i);
        figure(&heroes[i].look, heroes[i].equipment, &(KoboldPose){ .airborne = happy }, x, y - (happy ? pulse(1400) / 900 : 0), 4300, at % 2 ? 1500 : -1500, tick + i * 40);
        gfx_paint_use(-1);
        snprintf(text, sizeof(text), happy ? "+%d" : sum ? "%d" : "-", (happy ? back : sum) * CHIP);
        print_at(x, y + 1, text, happy ? YELLOW : seat_tint[i]);
        if (r->phase == RT_BET && r->ready >> i & 1)
            sign(SIGN_SPARK, P(x + 14), P(y - 30), P(10), RGB15(20, 31, 14));
    }
    if (r->phase == RT_BET)
        snprintf(text, sizeof(text), r->left ? "Tegyétek meg a tétet! %d" : "Tegyétek meg a tétet!", (r->left * 8 + 59) / 60);
    else if (r->phase == RT_SPIN)
        snprintf(text, sizeof(text), "Nincs több tét, forog!");
    else
        snprintf(text, sizeof(text), "%d, %s!", r->result, !r->result ? "zöld" : roulette_red(r->result) ? "piros" : "fekete");
    header(text, r->phase == RT_PAY ? YELLOW : CREAM);
}

// --- Kártyaasztal ---------------------------------------------------------------------------

#define PLACES 64
static struct { uint8_t from, to, age; int seen; } placed[PLACES]; // Melyik helyen melyik lap fordul melyikbe, és mióta

// A lap az osztó cipőjéből csúszik a helyére, és ott fordul fel.
static void card(int place, int id, int x, int y)
{
    int width = 25, face = id < 52 ? id : 52;
    if (placed[place].seen != tick - 1)
        placed[place].age = 0, placed[place].from = NO_CARD, placed[place].to = id;
    else if (placed[place].to != id)
    {
        placed[place].from = placed[place].to;
        placed[place].to = id;
        if (placed[place].age > 12)
            placed[place].age = 12; // Csak megfordul
    }
    placed[place].seen = tick;
    int age = placed[place].age;
    if (age < 24)
        placed[place].age++;
    if (age < 12)
    {
        int left = (12 - age) * (12 - age);
        x += (226 - x) * left / 144;
        y += (44 - y) * left / 144;
        face = 52;
    }
    else if (age < 24 && placed[place].from != id)
    {
        int half = age < 18 ? 18 - age : age - 18;
        width = 1 + 24 * half / 6;
        if (age < 18)
            face = placed[place].from < 52 ? placed[place].from : 52;
    }
    use(TEX_CARDS);
    rect(P(x + (25 - width) / 2), P(y), P(width), P(34), face % 10 * 25, 48 + face / 10 * 34, 25, 34, WHITE, WHITE);
}

static void chips(int x, int y, int sum, rgb tint)
{
    int high = sum >= 100 ? 4 : sum >= 25 ? 3 : sum >= 5 ? 2 : 1;
    for (int i = 0; i < high; i++)
        sign(SIGN_CHIP, P(x), P(y - i * 3), P(12), tint);
}

static void table_scene(int breed, int style, int skin, int body, bool busy)
{
    curtain(80);
    for (int i = 0; i < 2; i++) // Két falikar
        sign(SIGN_LAMP, P(34 + i * 188), P(42), P(12), RGB15(25 + pulse(230) / 1024, 18, 8));
    KoboldLook look = look_folk(breed, style, skin, 7);
    Item worn[SLOT_COUNT] = { 0 };
    worn[SLOT_BODY].base_id = body;
    item_set_seed(&worn[SLOT_BODY], 99);
    int swing = busy ? tick % 40 : 40;
    figure(&look, worn, &(KoboldPose){ .attack = swing < ATTACK_FRAMES ? ATTACK_FRAMES - swing : 0 }, 128, 84, 7000, 0, tick);
    // Az asztal: aranyozott perem, fa, posztó, felül ívben.
    static const uint8_t arc[5][2] = { { 40, 62 }, { 18, 66 }, { 4, 74 }, { 0, 84 }, { 0, 192 } };
    static const struct { int down, in; rgb far, near; } layers[] = {
        { 0, 0, RGB15(28, 21, 9), RGB15(16, 10, 4) }, { 2, 2, RGB15(16, 8, 4), RGB15(8, 4, 2) }, { 7, 6, RGB15(5, 17, 9), RGB15(2, 9, 5) } };
    for (int l = 0; l < 3; l++)
        for (int i = 0; i < 4; i++)
        {
            int y0 = arc[i][1] + layers[l].down, y1 = i == 3 ? 192 : arc[i + 1][1] + layers[l].down;
            int x0 = arc[i][0] + layers[l].in, x1 = arc[i + 1][0] + layers[l].in;
            int at[4][2] = { { P(x0), P(y0) }, { P(256 - x0), P(y0) }, { P(256 - x1), P(y1) }, { P(x1), P(y1) } };
            use(TEX_CARDS);
            shape(at, (CELL_WHITE % 16 * 16 + 4) * 16, (CELL_WHITE / 16 * 16 + 4) * 16, 128, 128,
                  gfx_mix(layers[l].far, layers[l].near, i == 3 ? 6 : i), gfx_mix(layers[l].far, layers[l].near, i == 3 ? 31 : i + 1));
        }
    fill(214, 66, 24, 9, RGB15(9, 4, 5), RGB15(5, 2, 3)); // A cipő, ahonnan a lapok jönnek
    fill(216, 64, 20, 4, RGB15(28, 27, 23), RGB15(20, 18, 15));
}

static int seat_x(int i) { return 34 + i * 63; }

// Aki a helyen ül: háttal, a képernyő alján. Ha nincs hőse, gép ül ott.
static void sitter(const Hero *hero, int i, const char *name, rgb tint, bool happy)
{
    static const uint8_t bodies[PUNTERS] = { ITEM_CLOTH_BODY, ITEM_LEATHER_BODY, ITEM_LEATHER_BODY, ITEM_CLOTH_BODY };
    int y = 214 - (happy ? pulse(1400) / 1000 : 0);
    if (hero)
    {
        gfx_paint_use(i);
        figure(&hero->look, hero->equipment, &(KoboldPose){ 0 }, seat_x(i), y, 4600, 16384, tick + i * 40);
        gfx_paint_use(-1);
    }
    else
    {
        KoboldLook look = look_folk(i % BREED_COUNT, (i + 1) % STYLE_COUNT, i * 2, 40 + i);
        Item worn[SLOT_COUNT] = { 0 };
        worn[SLOT_BODY].base_id = bodies[i];
        item_set_seed(&worn[SLOT_BODY], 7 + i);
        figure(&look, worn, &(KoboldPose){ 0 }, seat_x(i), y, 4600, 16384, tick + i * 40);
    }
    int half = text_width(name, 1) / 2 + 3;
    fill(seat_x(i) - half, 180, half * 2, 12, RGB15(6, 3, 7), RGB15(3, 1, 4));
    print_at(seat_x(i), 181, name, tint);
}

static void turn_mark(int x, int y, int w, int h)
{
    rgb tint = gfx_mix(RGB15(15, 10, 3), YELLOW, pulse(500) * 31 / 4096);
    fill(x, y, w, 2, tint, tint);
    fill(x, y + h - 2, w, 2, tint, tint);
    fill(x, y, 2, h, tint, tint);
    fill(x + w - 2, y, 2, h, tint, tint);
}

static void draw_blackjack(const Hero heroes[], const HostPacket *v, int local)
{
    const CasinoView *c = &v->casino;
    const BlackjackView *b = &c->blackjack;
    char text[40], name[NAME_TEXT];
    table_scene(BREED_SHAGGY, STYLE_MOHAWK, 2, ITEM_LEATHER_BODY, b->phase == BJ_DEALER);
    int step = b->n > 3 ? 60 / (b->n - 1) : 27;
    for (int k = 0; k < b->n; k++)
        card(k, b->dealer[k], 128 - ((b->n - 1) * step + 25) / 2 + k * step, 72);
    if (b->n)
    {
        snprintf(text, sizeof(text), "%d", blackjack_total(b->dealer, b->n, NULL));
        write_big(60, 80, text, blackjack_total(b->dealer, b->n, NULL) > 21 ? RED : YELLOW, 2);
    }
    for (int i = 0; i < PUNTERS; i++)
    {
        const BlackjackSeat *s = &b->seats[i];
        int x = seat_x(i);
        bool here = v->players[i].id && (casino_seated(c, TABLE_BLACKJACK, i) || s->bet[0]), won = b->phase == BJ_PAY && s->back;
        fill(x - 29, 108, 58, 1, RGB15(20, 16, 7), RGB15(20, 16, 7));
        if (!here)
            continue;
        name_of(v, i, local, name);
        sitter(&heroes[i], i, name, seat_tint[i], won);
        if (b->turn != NO_CARD && b->turn / BJ_HANDS == i && b->phase == BJ_PLAY)
            turn_mark(x - 31, 109, 62, 61);
        int hands = s->n[1] ? 2 : 1, room = hands == 2 ? 29 : 56;
        for (int h = 0; h < hands; h++)
        {
            int left = x - 28 + h * 29, gap = s->n[h] > 1 ? (room - 25) / (s->n[h] - 1) : 0;
            gap = gap > 14 ? 14 : gap;
            for (int k = 0; k < s->n[h]; k++)
                card(10 + i * 13 + h * 6 + (k > 5 ? 5 : k), s->card[h][k], left + k * gap, 112);
            if (!s->n[h])
                continue;
            snprintf(text, sizeof(text), "%d", blackjack_total(s->card[h], s->n[h], NULL));
            print_at(hands == 2 ? left + 13 : x + 8, 147, text, s->state[h] == HAND_BUST ? RED : s->state[h] == HAND_NATURAL ? YELLOW : CREAM);
        }
        int bet = s->bet[0] + s->bet[1];
        if (!bet)
            continue;
        chips(x - 19, 164, bet, seat_tint[i]);
        if (won)
            snprintf(text, sizeof(text), "+%d", s->back * CHIP / 2);
        else
            snprintf(text, sizeof(text), "%d", bet * CHIP);
        print_at(x + 8, 159, text, won ? YELLOW : CREAM);
    }
    if (b->phase == BJ_BET)
        snprintf(text, sizeof(text), b->left ? "Blackjack, osztás %d mp múlva" : "Blackjack, jöhetnek a tétek", (b->left * 8 + 59) / 60);
    else
    {
        static const char *const says[] = { "", "Ász! Kér valaki biztosítást?", "Lapot, vagy elég?", "Az osztó húz", "Elszámolás" };
        snprintf(text, sizeof(text), "%s", says[b->phase % 5]);
    }
    header(text, CREAM);
}

static void draw_poker(const Hero heroes[], const HostPacket *v, int local)
{
    // Ugyanabban a sorrendben, ahogy a poker.c-ben a természetük: óvatos, mindenevő, erőszakos, sunyi.
    static const char *const guests[PUNTERS] = { "Remegő", "Naiv Nándi", "Bunyó", "Sunyi" };
    static const char *const did[] = { "", "bedobja", "passz", "tartja", "emel", "vak", "mindent!" };
    static const char *const phases[] = { "Póker, mindjárt osztunk", "Az első licit", "A flop", "A negyedik lap", "Az utolsó lap", "Terítés!" };
    const PokerView *p = &v->casino.poker;
    char text[40], name[NAME_TEXT];
    table_scene(BREED_EARED, STYLE_DREADS, 6, ITEM_CLOTH_BODY, p->phase != PK_WAIT && casino_age() < 30);
    bool playing = p->phase >= PK_PREFLOP;
    for (int k = 0; k < 5; k++)
        if (playing && p->phase >= PK_FLOP && p->board[k] != NO_CARD)
            card(k, p->board[k], 60 + k * 27, 71);
        else
            fill(60 + k * 27, 71, 25, 34, RGB15(4, 13, 7), RGB15(3, 10, 6));
    if (playing && poker_pot(p))
    {
        chips(22, 98, poker_pot(p), YELLOW);
        snprintf(text, sizeof(text), "%d", poker_pot(p) * CHIP);
        print_at(32, 101, text, YELLOW);
    }
    for (int i = 0; i < PUNTERS; i++)
    {
        int x = seat_x(i);
        bool human = p->humans >> i & 1, won = p->phase == PK_SHOW && p->winners >> i & 1;
        if (p->state[i] == SEAT_EMPTY)
            continue;
        if (human)
            name_of(v, i, local, name);
        else
            snprintf(name, sizeof(name), "%s", guests[i]);
        bool out = p->state[i] == SEAT_FOLDED;
        sitter(human && v->players[i].id ? &heroes[i] : NULL, i, name, out ? GREY : human ? seat_tint[i] : CREAM, won);
        if (p->turn == i)
            turn_mark(x - 31, 111, 62, 59);
        if (playing && p->state[i] >= SEAT_LIVE && !out)
        {
            bool open = i == local || p->phase == PK_SHOW;
            for (int k = 0; k < 2; k++)
                card(10 + i * 2 + k, open ? p->hole[i][k] : NO_CARD, x - 26 + k * 27, 114);
        }
        if (p->phase == PK_SHOW && !out && p->state[i] >= SEAT_LIVE)
            print_at(x, 149, poker_name(p->rank[i]), won ? YELLOW : CREAM);
        else if (playing && p->did[i] < 7)
            print_at(x, 149, did[p->did[i]], p->did[i] >= DID_RAISE ? YELLOW : GREY);
        if (won)
            snprintf(text, sizeof(text), "+%d", p->won[i] * CHIP);
        else
            snprintf(text, sizeof(text), "%d", p->stack[i] * CHIP);
        print_at(x, 160, text, won ? YELLOW : CREAM);
        if (p->bet[i] && p->phase != PK_SHOW)
            chips(x + 25, 153, p->bet[i], seat_tint[i]);
        if (playing && p->button == i)
        {
            sign(SIGN_LAMP, P(x - 25), P(154), P(12), CREAM);
            letters(x - 27, 149, "D", DARK, 1);
        }
    }
    header(phases[p->phase % 6], p->phase == PK_SHOW ? YELLOW : CREAM);
}

// --- Nyerőgépek -----------------------------------------------------------------------------

#define FLOOR 187 // A tábla alja

static int side_of(const SlotGame *g) { return g->size == 5 ? 30 : g->size == 6 ? 26 : 23; }

static void cell_place(const SlotGame *g, int c, int *x, int *y) // A közepe, 1/64 képpontban
{
    int s = side_of(g);
    *x = P(128 - g->size * s / 2 + c % SLOT_SIDE * s) + P(s) / 2;
    *y = P(FLOOR - c / SLOT_SIDE * s) - P(s) / 2;
}

static const rgb gang[5] = { RGB15(31, 9, 9), RGB15(9, 17, 31), RGB15(9, 26, 11), RGB15(31, 24, 6), RGB15(23, 10, 31) };

static void meter(int x, int y, int h, int value, int most, rgb tint)
{
    int full = value >= most ? h - 2 : (h - 2) * value / most;
    fill(x, y, 10, h, RGB15(3, 2, 4), RGB15(3, 2, 4));
    if (full > 0)
        fill(x + 1, y + h - 1 - full, 8, full, tint, gfx_mix(tint, DARK, 14));
}

static void slot_back(const SlotGame *g)
{
    static const rgb skies[SLOTS][2] = { { RGB15(8, 15, 29), RGB15(30, 20, 13) }, { RGB15(4, 9, 7), RGB15(11, 14, 5) }, { RGB15(8, 3, 13), RGB15(19, 6, 12) } };
    int s = side_of(g) * g->size, edge = 128 + s / 2 + 6;
    fill(0, 0, 256, 192, skies[g->machine][0], skies[g->machine][1]);
    if (g->machine == SLOT_OLYMPUS) // Márványoszlopok
        for (int i = 0; i < 2; i++)
            for (int k = 0; k < 3; k++)
                fill(1 + i * 206 + k * 16, 20, 15, 172, RGB15(26, 25, 27), RGB15(17, 15, 19));
    if (g->machine == SLOT_RATS) // Csatornafal téglákból
        for (int i = 0; i < 24; i++)
            fill((i % 2 ? 207 : 0) + (i / 2 % 2 ? 25 : 0), 22 + i / 2 * 14, 23, 13, RGB15(9, 10, 8), RGB15(6, 7, 6));
    if (g->machine == SLOT_TOME) // Könyvgerincek
        for (int i = 0; i < 12; i++)
            fill(i / 6 * 208 + i % 6 * 8, 22 + (i * 7 & 7), 7, 170, i % 3 ? RGB15(13, 5, 8) : RGB15(6, 9, 12), RGB15(4, 2, 5));
    fill(edge, 26, 254 - edge, 160, RGB15(8, 5, 11), RGB15(4, 2, 6)); // A kijelzők sötét táblája
    fill(128 - s / 2 - 4, FLOOR - s - 4, s + 8, s + 8, RGB15(29, 22, 9), RGB15(13, 8, 4));
    fill(128 - s / 2 - 1, FLOOR - s - 1, s + 2, s + 2, RGB15(7, 4, 8), RGB15(4, 2, 6));
}

static void slot_cells(const SlotGame *g, int t, int frames)
{
    int s = side_of(g), unit = P(s) - P(2), part = frames > 1 ? t * 4096 / frames : 4096, moved = -1;
    bool gone = g->event == EV_WIN || g->event == EV_POWER;
    for (int c = 0; c < SLOT_CELLS; c++)
        if (g->event == EV_MOVE && g->mark[c] && c != g->car)
            moved = c; // Innen indult a járgány
    for (int c = 0; c < SLOT_CELLS; c++)
    {
        int col = c % SLOT_SIDE, line = c / SLOT_SIDE, x, y;
        if (col >= g->size || line >= g->size)
            continue;
        cell_place(g, c, &x, &y);
        bool lit = g->event == EV_WIN && g->mark[c];
        rgb back = (col + line) & 1 ? RGB15(9, 6, 12) : RGB15(11, 8, 14);
        fill((x >> 6) - s / 2, (y >> 6) - s / 2, s - 1, s - 1, lit ? gfx_mix(back, YELLOW, 8 + pulse(1600) / 400) : back, back);
    }
    for (int c = 0; c < SLOT_CELLS; c++)
    {
        int x, y, size = unit, symbol = g->cell[c];
        rgb tint = WHITE;
        if (!symbol)
            continue;
        cell_place(g, c, &x, &y);
        if ((g->event == EV_DROP || g->event == EV_FALL) && g->from[c])
        {
            // Esik: gyorsul, a jobb oldali oszlopok egy kicsit később érnek le.
            int late = part * 5 / 4 - c % SLOT_SIDE * 170, down = late <= 0 ? 0 : late >= 4096 ? 4096 : late * late / 4096;
            y -= (int)((int64_t)P(s) * g->from[c] * (4096 - down) / 4096);
        }
        if (g->event == EV_MOVE && moved >= 0 && (c == g->car || c == moved))
        {
            int fx, fy;
            cell_place(g, c == g->car ? moved : g->car, &fx, &fy);
            x = fx + (x - fx) * part / 4096;
            y = fy + (y - fy) * part / 4096;
        }
        if (gone && g->mark[c] == 3 && t * 8 % 16 > 9)
            tint = RGB15(12, 20, 31); // Belecsapott a villám
        if (gone && g->mark[c])
        {
            int end = part - 2300;
            bool stays = g->event == EV_POWER && g->mark[c] == 1;
            if (stays || end < 0)
                size += unit * pulse(1300) / 4096 / 7;
            else if (g->mark[c] == 2 && g->machine == SLOT_OLYMPUS)
            {
                size = unit * (end < 900 ? 900 - end : end - 900) / 900;
                symbol = end < 900 ? symbol : SYM_WILD;
            }
            else
                size = unit * (1796 - end) / 1796;
        }
        if (size <= 0)
            continue;
        size = size > unit * 5 / 4 ? unit * 5 / 4 : size;
        int id = first_sign[g->machine] + symbol - 1;
        if (g->machine == SLOT_RATS && symbol == SYM_CAR)
        {
            tint = gfx_mix(gang[(g->color - 1) % 5], WHITE, 8);
            size = size * 9 / 8;
        }
        sign(id, x, y, size, tint);
        if (g->machine == SLOT_TOME && symbol == SYM_WILD && g->extra[c])
        {
            char text[8];
            snprintf(text, sizeof(text), "%dx", g->extra[c]);
            print_at((x >> 6) + 7, (y >> 6) + 3, text, YELLOW);
        }
    }
    if (g->machine == SLOT_TOME && g->big_left)
    {
        int x, y;
        cell_place(g, g->big, &x, &y);
        sign(first_sign[SLOT_TOME] + SYM_WILD - 1, x + P(s) / 2, y - P(s) / 2, P(s) * 2 + pulse(500) / 40, WHITE);
    }
}

static void slot_sides(const SlotGame *g)
{
    static const char *const powers[] = { "Joker", "Aratás", "Csere" };
    char text[24];
    bool power = g->event == EV_POWER;
    if (g->machine == SLOT_OLYMPUS)
    {
        for (int i = 0; i < GODS; i++)
        {
            bool on = (power && g->power == i) || (g->mode && g->mode - 1 == i);
            fill(4, 34 + i * 50, 42, 42, on ? RGB15(30, 22, 8) : RGB15(10, 8, 15), on ? RGB15(18, 9, 4) : RGB15(5, 4, 9));
            sign(1 + i, P(25), P(55 + i * 50), P(38) + (power && g->power == i ? pulse(1500) / 6 : 0), on || !g->mode ? WHITE : RGB15(15, 15, 17));
        }
        meter(236, 92, 76, g->meter, 4, RGB15(31, 12, 5));
        print_at(221, 171, "Harag", CREAM);
    }
    else if (g->machine == SLOT_RATS)
    {
        for (int i = 0; i < 5; i++)
        {
            bool on = g->color - 1 == i;
            if (on)
                fill(3, 27 + i * 32, 42, 30, RGB15(30, 22, 8), RGB15(18, 10, 4));
            sign(first_sign[SLOT_RATS] + i, P(18), P(42 + i * 32), P(26), WHITE);
            snprintf(text, sizeof(text), "%d", g->level[i] + 1);
            print_at(38, 37 + i * 32, text, g->level[i] ? YELLOW : CREAM);
        }
        meter(236, 82, 60, g->meter, SLOT_FUEL, RGB15(31, 20, 5));
        print_at(219, 146, g->boost ? "Turbó!" : "Benzin", g->boost ? YELLOW : CREAM);
        for (int i = 0; i < 3; i++)
            sign(first_sign[SLOT_RATS] + SYM_PART + PART_BONUS - 1, P(218 + i * 14), P(168), P(14), i < g->keys ? WHITE : RGB15(6, 6, 7));
    }
    else
    {
        static const uint8_t doors[] = { 8, 16, 30 };
        sign(first_sign[SLOT_TOME], P(24), P(46), P(38) + (power ? pulse(1500) / 8 : 0), WHITE);
        meter(19, 70, 100, g->meter, BOOK_FULL, RGB15(24, 10, 31));
        for (int i = 0; i < 3; i++)
        {
            bool on = g->used > i;
            fill(14, 169 - 98 * doors[i] / BOOK_FULL, 20, 1, on ? YELLOW : GREY, on ? YELLOW : GREY);
            print_at(226, 92 + i * 22, powers[i], power && g->power == i ? YELLOW : on ? CREAM : RGB15(11, 9, 13));
        }
        snprintf(text, sizeof(text), "%d/%d", g->meter > BOOK_FULL ? BOOK_FULL : g->meter, BOOK_FULL);
        print_at(24, 172, text, g->meter >= BOOK_FULL ? YELLOW : CREAM);
    }
    if (g->machine != SLOT_TOME)
    {
        print_at(226, 30, "Szorzó", CREAM);
        snprintf(text, sizeof(text), "%dx", g->mult);
        write_big(226, 42, text, g->mult > 1 ? YELLOW : GREY, 2);
    }
    if (g->mode)
    {
        print_at(226, g->machine == SLOT_TOME ? 30 : 66, "Pörgés", CREAM);
        snprintf(text, sizeof(text), "%d", g->spins);
        print_at(226, g->machine == SLOT_TOME ? 42 : 77, text, YELLOW);
    }
}

static void draw_slot(const HostPacket *v, int local)
{
    static const char *const helpers[SLOTS][PARTS] = {
        { "Viharöreg villámot vág!", "Sörös Triton jokert ad!", "Csikk Úr átváltoztat!", "", "", "", "" },
        { "", "", "", "", "", "", "" },
        { "Jokerek a könyvből!", "Aratás: az olcsók eltűnnek!", "Az olcsókból drága lesz!", "", "", "", "" } };
    int t, frames, owner;
    const SlotGame *g = casino_slot(&t, &frames, &owner);
    char text[64], name[NAME_TEXT];
    if (!g)
        return;
    int stake = v->casino.slots[owner].stake;
    slot_back(g);
    slot_cells(g, t, frames);
    slot_sides(g);
    if (g->gain && (g->event == EV_WIN || g->event == EV_CLEAR || g->event == EV_POWER))
    {
        // A lépés nyereménye az első megjelölt mezőnél száll föl.
        int x = P(128), y = P(110);
        for (int c = SLOT_CELLS - 1; c >= 0; c--)
            if (g->mark[c])
                cell_place(g, c, &x, &y);
        snprintf(text, sizeof(text), "+%u", (unsigned)(((uint64_t)stake * g->gain + 5) / 10));
        write_big(x >> 6, (y >> 6) - 10 - t / 3, text, YELLOW, g->gain >= 500 ? 2 : 1);
    }
    if (g->event == EV_DONE && g->win >= 1000)
        for (int i = 0; i < 10; i++) // Zsetoneső a nagy nyereményhez
            sign(SIGN_CHIP, P(60 + i * 67 % 140), P(40 + (tick * 2 + i * 53) % 146), P(13), i & 1 ? YELLOW : RGB15(31, 14, 12));
    if (g->event == EV_CLEAR || (g->event == EV_DONE && g->win >= 1000))
    {
        fill(48, 76, 160, 58, YELLOW, RGB15(17, 10, 4));
        fill(50, 78, 156, 54, RGB15(13, 4, 14), RGB15(6, 2, 8));
    }
    if (g->event == EV_CLEAR)
        write_big(128, 94, "Üres tábla!", YELLOW, 2);
    if (g->event == EV_DONE && g->win >= 1000)
    {
        snprintf(text, sizeof(text), "%u!", (unsigned)(((uint64_t)stake * g->win + 5) / 10));
        write_big(128, 84, g->win >= 5000 ? "Őrült nyeremény" : "Szép nyeremény", CREAM, 1);
        write_big(128, 98, text, YELLOW, 3);
    }
    if (g->event == EV_POWER)
        snprintf(text, sizeof(text), "%s", helpers[g->machine][g->power % PARTS]);
    else if (owner != local)
    {
        name_text(v->players[owner].name, name);
        snprintf(text, sizeof(text), "%s: %s", slot_name(g->machine), name);
    }
    else
        snprintf(text, sizeof(text), "%s", slot_name(g->machine));
    header(text, g->event == EV_POWER ? YELLOW : CREAM);
}

void casino_draw_stage(const Hero heroes[], const HostPacket *v, int local, int frame)
{
    (void)frame;
    if (!ready)
        return;
    gfx_stage();
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(2));
    depth = FAR;
    bound = -1;
    tick++;
    switch (casino_stage())
    {
        case STAGE_WHEEL: draw_wheel(heroes, v); break;
        case STAGE_BLACKJACK: draw_blackjack(heroes, v, local); break;
        case STAGE_POKER: draw_poker(heroes, v, local); break;
        case STAGE_SLOT: draw_slot(v, local); break;
        default: break;
    }
    gfx_atlas();
}
