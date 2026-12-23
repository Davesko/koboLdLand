#include "story_game.h"

#include <nds.h>
#include <stdlib.h>
#include <string.h>

#include "fx.h"
#include "menu_style.h"
#include "quest_ink.h"
#include "sfx.h"

#define TILE   44 // Emlékszilánk
#define TILE_X 62
#define TILE_Y 26
#define THINGS 15
#define HOLD   36 // Ennyi képkockát kell a tárgyon állni
#define FACE_X 74
#define BEATS_MAX 32
#define DRUM_Y 112
#define EARLY  54 // Ennyi képkockával előbb látszik az ütés
#define SLACK  11
#define STRINGS 4
#define STRING_X(i) (44 + (i) * 56)
#define STRING_TOP 40
#define STRING_LONG 100
#define PIPE   33
#define PIPES_W 6
#define PIPES_H 4
#define PIPE_X 29
#define PIPE_Y 27
#define SPILL  3000 // Ennél jobban nem dőlhet a tálca
#define WALK   1500 // Képkockában mérve ilyen hosszú a terem
#define POT_X  128
#define POT_Y  104
#define JARS   6
#define DIAL_CX 128
#define DIAL_CY 94
#define NEAR   5200 // Innen kezd mozogni a tű
#define EXACT  620
#define DOT_X(i) (76 + (i) % 3 * 52)
#define DOT_Y(i) (44 + (i) / 3 * 49)
#define LOOPS  40

typedef struct { int16_t x, y; } Point;

static struct
{
    QuestClue *clue;
    Rng *rng;
    int hard, faults, wait, round, held, pen_x, pen_y;
    bool down;
    const char *hint;
    uint8_t tile[9];
    Point thing[THINGS], piece;
    uint8_t kind[THINGS], found;
    int still;
    uint8_t slot[3];
    int16_t beat[BEATS_MAX];
    uint8_t side[BEATS_MAX], beats, next, missed;
    int clock, ring;
    uint8_t pitch[STRINGS], target[STRINGS], tuned;
    uint8_t pipe[PIPES_H][PIPES_W], wet[PIPES_H];
    int from, to;
    int32_t lean, swing;
    int gust, walked;
    int turned, last;
    bool poured;
    uint8_t path[12];
    Point loop[LOOPS];
} s;

const uint16_t story_colors[16] = {
    RGB15(4, 5, 11), RGB15(17, 10, 5), RGB15(10, 6, 4), RGB15(31, 13, 3), // Éj, fa, sötét fa, láng
    RGB15(31, 25, 6), RGB15(31, 31, 24), RGB15(31, 27, 21), RGB15(22, 27, 31), // Sárga, fehér, krém, jég
    RGB15(3, 3, 4), RGB15(29, 7, 6), RGB15(10, 22, 9), RGB15(9, 17, 29), // Fekete, piros, zöld, kék
    RGB15(8, 8, 13), RGB15(15, 16, 21), RGB15(21, 10, 26), RGB15(13, 27, 29), // Kő, fém, lila, gőz
};
enum { S_NIGHT, S_WOOD, S_DARK, S_FIRE, S_YELLOW, S_WHITE, S_CREAM, S_ICE, S_BLACK, S_RED, S_GREEN, S_BLUE,
       S_STONE, S_METAL, S_PLUM, S_STEAM };

const char *story_game_hint(void) { return s.hint; }

// A hibákat itt is számolja: ötödikre vége.
static int wrong(void) { return ++s.faults > 4 ? STORY_LOST : STORY_BAD; }

static void shuffle(uint8_t *list, int n)
{
    for (int i = n - 1; i > 0; i--)
    {
        int k = rng_range(s.rng, 0, i);
        uint8_t t = list[i];
        list[i] = list[k];
        list[k] = t;
    }
}

// --- PUZZLE --------------------------------------------------------------------

static int tiles_right(void)
{
    int n = 0;
    for (int i = 0; i < 9; i++)
        n += s.tile[i] == i;
    return n;
}

static void open_puzzle(void)
{
    for (int i = 0; i < 9; i++)
        s.tile[i] = i;
    do
        shuffle(s.tile, 9);
    while (tiles_right() > 1);
    s.clue->list[0] = rng_range(s.rng, 0, PICTURES - 1);
}

static int tile_under(int x, int y)
{
    if (x < TILE_X || y < TILE_Y || x >= TILE_X + 3 * TILE || y >= TILE_Y + 3 * TILE)
        return -1;
    return (x - TILE_X) / TILE + (y - TILE_Y) / TILE * 3;
}

static int play_puzzle(const Input *in, bool press)
{
    s.hint = "Húzd a szilánkokat a helyükre! Fent a kész emlék.";
    if (press)
        s.held = tile_under(in->touch_x, in->touch_y);
    if (in->touching)
    {
        s.pen_x = in->touch_x;
        s.pen_y = in->touch_y;
        return STORY_NOTHING;
    }
    int from = s.held, to = tile_under(s.pen_x, s.pen_y), before = tiles_right();
    s.held = -1;
    if (from < 0 || to < 0 || from == to)
        return STORY_NOTHING;
    uint8_t t = s.tile[from];
    s.tile[from] = s.tile[to];
    s.tile[to] = t;
    int now = tiles_right();
    if (now == 9)
        return STORY_WON;
    sfx_play(SFX_SWING, 0);
    return now > before ? STORY_GOOD : STORY_NOTHING;
}

static void draw_tile(int piece, int x, int y)
{
    int side = TILE / 4;
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++)
            ui_fill(x + i * side, y + j * side, side, side,
                    INKS(picture_at(s.clue->list[0], piece % 3 * 4 + i, piece / 3 * 4 + j)));
    ui_outline(x, y, TILE, TILE, INKS(S_ICE));
}

static void draw_puzzle(void)
{
    wood(TOP - 3, BOTTOM - TOP + 3);
    for (int i = 0; i < 9; i++)
    {
        int x = TILE_X + i % 3 * TILE, y = TILE_Y + i / 3 * TILE;
        if (i == s.held)
            ui_fill(x, y, TILE, TILE, INKS(S_BLACK));
        else
            draw_tile(s.tile[i], x, y);
    }
    if (s.held >= 0)
        draw_tile(s.tile[s.held], fx_clamp(s.pen_x - TILE / 2, 0, UI_WIDTH - TILE), fx_clamp(s.pen_y - TILE / 2, TOP, BOTTOM - TILE));
}

// --- LAMP ----------------------------------------------------------------------

static void open_lamp(void)
{
    uint8_t order[PIC_THINGS];
    for (int i = 0; i < PIC_THINGS; i++)
        order[i] = i;
    shuffle(order, PIC_THINGS);
    s.clue->length = 3;
    memcpy(s.clue->list, order, 3);
    // Mindegyik keresettből pontosan egy van, a többi hely csupa más lom.
    for (int i = 0; i < THINGS; i++)
        s.kind[i] = i < 3 ? order[i] : order[rng_range(s.rng, 3, PIC_THINGS - 1)];
    shuffle(s.kind, THINGS);
    for (int i = 0; i < THINGS; i++)
        s.thing[i] = (Point){ 30 + i % 5 * 49 + rng_range(s.rng, -8, 8), 48 + i / 5 * 44 + rng_range(s.rng, -7, 7) };
}

static int play_lamp(const Input *in, bool press)
{
    s.hint = "Világíts körbe! Állj meg azon, amit fent látsz.";
    if (press)
        s.held = -1;
    s.down = in->touching;
    if (!in->touching)
    {
        s.still = 0;
        return STORY_NOTHING;
    }
    s.pen_x = in->touch_x;
    s.pen_y = in->touch_y;
    int at = -1;
    for (int i = 0; i < THINGS; i++)
        if (!(s.found >> i & 1) && s.thing[i].x && within(s.pen_x, s.pen_y, s.thing[i].x, s.thing[i].y, 13))
            at = i;
    if (at != s.held || at < 0)
    {
        s.held = at;
        s.still = 0;
        return STORY_NOTHING;
    }
    if (++s.still != HOLD)
        return STORY_NOTHING;
    for (int k = 0; k < 3; k++)
        if (s.clue->list[k] == s.kind[at])
        {
            s.clue->linked |= 1 << k;
            s.thing[at].x = 0;
            return s.clue->linked == 7 ? STORY_WON : STORY_GOOD;
        }
    return wrong();
}

static void draw_lamp(int frame)
{
    ui_fill(0, TOP - 3, UI_WIDTH, BOTTOM - TOP + 3, INKS(S_BLACK));
    if (!s.down)
    {
        ui_text_center(128, 88, "Koromsötét van.", MUTE, false);
        return;
    }
    int r = 34 + (frame >> 2 & 1);
    disc(s.pen_x, s.pen_y, r + 5, INKS(S_DARK));
    disc(s.pen_x, s.pen_y, r, INKS(S_WOOD));
    for (int i = 0; i < THINGS; i++)
        if (s.thing[i].x && within(s.pen_x, s.pen_y, s.thing[i].x, s.thing[i].y, r - 4))
            icon(s.kind[i], s.thing[i].x, s.thing[i].y, 3, INKS(S_CREAM));
    if (s.held >= 0)
        ui_fill(fx_clamp(s.pen_x - 18, 0, 219), fx_clamp(s.pen_y - 30, TOP, BOTTOM), s.still * 36 / HOLD, 4, INKS(S_YELLOW));
}

// --- FACE ----------------------------------------------------------------------

// A tettes mindig ugyanaz: fáradt szem, nyírt bajusz, keménykalap.
static const uint8_t face_first[3] = { PIC_HATS, PIC_EYES, PIC_LIPS };
static const uint8_t face_y[3] = { 54, 88, 116 };

static void open_face(void)
{
    s.clue->length = 3;
    for (int k = 0; k < 3; k++)
    {
        s.clue->list[k] = face_first[k];
        s.slot[k] = 0xff;
    }
    for (int i = 0; i < 12; i++)
        s.path[i] = i;
    shuffle(s.path, 12);
    s.wait = 100;
    s.clue->show = true;
}

static Point tray_at(int i) { return (Point){ 162 + i % 3 * 34, 42 + i / 3 * 34 }; }

static int play_face(const Input *in, bool press)
{
    s.hint = "Rakd ki az arcot! Fent csak fel-felvillan.";
    if (--s.wait < 0)
    {
        s.clue->show = !s.clue->show;
        s.wait = s.clue->show ? 60 - s.hard * 8 : 130 + s.hard * 20;
    }
    if (press)
    {
        s.held = -1;
        for (int i = 0; i < 12; i++)
            if (within(in->touch_x, in->touch_y, tray_at(i).x, tray_at(i).y, 16))
                s.held = i;
    }
    if (s.held < 0)
        return STORY_NOTHING;
    if (in->touching)
    {
        s.piece = (Point){ in->touch_x, in->touch_y };
        return STORY_NOTHING;
    }
    int part = s.path[s.held], slot = part / 4;
    s.held = -1;
    if (!within(s.piece.x, s.piece.y, FACE_X, face_y[slot], 24))
        return STORY_NOTHING;
    if (part % 4)
        return wrong();
    s.slot[slot] = part % 4;
    for (int k = 0; k < 3; k++)
        if (s.slot[k])
            return STORY_GOOD;
    return STORY_WON;
}

static void draw_part(int part, int x, int y, int scale)
{
    static const uint8_t inks[3] = { S_BLUE, S_BLACK, S_DARK };
    icon(face_first[part / 4] + part % 4, x, y, scale, INKS(inks[part / 4]));
}

static void draw_face(void)
{
    wood(TOP - 3, BOTTOM - TOP + 3);
    ui_fill(12, TOP + 2, 126, BOTTOM - TOP - 6, INKS(S_CREAM)); // Az Atya papírja
    for (int k = -1; k <= 1; k += 2) // Fülek
        bar(FACE_X + k * 34, 86, FACE_X + k * 52, 74, 5, INKS(S_WOOD));
    disc(FACE_X, 94, 39, INKS(S_DARK));
    disc(FACE_X, 94, 37, INKS(S_GREEN));
    disc(FACE_X, 101, 5, INKS(S_DARK));
    for (int k = 0; k < 3; k++)
        if (!s.slot[k])
            draw_part(k * 4, FACE_X, face_y[k], 5);
        else
            ui_outline(FACE_X - 21, face_y[k] - 12, 42, 24, INKS(S_DARK));
    for (int i = 0; i < 12; i++)
    {
        Point at = tray_at(i);
        card(at.x - 15, at.y - 15, 31, 31, i == s.held ? INK : PAPER);
        if (i != s.held)
            draw_part(s.path[i], at.x, at.y, 3);
    }
    if (s.held >= 0)
        draw_part(s.path[s.held], fx_clamp(s.piece.x, 20, 235), fx_clamp(s.piece.y, TOP + 20, BOTTOM - 20), 5);
}

// --- DRUM ----------------------------------------------------------------------

static void open_drum(void)
{
    int at = 130;
    s.beats = 22 + s.hard * 3;
    for (int i = 0; i < s.beats; i++)
    {
        s.beat[i] = at;
        s.side[i] = rng_range(s.rng, 0, 1);
        // Negyedek, közte néhány nyolcad
        at += rng_chance(s.rng, 1, 3) ? 26 - s.hard : 48 - s.hard * 3;
    }
}

static int play_drum(const Input *in, bool press)
{
    s.hint = "Üsd a dobot, amikor a karika összeér!";
    s.clock++;
    if (s.ring)
        s.ring--;
    // Amit a felső képernyő mutat: a következő ütések
    s.clue->length = 0;
    for (int i = s.next; i < s.beats && s.clue->length < 6; i++)
        s.clue->list[s.clue->length++] = s.side[i] << 7 | fx_clamp((s.beat[i] - s.clock) / 3, 0, 127);
    int event = STORY_NOTHING;
    if (s.next < s.beats && s.clock > s.beat[s.next] + SLACK)
    {
        s.next++;
        s.missed++;
        event = STORY_BAD;
    }
    else if (press && in->touch_y > TOP && in->touch_y < BOTTOM)
    {
        int side = in->touch_x >= 128;
        s.held = side;
        s.ring = 8;
        bool hit = s.next < s.beats && s.side[s.next] == side && abs(s.clock - s.beat[s.next]) <= SLACK;
        sfx_play(hit ? SFX_BOOM : SFX_SWING, 0);
        if (hit)
        {
            s.next++;
            s.clue->step++;
        }
        else
        {
            s.missed++;
            event = STORY_BAD;
        }
    }
    if (s.missed > 6)
        return STORY_LOST;
    return s.next == s.beats ? STORY_WON : event;
}

static void ring(int cx, int cy, int r, int color)
{
    for (int k = 0; k < 32; k++)
        disc(cx + (sinLerp(k * 1024) * r >> 12), cy + (cosLerp(k * 1024) * r >> 12), 1, color);
}

static void draw_drum(void)
{
    ui_fill(0, TOP - 3, UI_WIDTH, BOTTOM - TOP + 3, INKS(S_NIGHT));
    for (int side = 0; side < 2; side++)
    {
        int x = 66 + side * 124, press = s.ring && s.held == side ? 2 : 0;
        disc(x, DRUM_Y, 37, INKS(side ? S_BLUE : S_RED));
        disc(x, DRUM_Y, 31 - press, INKS(S_CREAM));
        disc(x, DRUM_Y, 7, INKS(side ? S_BLUE : S_RED));
        for (int i = s.next; i < s.beats && i < s.next + 4; i++)
        {
            int left = s.beat[i] - s.clock;
            if (s.side[i] == side && left < EARLY)
                ring(x, DRUM_Y, 34 + (left > 0 ? left : 0), INKS(left <= SLACK ? S_WHITE : S_YELLOW));
        }
    }
    for (int k = 0; k < 7; k++) // Ennyi hiba fér még bele
        disc(98 + k * 10, 34, 3, INKS(k < s.missed ? S_BLACK : S_FIRE));
}

// --- TUNE ----------------------------------------------------------------------

static void open_tune(void)
{
    for (int i = 0; i < STRINGS; i++)
    {
        s.target[i] = rng_range(s.rng, 12, 88);
        s.pitch[i] = s.target[i] > 50 ? rng_range(s.rng, 5, s.target[i] - 25) : rng_range(s.rng, s.target[i] + 25, 95);
    }
    s.clue->goal = s.target[0];
    s.clue->now = s.pitch[0];
}

static int play_tune(const Input *in, bool press)
{
    s.hint = "Feszítsd, amíg fent egybeesik a két hullám!";
    if (press)
    {
        s.held = -1;
        for (int i = 0; i < STRINGS; i++)
            if (!(s.tuned >> i & 1)
                && within(in->touch_x, in->touch_y, STRING_X(i), STRING_TOP + s.pitch[i] * STRING_LONG / 100, 20))
                s.held = i;
        s.pen_y = in->touch_y;
        s.wait = 0;
    }
    if (s.held < 0)
        return STORY_NOTHING;
    int i = s.held, off = abs(s.pitch[i] - s.target[i]);
    if (in->touching)
    {
        s.pitch[i] = fx_clamp(s.pitch[i] + in->touch_y - s.pen_y, 0, 100);
        s.pen_y = in->touch_y;
        s.clue->goal = s.target[i];
        s.clue->now = s.pitch[i];
        s.clue->show = abs(s.clue->now - s.clue->goal) <= 3;
        if (++s.wait % (6 + off / 3) == 0) // Közeledve egyre sűrűbben pendül
            sfx_play(s.clue->show ? SFX_READY : SFX_SHOT, 0);
        return STORY_NOTHING;
    }
    s.held = -1;
    if (off > 3)
        return s.wait > 12 ? wrong() : STORY_NOTHING;
    s.tuned |= 1 << i;
    s.clue->step++;
    return s.tuned == (1 << STRINGS) - 1 ? STORY_WON : STORY_GOOD;
}

static void draw_tune(int frame)
{
    wood(TOP - 3, BOTTOM - TOP + 3);
    for (int i = 0; i < STRINGS; i++)
    {
        int x = STRING_X(i), y = STRING_TOP + s.pitch[i] * STRING_LONG / 100, done = s.tuned >> i & 1;
        ui_fill(x - 9, STRING_TOP - 10, 18, STRING_LONG + 20, INKS(S_DARK));
        int shake = i == s.held ? (frame & 2) - 1 : 0;
        ui_fill(x - 1 + shake, STRING_TOP - 8, 2, STRING_LONG + 16, INKS(done ? S_GREEN : S_METAL));
        disc(x, y, 14, UI_INK);
        disc(x, y, 12, done ? MINT : i == s.held ? INKS(S_WHITE) : GOLD);
        if (!done)
            ui_fill(x - 6, y - 1, 12, 2, UI_INK);
    }
}

// --- PIPES ---------------------------------------------------------------------

// Egy cső a négy irányba nyíló végeinek bitjei: 1 fel, 2 jobbra, 4 le, 8 balra.
static int spin(int pipe) { return (pipe << 1 | pipe >> 3) & 15; }

static bool flow(void)
{
    memset(s.wet, 0, sizeof(s.wet));
    if (!(s.pipe[s.from][0] & 8))
        return false;
    s.wet[s.from] = 1;
    for (bool more = true; more;)
    {
        more = false;
        for (int y = 0; y < PIPES_H; y++)
            for (int x = 0; x < PIPES_W; x++)
            {
                if (s.wet[y] >> x & 1)
                    continue;
                int p = s.pipe[y][x];
                bool in = (p & 1 && y && s.wet[y - 1] >> x & 1 && s.pipe[y - 1][x] & 4)
                          || (p & 4 && y < PIPES_H - 1 && s.wet[y + 1] >> x & 1 && s.pipe[y + 1][x] & 1)
                          || (p & 8 && x && s.wet[y] >> (x - 1) & 1 && s.pipe[y][x - 1] & 2)
                          || (p & 2 && x < PIPES_W - 1 && s.wet[y] >> (x + 1) & 1 && s.pipe[y][x + 1] & 8);
                if (in)
                {
                    s.wet[y] |= 1 << x;
                    more = true;
                }
            }
    }
    return s.wet[s.to] >> (PIPES_W - 1) & 1 && s.pipe[s.to][PIPES_W - 1] & 2;
}

static void open_pipes(void)
{
    do
    {
        memset(s.pipe, 0, sizeof(s.pipe));
        int y = s.from = rng_range(s.rng, 0, PIPES_H - 1);
        for (int x = 0; x < PIPES_W; x++) // Egy biztosan járható út
        {
            int next = rng_range(s.rng, 0, PIPES_H - 1);
            s.pipe[y][x] |= 8;
            for (; y != next; y += next > y ? 1 : -1)
            {
                s.pipe[y][x] |= next > y ? 4 : 1;
                s.pipe[y + (next > y ? 1 : -1)][x] |= next > y ? 1 : 4;
            }
            s.pipe[y][x] |= 2;
        }
        s.to = y;
        for (int k = 0; k < PIPES_W * PIPES_H; k++)
        {
            uint8_t *p = &s.pipe[k / PIPES_W][k % PIPES_W];
            if (!*p)
                *p = rng_chance(s.rng, 1, 2) ? 3 : 5;
            for (int turns = rng_range(s.rng, 0, 3); turns > 0; turns--)
                *p = spin(*p);
        }
    } while (flow());
}

static int play_pipes(const Input *in, bool press)
{
    s.hint = "Koppintással forgasd, amíg át nem ér a gőz!";
    s.clue->now = ++s.clock * 100 / 5400;
    if (!press || in->touch_x < PIPE_X || in->touch_y < PIPE_Y)
        return STORY_NOTHING;
    int x = (in->touch_x - PIPE_X) / PIPE, y = (in->touch_y - PIPE_Y) / PIPE;
    if (x >= PIPES_W || y >= PIPES_H)
        return STORY_NOTHING;
    s.pipe[y][x] = spin(s.pipe[y][x]);
    sfx_play(SFX_SWING, 0);
    return flow() ? STORY_WON : STORY_NOTHING;
}

static void draw_pipes(int frame)
{
    ui_fill(0, TOP - 3, UI_WIDTH, BOTTOM - TOP + 3, INKS(S_STONE));
    ui_fill(0, PIPE_Y + s.from * PIPE + 10, PIPE_X, 13, INKS(S_FIRE)); // A kazántól a kéményig
    ui_fill(PIPE_X + PIPES_W * PIPE, PIPE_Y + s.to * PIPE + 10, UI_WIDTH - PIPE_X - PIPES_W * PIPE, 13, INKS(S_STEAM));
    for (int y = 0; y < PIPES_H; y++)
        for (int x = 0; x < PIPES_W; x++)
        {
            int px = PIPE_X + x * PIPE, py = PIPE_Y + y * PIPE, p = s.pipe[y][x], wet = s.wet[y] >> x & 1;
            ui_fill(px, py, PIPE - 1, PIPE - 1, INKS(S_BLACK));
            for (int layer = 0; layer < 2; layer++)
            {
                int w = layer ? 7 : 11, half = w / 2, c = PIPE / 2;
                int color = layer ? INKS(wet ? frame >> 3 & 1 ? S_FIRE : S_YELLOW : S_METAL) : UI_INK;
                ui_fill(px + c - half, py + c - half, w, w, color);
                if (p & 1) ui_fill(px + c - half, py, w, c, color);
                if (p & 4) ui_fill(px + c - half, py + c, w, c, color);
                if (p & 8) ui_fill(px, py + c - half, c, w, color);
                if (p & 2) ui_fill(px + c, py + c - half, c, w, color);
            }
        }
}

// --- BALANCE -------------------------------------------------------------------

static int play_balance(const Input *in, bool press)
{
    s.hint = "Tartsd a tollat, és told ellenkező irányba!";
    if (press)
        s.down = true;
    if (!in->touching)
    {
        s.down = false; // Letette: áll, és kiegyenesedik
        s.lean = s.lean * 15 / 16;
        s.swing = 0;
        return STORY_NOTHING;
    }
    if (!s.down)
        return STORY_NOTHING;
    s.pen_x = in->touch_x;
    if (--s.wait < 0)
    {
        // Mindig szól előre: a nyíl előbb jelenik meg, mint a lökés.
        s.gust = s.clue->goal;
        s.clue->goal = (rng_range(s.rng, 0, 1) ? 1 : -1) * rng_range(s.rng, 18, 30 + s.hard * 5);
        s.wait = 75 - s.hard * 6;
    }
    s.swing += s.gust + s.lean / 90 + (s.pen_x - 128) * 5 / 6;
    s.swing = s.swing * 15 / 16;
    s.lean += s.swing / 6;
    s.clue->now = s.lean * 100 / SPILL;
    if (abs(s.lean) > SPILL)
    {
        s.lean = s.swing = 0;
        s.gust = 0;
        s.wait = 60;
        s.down = false;
        s.walked = s.walked * 3 / 4;
        return wrong();
    }
    return ++s.walked >= WALK - 300 + s.hard * 100 ? STORY_WON : STORY_NOTHING;
}

static void draw_balance(int frame)
{
    ui_fill(0, TOP - 3, UI_WIDTH, BOTTOM - TOP + 3, INKS(S_DARK));
    for (int x = -(s.walked & 31); x < UI_WIDTH; x += 32) // Szőnyeg fut alatta
        ui_fill(x, 150, 16, BOTTOM - 150, INKS(S_RED));
    int rise = s.lean * 34 / SPILL;
    bar(128, 146, 128, 116, 4, INKS(S_GREEN)); // A pincér karja
    bar(58, 108 - rise, 198, 108 + rise, 3, UI_INK);
    bar(58, 107 - rise, 198, 107 + rise, 2, INKS(S_METAL));
    for (int k = -2; k <= 2; k++)
    {
        int x = 128 + k * 28 + s.lean * 8 / SPILL, y = 104 + rise * k * 28 / 70;
        ui_fill(x - 7, y - 24, 15, 22, INKS(S_YELLOW));
        ui_fill(x - 7, y - 27 + ((frame + k * 5) >> 3 & 1), 15, 5, INKS(S_WHITE));
        ui_outline(x - 7, y - 24, 15, 22, UI_INK);
    }
    disc(s.down ? s.pen_x : 128, 134, 9, s.down ? MINT : GOLD); // Az ellensúly
    ui_fill(28, 30, 200, 6, INKS(S_BLACK));
    ui_fill(28, 30, 200 * s.walked / (WALK - 300 + s.hard * 100), 6, INKS(S_GREEN));
}

// --- MIX -----------------------------------------------------------------------

static const Point jars[JARS] = { { 26, 46 }, { 26, 92 }, { 26, 138 }, { 230, 46 }, { 230, 92 }, { 230, 138 } };

static void open_mix(void)
{
    uint8_t order[PIC_THINGS];
    for (int i = 0; i < PIC_THINGS; i++)
        order[i] = i;
    shuffle(order, PIC_THINGS);
    memcpy(s.kind, order, JARS);
    s.clue->length = 4;
    for (int i = 0; i < 4; i++) // A felső bit a keverés iránya
        s.clue->list[i] = s.kind[rng_range(s.rng, 0, JARS - 1)] | rng_range(s.rng, 0, 1) << 7;
}

static int play_mix(const Input *in, bool press)
{
    int step = s.clue->list[s.clue->step];
    if (!s.poured)
    {
        s.hint = "Húzd a bográcsba, ami fent következik!";
        if (press)
        {
            s.held = -1;
            for (int i = 0; i < JARS; i++)
                if (within(in->touch_x, in->touch_y, jars[i].x, jars[i].y, 20))
                    s.held = i;
        }
        if (s.held < 0)
            return STORY_NOTHING;
        if (in->touching)
        {
            s.piece = (Point){ in->touch_x, in->touch_y };
            return STORY_NOTHING;
        }
        int jar = s.held;
        s.held = -1;
        if (!within(s.piece.x, s.piece.y, POT_X, POT_Y, 38))
            return STORY_NOTHING;
        if (s.kind[jar] != (step & 127))
            return wrong();
        s.poured = true;
        s.turned = 0;
        s.clue->show = true;
        return STORY_GOOD;
    }
    s.hint = step & 128 ? "Keverd körbe balra, ahogy a nyíl mutatja!" : "Keverd körbe jobbra, ahogy a nyíl mutatja!";
    if (!in->touching || within(in->touch_x, in->touch_y, POT_X, POT_Y, 7)
        || !within(in->touch_x, in->touch_y, POT_X, POT_Y, 56))
    {
        s.down = false;
        return STORY_NOTHING;
    }
    int angle = fx_heading(in->touch_x - POT_X, in->touch_y - POT_Y);
    if (!s.down || press)
        s.last = angle;
    s.down = true;
    // A képernyőn lefelé nő az y: az óramutató járása itt a csökkenő szög.
    s.turned += fx_turn(s.last, angle) * (step & 128 ? 1 : -1);
    s.last = angle;
    s.clue->now = fx_clamp(s.turned / 655, 0, 100);
    if (s.turned < -24576)
    {
        s.turned = 0;
        s.down = false;
        return wrong();
    }
    if (s.turned < 65536)
        return STORY_NOTHING;
    s.poured = s.clue->show = s.down = false;
    return ++s.clue->step == s.clue->length ? STORY_WON : STORY_GOOD;
}

static void draw_mix(int frame)
{
    static const uint8_t brews[5] = { S_BLUE, S_GREEN, S_PLUM, S_FIRE, S_YELLOW };
    wood(TOP - 3, BOTTOM - TOP + 3);
    for (int i = 0; i < JARS; i++)
    {
        card(jars[i].x - 18, jars[i].y - 18, 37, 37, i == s.held ? INK : PAPER);
        if (i != s.held)
            icon(s.kind[i], jars[i].x, jars[i].y, 3, INKS(S_DARK));
    }
    disc(POT_X, POT_Y, 53, UI_INK);
    disc(POT_X, POT_Y, 50, INKS(S_METAL));
    disc(POT_X, POT_Y, 44, INKS(brews[fx_clamp(s.clue->step + s.poured, 0, 4)]));
    int a = (s.poured ? s.last : 0) & 32767;
    for (int k = 0; k < 5; k++) // Buborékok, keveréskor együtt forognak
    {
        int b = a + k * 6553, r = 12 + k * 6;
        disc(POT_X + (sinLerp(b & 32767) * r >> 12), POT_Y + (cosLerp(b & 32767) * r >> 12), 2 + ((frame >> 3) + k) % 3, INKS(S_WHITE));
    }
    if (s.poured)
    {
        bool left = s.clue->list[s.clue->step] >> 7;
        for (int k = 0; k < 7; k++) // Körbe futó pöttyök a jó irányba
        {
            int b = ((left ? 1 : -1) * frame * 300 + k * 1100 * (left ? 1 : -1)) & 32767;
            disc(POT_X + (sinLerp(b) * 48 >> 12), POT_Y + (cosLerp(b) * 48 >> 12), 1 + k / 2, INKS(S_YELLOW));
        }
        ui_fill(POT_X - 40, BOTTOM - 5, 80 * s.clue->now / 100, 4, INKS(S_GREEN));
    }
    else if (s.held >= 0)
        icon(s.kind[s.held], s.piece.x, fx_clamp(s.piece.y, TOP + 12, BOTTOM - 12), 4, INKS(S_WHITE));
}

// --- CRACK ---------------------------------------------------------------------

static void new_notch(void)
{
    int old = s.to;
    do
        s.to = rng_range(s.rng, 0, 63) * 512;
    while (abs(fx_turn(old, s.to)) < 7000);
    s.clue->now = s.still = 0;
}

static void open_crack(void)
{
    s.clue->length = 3 + (s.hard > 1);
    s.to = s.from = 0;
    new_notch();
}

static int play_crack(const Input *in, bool press)
{
    s.hint = "Tekerd körbe! Ha fent kilendül a tű, állj meg!";
    if (!in->touching || within(in->touch_x, in->touch_y, DIAL_CX, DIAL_CY, 9))
    {
        s.down = false;
        s.still = 0;
        return STORY_NOTHING;
    }
    int angle = fx_heading(in->touch_x - DIAL_CX, in->touch_y - DIAL_CY);
    if (!s.down || press)
        s.last = angle;
    s.down = true;
    int step = fx_turn(s.last, angle), before = s.from / 1024;
    s.last = angle;
    s.from = (s.from + step) & 32767;
    if (s.from / 1024 != before)
        sfx_play(SFX_SHOT, 0);
    int off = abs(fx_turn(s.from, s.to));
    s.clue->now = off < NEAR ? 100 - off * 80 / NEAR : 0;
    s.clue->show = off < EXACT;
    if (off >= EXACT || abs(step) > 260)
    {
        s.still = 0;
        return STORY_NOTHING;
    }
    if (++s.still < 32)
        return STORY_NOTHING;
    s.clue->show = false;
    if (++s.clue->step == s.clue->length)
        return STORY_WON;
    new_notch();
    return STORY_GOOD;
}

static void draw_crack(void)
{
    ui_fill(0, TOP - 3, UI_WIDTH, BOTTOM - TOP + 3, INKS(S_STONE));
    for (int k = 0; k < 4; k++) // Szegecsek
        disc(16 + (k & 1) * 224, 36 + (k >> 1) * 114, 5, INKS(S_METAL));
    disc(DIAL_CX, DIAL_CY, 64, UI_INK);
    disc(DIAL_CX, DIAL_CY, 61, INKS(S_METAL));
    disc(DIAL_CX, DIAL_CY, 46, INKS(S_BLACK));
    for (int k = 0; k < 16; k++)
    {
        int a = (s.from + k * 2048) & 32767, x = sinLerp(a), y = cosLerp(a);
        disc(DIAL_CX + (x * 54 >> 12), DIAL_CY + (y * 54 >> 12), k ? k % 4 ? 1 : 3 : 5, INKS(k ? S_BLACK : S_RED));
    }
    int x = sinLerp(s.from & 32767), y = cosLerp(s.from & 32767);
    bar(DIAL_CX - (x * 30 >> 12), DIAL_CY - (y * 30 >> 12), DIAL_CX + (x * 34 >> 12), DIAL_CY + (y * 34 >> 12), 6, INKS(S_YELLOW));
    for (int k = 0; k < s.clue->length; k++)
        disc(222, 60 + k * 18, 6, k < s.clue->step ? MINT : INKS(S_BLACK));
    ui_fill(DIAL_CX - 32, TOP - 1, s.still * 2, 4, INKS(S_GREEN));
}

// --- RUNE ----------------------------------------------------------------------

static bool beside_dot(int a, int b) { return a != b && abs(a % 3 - b % 3) <= 1 && abs(a / 3 - b / 3) <= 1; }

static void new_rune(void)
{
    int length = 5 + (s.hard > 1) + (s.round > 1);
    s.clue->step = 0;
    for (;;) // Csak szomszédos pontra lép, így nincs kétes átugrás
    {
        int used = 0, n = 0, at = rng_range(s.rng, 0, 8);
        for (int go = 0; n < length && go < 40; go++)
        {
            if (!(used >> at & 1) && (!n || beside_dot(s.clue->list[n - 1], at)))
            {
                s.clue->list[n++] = at;
                used |= 1 << at;
            }
            at = rng_range(s.rng, 0, 8);
        }
        if (n == length)
            break;
    }
    s.clue->length = length;
}

static int play_rune(const Input *in, bool press)
{
    s.hint = "Rajzold egy vonással, ahogy fent a varjú lép!";
    if (press)
    {
        s.clue->step = 0;
        s.down = true;
    }
    if (!in->touching)
    {
        s.clue->step = 0;
        s.down = false;
        return STORY_NOTHING;
    }
    if (!s.down)
        return STORY_NOTHING;
    s.pen_x = in->touch_x;
    s.pen_y = in->touch_y;
    for (int i = 0; i < 9; i++)
    {
        if (!within(s.pen_x, s.pen_y, DOT_X(i), DOT_Y(i), 13) || (s.clue->step && s.clue->list[s.clue->step - 1] == i))
            continue;
        if (s.clue->list[s.clue->step] != i)
        {
            s.down = false;
            s.clue->step = 0;
            return wrong();
        }
        sfx_play(SFX_SHOT, 0);
        if (++s.clue->step < s.clue->length)
            return STORY_NOTHING;
        s.down = false;
        if (++s.round == 3)
            return STORY_WON;
        new_rune();
        return STORY_GOOD;
    }
    return STORY_NOTHING;
}

static void draw_rune(int frame)
{
    ui_fill(0, TOP - 3, UI_WIDTH, BOTTOM - TOP + 3, INKS(S_STONE));
    ui_fill(48, TOP, 160, BOTTOM - TOP - 2, INKS(S_NIGHT));
    for (int k = 0; k < s.clue->step; k++)
    {
        int a = s.clue->list[k], b = s.clue->list[k + 1];
        if (k + 1 < s.clue->step)
            bar(DOT_X(a), DOT_Y(a), DOT_X(b), DOT_Y(b), 4, INKS(S_PLUM));
        else if (s.down)
            bar(DOT_X(a), DOT_Y(a), s.pen_x, fx_clamp(s.pen_y, TOP, BOTTOM - 4), 3, INKS(S_PLUM));
    }
    for (int i = 0; i < 9; i++)
    {
        bool lit = false;
        for (int k = 0; k < s.clue->step; k++)
            lit |= s.clue->list[k] == i;
        disc(DOT_X(i), DOT_Y(i), 10, INKS(S_METAL));
        disc(DOT_X(i), DOT_Y(i), 7 - (frame >> 4 & 1), INKS(lit ? S_YELLOW : S_BLACK));
    }
    for (int k = 0; k < 3; k++)
        disc(28, 60 + k * 20, 6, k < s.round ? MINT : INKS(S_BLACK));
}

// --- STARS ---------------------------------------------------------------------

static void open_stars(void)
{
    uint8_t cell[12], order[STARS];
    for (int i = 0; i < 12; i++)
        cell[i] = i;
    shuffle(cell, 12);
    for (int i = 0; i < STARS; i++)
    {
        s.clue->star[i][0] = 38 + cell[i] % 4 * 60 + rng_range(s.rng, -14, 14);
        s.clue->star[i][1] = 44 + cell[i] / 4 * 46 + rng_range(s.rng, -9, 9);
        order[i] = i;
    }
    shuffle(order, STARS);
    // Egy hat élű alakzat hét csillagon: mindegyik új csillag egy korábbihoz kapcsolódik.
    for (int k = 0; k < LINKS; k++)
    {
        s.clue->link[k][0] = order[rng_range(s.rng, k > 1 ? k - 2 : 0, k)];
        s.clue->link[k][1] = order[k + 1];
    }
}

static int star_under(int x, int y)
{
    for (int i = 0; i < STARS; i++)
        if (within(x, y, s.clue->star[i][0], s.clue->star[i][1], 14))
            return i;
    return -1;
}

static int play_stars(const Input *in, bool press)
{
    s.hint = "Kösd össze a csillagokat, ahogy fent látod!";
    if (press)
        s.held = star_under(in->touch_x, in->touch_y);
    if (in->touching)
    {
        s.pen_x = in->touch_x;
        s.pen_y = in->touch_y;
        return STORY_NOTHING;
    }
    int a = s.held, b = star_under(s.pen_x, s.pen_y);
    s.held = -1;
    if (a < 0 || b < 0 || a == b)
        return STORY_NOTHING;
    for (int k = 0; k < LINKS; k++)
    {
        const uint8_t *l = s.clue->link[k];
        if ((l[0] == a && l[1] == b) || (l[0] == b && l[1] == a))
        {
            if (s.clue->linked >> k & 1)
                return STORY_NOTHING;
            s.clue->linked |= 1 << k;
            return s.clue->linked == (1 << LINKS) - 1 ? STORY_WON : STORY_GOOD;
        }
    }
    return wrong();
}

static void draw_stars(int frame)
{
    ui_fill(0, TOP - 3, UI_WIDTH, BOTTOM - TOP + 3, INKS(S_NIGHT));
    for (int k = 0; k < 40; k++) // Apró por a háttérben
        ui_fill(k * 97 % 256, TOP + k * 53 % (BOTTOM - TOP), 1, 1, INKS(S_METAL));
    for (int k = 0; k < LINKS; k++)
        if (s.clue->linked >> k & 1)
        {
            const uint8_t *a = s.clue->star[s.clue->link[k][0]], *b = s.clue->star[s.clue->link[k][1]];
            bar(a[0], a[1], b[0], b[1], 1, INKS(S_YELLOW));
        }
    if (s.held >= 0)
        bar(s.clue->star[s.held][0], s.clue->star[s.held][1], s.pen_x, fx_clamp(s.pen_y, TOP, BOTTOM - 2), 1, INKS(S_STEAM));
    for (int i = 0; i < STARS; i++)
    {
        int x = s.clue->star[i][0], y = s.clue->star[i][1], r = 6 + ((frame >> 3) + i * 3) % 7 / 5;
        ui_fill(x - r, y - 1, 2 * r + 1, 3, INKS(S_ICE));
        ui_fill(x - 1, y - r, 3, 2 * r + 1, INKS(S_ICE));
        disc(x, y, 4, INKS(i == s.held ? S_YELLOW : S_WHITE));
    }
}

// --- SIGN ----------------------------------------------------------------------

static void new_loop(void)
{
    // Hullám és hurok egymás után: minden aláírás más, de mindig egy vonás.
    int a = rng_range(s.rng, 0, 32767), high = rng_range(s.rng, 18, 26), turns = rng_range(s.rng, 2, 3);
    for (int i = 0; i < LOOPS; i++)
    {
        int b = (a + i * turns * 32768 / LOOPS) & 32767;
        s.loop[i] = (Point){ 30 + i * 5 + (cosLerp(b) * 13 >> 12), 92 + (sinLerp(b) * high >> 12) };
    }
    s.next = 0;
    s.clue->step = s.round;
}

static int play_sign(const Input *in, bool press)
{
    s.hint = "Írd át egy vonással a nyíltól a pontig!";
    if (press)
    {
        s.down = within(in->touch_x, in->touch_y, s.loop[0].x, s.loop[0].y, 14);
        s.next = 0;
        s.pen_x = in->touch_x;
        s.pen_y = in->touch_y;
    }
    if (!s.down)
        return STORY_NOTHING;
    if (!in->touching)
    {
        s.down = false;
        bool begun = s.next > 2;
        s.next = 0;
        return begun ? wrong() : STORY_NOTHING; // Kétvonásos: látszik, hogy hamis
    }
    s.pen_x = in->touch_x;
    s.pen_y = in->touch_y;
    while (s.next < LOOPS && within(s.pen_x, s.pen_y, s.loop[s.next].x, s.loop[s.next].y, 10))
        s.next++;
    if (s.next < LOOPS)
    {
        if (within(s.pen_x, s.pen_y, s.loop[s.next].x, s.loop[s.next].y, 32 - s.hard))
            return STORY_NOTHING;
        s.down = false;
        s.next = 0;
        return wrong();
    }
    s.down = false;
    if (++s.round == 3)
        return STORY_WON;
    new_loop();
    return STORY_GOOD;
}

static void draw_sign(void)
{
    static const char *const papers[3] = { "Beléptető a libákhoz", "Másolat a másolatról", "Nyilatkozat, hogy ez igazi" };
    wood(TOP - 3, BOTTOM - TOP + 3);
    ui_fill(8, TOP + 2, 240, BOTTOM - TOP - 6, INKS(S_CREAM));
    ui_text_center(128, TOP + 7, papers[s.round < 3 ? s.round : 2], INKS(S_DARK), false);
    ui_fill(24, 132, 208, 1, INKS(S_DARK));
    for (int i = 0; i + 1 < LOOPS; i++)
    {
        bool done = i + 1 < s.next;
        bar(s.loop[i].x, s.loop[i].y, s.loop[i + 1].x, s.loop[i + 1].y, done ? 2 : 1, INKS(done ? S_BLUE : S_METAL));
    }
    disc(s.loop[0].x, s.loop[0].y, 6, INKS(S_GREEN));
    ui_text_center(s.loop[0].x, s.loop[0].y - 6, ">", INKS(S_WHITE), false);
    disc(s.loop[LOOPS - 1].x, s.loop[LOOPS - 1].y, 4, INKS(S_RED));
    if (s.down)
        disc(s.pen_x, fx_clamp(s.pen_y, TOP, BOTTOM), 3, INKS(S_BLUE));
    icon(PIC_CUP, 226, 146, 2, INKS(S_WOOD)); // Vazul teája itt felejtve
}

// --- Közös ---------------------------------------------------------------------

void story_game_open(QuestClue *clue, Rng *rng, int hard)
{
    memset(&s, 0, sizeof(s));
    s.clue = clue;
    s.rng = rng;
    s.hard = hard;
    s.held = -1;
    switch (clue->game)
    {
        case TASK_PUZZLE:  open_puzzle(); break;
        case TASK_LAMP:    open_lamp(); break;
        case TASK_FACE:    open_face(); break;
        case TASK_DRUM:    open_drum(); break;
        case TASK_TUNE:    open_tune(); break;
        case TASK_PIPES:   open_pipes(); break;
        case TASK_BALANCE: s.wait = 60; break;
        case TASK_MIX:     open_mix(); break;
        case TASK_CRACK:   open_crack(); break;
        case TASK_RUNE:    new_rune(); break;
        case TASK_STARS:   open_stars(); break;
        default:           new_loop(); break;
    }
}

int story_game_update(const Input *in, bool press)
{
    switch (s.clue->game)
    {
        case TASK_PUZZLE:  return play_puzzle(in, press);
        case TASK_LAMP:    return play_lamp(in, press);
        case TASK_FACE:    return play_face(in, press);
        case TASK_DRUM:    return play_drum(in, press);
        case TASK_TUNE:    return play_tune(in, press);
        case TASK_PIPES:   return play_pipes(in, press);
        case TASK_BALANCE: return play_balance(in, press);
        case TASK_MIX:     return play_mix(in, press);
        case TASK_CRACK:   return play_crack(in, press);
        case TASK_RUNE:    return play_rune(in, press);
        case TASK_STARS:   return play_stars(in, press);
        default:           return play_sign(in, press);
    }
}

void story_game_draw(int frame)
{
    switch (s.clue->game)
    {
        case TASK_PUZZLE:  draw_puzzle(); break;
        case TASK_LAMP:    draw_lamp(frame); break;
        case TASK_FACE:    draw_face(); break;
        case TASK_DRUM:    draw_drum(); break;
        case TASK_TUNE:    draw_tune(frame); break;
        case TASK_PIPES:   draw_pipes(frame); break;
        case TASK_BALANCE: draw_balance(frame); break;
        case TASK_MIX:     draw_mix(frame); break;
        case TASK_CRACK:   draw_crack(); break;
        case TASK_RUNE:    draw_rune(frame); break;
        case TASK_STARS:   draw_stars(frame); break;
        default:           draw_sign(); break;
    }
}
