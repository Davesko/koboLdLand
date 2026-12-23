#include "craft_game.h"

#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "craft.h"
#include "fx.h"
#include "menu_style.h"

#define VIEW_H 156
#define MAX_PARTS 16

typedef struct { int16_t x, y; uint8_t state; } Part; // state: játékonként más

static struct
{
    uint8_t prof, hard, count, next;
    bool running;
    int frame, limit;
    int points, faults;
    int flash;       // Az utolsó mozdulat visszajelzése, fogy
    bool good;
    int pen_x, pen_y;
    bool down;
    int heat, angle; // Üst, forgó fény
    int start;       // Nézni kell eddig
    Part part[MAX_PARTS];
    Rng rng;
} g;

static int near2(int x, int y, int a, int b) { return (x - a) * (x - a) + (y - b) * (y - b); }

static int turn(int from, int to) // Szögkülönbség, -16384..16383
{
    return ((to - from + 16384) & 32767) - 16384;
}

static void react(bool good)
{
    g.good = good;
    g.flash = 12;
}

// --- Pályák ------------------------------------------------------------------

static const int8_t runes[][6][2] = { // Fél képpontban a közepétől, 99: vége
    { { -40, 90 }, { -40, -90 }, { 45, -45 }, { -40, 0 }, { 99, 0 } },
    { { -60, 90 }, { 0, -90 }, { 60, 90 }, { 99, 0 } },
    { { -50, -90 }, { 50, -30 }, { -50, 30 }, { 50, 90 }, { 99, 0 } },
    { { 0, 90 }, { 0, -90 }, { 60, -40 }, { 99, 0 } },
    { { -60, -70 }, { 60, 70 }, { 60, -70 }, { -60, 70 }, { 99, 0 } },
};
#define RUNE_COUNT (int)(sizeof(runes) / sizeof(runes[0]))
#define DOTS 44
static struct { int16_t x, y; bool cut; } dots[DOTS];
static int dot_count;

static void lay_rune(const int8_t shape[][2])
{
    int legs = 0, total = 0, walked = 0;
    while (legs < 5 && shape[legs + 1][0] != 99)
    {
        total += fx_length(shape[legs + 1][0] - shape[legs][0], shape[legs + 1][1] - shape[legs][1]);
        legs++;
    }
    dot_count = 0;
    for (int k = 0; k < legs; k++)
    {
        int dx = shape[k + 1][0] - shape[k][0], dy = shape[k + 1][1] - shape[k][1], length = fx_length(dx, dy);
        while (dot_count < DOTS && dot_count * total / (DOTS - 1) <= walked + length)
        {
            int at = dot_count * total / (DOTS - 1) - walked;
            dots[dot_count].x = 128 + (shape[k][0] + dx * at / length) / 2;
            dots[dot_count].y = 88 + (shape[k][1] + dy * at / length) / 2;
            dots[dot_count].cut = false;
            dot_count++;
        }
        walked += length;
    }
}

void craft_game_start(int prof, uint32_t seed, int hard)
{
    memset(&g, 0, sizeof(g));
    rng_init(&g.rng, seed);
    g.prof = prof;
    g.hard = hard;
    g.running = true;
    switch (prof)
    {
        case PROF_ALCHEMIST:
            g.limit = 420;
            break;
        case PROF_SMITH: // x: mikor kell ütni, y: hol
        {
            int at = 60;
            g.count = 6 + hard / 2;
            for (int k = 0; k < g.count; k++)
            {
                g.part[k] = (Part){ at, rng_range(&g.rng, 60, 196), 0 };
                at += rng_range(&g.rng, 34 - hard * 3, 58 - hard * 5);
            }
            g.limit = at;
            break;
        }
        case PROF_TAILOR:
            g.count = 10 + hard;
            for (int k = 0; k < g.count; k++)
                g.part[k] = (Part){ 24 + k * 208 / (g.count - 1),
                                    (k & 1 ? 112 : 64) + rng_range(&g.rng, -12, 12), 0 };
            g.limit = 480;
            break;
        case PROF_RUNECARVER:
            lay_rune(runes[rng_range(&g.rng, 0, RUNE_COUNT - 1)]);
            g.limit = 540 - hard * 40;
            break;
        case PROF_JEWELER: // x: a csiszolandó lap szöge
            g.count = 6;
            for (int k = 0; k < g.count; k++)
                g.part[k].x = 32768 * k / g.count + rng_range(&g.rng, -1500, 1500);
            g.limit = 420;
            break;
        case PROF_COOK: // x: hova esik, y: mikor indul, state: 1 jó, 2 rossz
            g.count = 12;
            for (int k = 0; k < g.count; k++)
                g.part[k] = (Part){ rng_range(&g.rng, 24, 232), 20 + k * (34 - hard * 3),
                                    k % 4 == 3 || (hard > 1 && k % 6 == 4) ? 2 : 1 };
            g.limit = g.part[g.count - 1].y + 90;
            g.pen_x = 128;
            break;
        default: // state: melyik kapcsoló
            g.count = 4 + (hard + 1) / 2;
            for (int k = 0; k < g.count; k++)
                g.part[k].state = rng_range(&g.rng, 0, 3);
            g.start = 20 + g.count * 26;
            g.limit = g.start + 300;
            break;
    }
}

void craft_game_stop(void) { g.running = false; }
bool craft_game_running(void) { return g.running; }

// --- Szabályok ---------------------------------------------------------------

static int band_middle(void) { return 520 + sinLerp(g.frame * (90 + g.hard * 25) & 32767) / 28; }

// Körözni kell: gyorsabban forróbb. A jelölőt a zöld sávban kell tartani.
static int stir(bool touching, int x, int y)
{
    if (touching && g.down)
    {
        int step = turn(g.angle, fx_heading(x - 128, y - 92));
        g.heat += (step < 0 ? -step : step) / 40;
    }
    if (touching)
        g.angle = fx_heading(x - 128, y - 92);
    g.heat -= g.heat / 32;
    if (g.heat > 1000)
        g.heat = 1000;
    int off = g.heat - band_middle();
    g.good = off > -150 && off < 150;
    if (g.frame > 90 && g.good)
        g.points++;
    return g.frame < g.limit ? -1 : g.points * 112 / (g.limit - 90);
}

// Akkor kell ütni, amikor a gyűrű a vasra szűkül.
static int hammer(bool pressed)
{
    if (pressed)
    {
        int best = -1, off = 19;
        for (int k = 0; k < g.count; k++)
        {
            int d = g.frame - g.part[k].x;
            d = d < 0 ? -d : d;
            if (!g.part[k].state && d < off)
            {
                off = d;
                best = k;
            }
        }
        if (best < 0)
            g.faults++;
        else
        {
            g.part[best].state = 1;
            g.points += off <= 4 ? 100 : off <= 8 ? 75 : off <= 13 ? 40 : 10;
        }
        react(best >= 0 && off <= 8);
    }
    return g.frame < g.limit ? -1 : g.points / g.count - g.faults * 8;
}

// Öltésről öltésre húzni, a cérna felemeléskor elszakad.
static int sew(bool touching, int x, int y)
{
    if (touching && near2(x, y, g.part[g.next].x, g.part[g.next].y) < 13 * 13)
    {
        g.part[g.next++].state = 1;
        react(true);
    }
    else if (!touching && g.down && g.next)
    {
        g.faults++;
        react(false);
    }
    int par = 250 - g.hard * 10;
    if (g.next == g.count)
        return 100 - (g.frame > par ? (g.frame - par) / 4 : 0) - g.faults * 7;
    return g.frame < g.limit ? -1 : g.next * 60 / g.count;
}

static int carve(bool touching, int x, int y)
{
    int left = 0, best = 99 * 99;
    for (int k = 0; k < dot_count; k++)
    {
        int d = near2(x, y, dots[k].x, dots[k].y);
        if (touching && d < 8 * 8)
            dots[k].cut = true;
        best = d < best ? d : best;
        left += !dots[k].cut;
    }
    if (touching && best > 13 * 13)
    {
        g.faults++;
        react(false);
    }
    if (left && g.frame < g.limit)
        return -1;
    return (dot_count - left) * 100 / dot_count - g.faults;
}

// A körbejáró fénynél kell koppintani, amikor egy jelölt laphoz ér.
static int facet(bool pressed)
{
    g.angle = (g.angle + 210 + g.hard * 45) & 32767;
    if (pressed)
    {
        int best = -1, off = 1900;
        for (int k = 0; k < g.count; k++)
        {
            int d = turn(g.part[k].x & 32767, g.angle);
            d = d < 0 ? -d : d;
            if (!g.part[k].state && d < off)
            {
                off = d;
                best = k;
            }
        }
        if (best < 0)
            g.faults++;
        else
        {
            g.part[best].state = 1;
            g.next++;
            g.points += off < 800 ? 100 : off < 1300 ? 75 : 45;
        }
        react(best >= 0);
    }
    if (g.next < g.count && g.frame < g.limit)
        return -1;
    return g.points / g.count - g.faults * 10;
}

static int fall_y(const Part *p) { return 22 + (g.frame - p->y) * (6 + g.hard) / 5; }

static int catch(bool touching, int x)
{
    int wanted = 0;
    if (touching)
        g.pen_x = fx_clamp(x, 24, 232);
    for (int k = 0; k < g.count; k++)
    {
        Part *p = &g.part[k];
        wanted += p->state == 1 || p->state == 3 || p->state == 5;
        if (p->state > 2 || g.frame < p->y || fall_y(p) < 122)
            continue;
        bool in = p->x > g.pen_x - 24 && p->x < g.pen_x + 24, bad = p->state == 2;
        p->state = bad ? 4 : in ? 3 : 5;
        if (in && !bad)
            g.points++;
        if (in && bad)
            g.faults++;
        if (in || !bad)
            react(in && !bad);
    }
    return g.frame < g.limit ? -1 : g.points * 100 / wanted - g.faults * 16;
}

static int button_x(int k) { return 28 + (k & 1) * 104; }
static int button_y(int k) { return 34 + (k >> 1) * 58; }

static int repeat(bool pressed, int x, int y)
{
    if (g.frame < g.start)
        return -1;
    if (pressed)
        for (int k = 0; k < 4; k++)
        {
            if (x < button_x(k) || x >= button_x(k) + 96 || y < button_y(k) || y >= button_y(k) + 52)
                continue;
            g.angle = k;
            react(k == g.part[g.next].state);
            if (!g.good)
                return g.next * 70 / g.count;
            g.next++;
        }
    if (g.next == g.count)
    {
        int slow = g.frame - g.start - g.count * 40;
        return 100 - (slow > 0 ? slow / 5 : 0);
    }
    return g.frame < g.limit ? -1 : g.next * 60 / g.count;
}

int craft_game_update(bool touching, bool pressed, int x, int y)
{
    if (!g.running)
        return -1;
    int score;
    g.frame++;
    if (g.flash)
        g.flash--;
    switch (g.prof)
    {
        case PROF_ALCHEMIST:  score = stir(touching, x, y); break;
        case PROF_SMITH:      score = hammer(pressed); break;
        case PROF_TAILOR:     score = sew(touching, x, y); break;
        case PROF_RUNECARVER: score = carve(touching, x, y); break;
        case PROF_JEWELER:    score = facet(pressed); break;
        case PROF_COOK:       score = catch(touching, x); break;
        default:              score = repeat(pressed, x, y); break;
    }
    g.down = touching;
    if (touching && g.prof != PROF_COOK)
        g.pen_x = x, g.pen_y = y;
    bool over = score != -1 || g.frame > g.limit;
    if (!over)
        return -1;
    g.running = false;
    return fx_clamp(score, 0, 100);
}

// --- Rajz --------------------------------------------------------------------

static void dot(int cx, int cy, int r, int color)
{
    for (int y = -r; y <= r; y++)
    {
        if (cy + y < 0 || cy + y >= VIEW_H)
            continue;
        uint8_t *row = ui_row(cy + y);
        for (int x = -r; x <= r; x++)
            if (x * x + y * y <= r * r + r / 2 && cx + x >= 0 && cx + x < UI_WIDTH)
                row[cx + x] = color;
    }
}

static void circle(int cx, int cy, int r, int width, int color)
{
    for (int y = -r; y <= r; y++)
    {
        if (cy + y < 0 || cy + y >= VIEW_H)
            continue;
        uint8_t *row = ui_row(cy + y);
        for (int x = -r; x <= r; x++)
        {
            int d = x * x + y * y;
            if (d <= r * r && d > (r - width) * (r - width) && cx + x >= 0 && cx + x < UI_WIDTH)
                row[cx + x] = color;
        }
    }
}

static void line(int x0, int y0, int x1, int y1, int r, int color)
{
    int n = fx_length(x1 - x0, y1 - y0) / (r + 1) + 1;
    for (int k = 0; k <= n; k++)
        dot(x0 + (x1 - x0) * k / n, y0 + (y1 - y0) * k / n, r, color);
}

#define SHADE(ramp, shade) UI_RAMP(RAMP_##ramp, shade)

static void draw_stir(void)
{
    dot(128, 92, 58, UI_INK);
    dot(128, 92, 55, SHADE(MAIL, 0));
    dot(128, 92, 49, g.good ? UI_RAMP(RAMP_RARITY + 1, 1) : UI_RAMP(g.heat > band_middle() ? RAMP_SKIN + 1 : RAMP_RARITY + 2, 1));
    circle(128, 92, 55, 2, SHADE(MAIL, 3));
    for (int k = 0; k < 9; k++) // Örvény és buborékok
    {
        int a = (g.angle + k * 3600) & 32767, r = 12 + k * 4;
        dot(128 + (sinLerp(a) * r >> 12), 92 + (cosLerp(a) * r >> 12), 1 + (k + g.frame / 6) % 3,
            g.good ? UI_RAMP(RAMP_RARITY + 1, 3) : UI_CREAM);
    }
    if (g.down)
        line(128, 92, g.pen_x, g.pen_y, 2, SHADE(WOOD, 3));
    // Hőmérő
    ui_fill(226, 28, 16, 116, UI_INK);
    ui_fill(228, 30, 12, 112, SHADE(GHOST, 2));
    int middle = 142 - band_middle() * 112 / 1000;
    ui_fill(228, middle - 17, 12, 34, UI_SMOKE_DARK);
    ui_outline(228, middle - 17, 12, 34, UI_SMOKE);
    int mark = 142 - g.heat * 112 / 1000;
    ui_fill(222, fx_clamp(mark - 1, 30, 139), 24, 3, g.good ? UI_WHITE : ROSE);
}

static void draw_hammer(void)
{
    // Üllő és az izzó vas
    ui_fill(40, 104, 176, 14, SHADE(MAIL, 2));
    ui_fill(40, 104, 176, 2, SHADE(MAIL, 3));
    ui_fill(74, 118, 108, 12, SHADE(MAIL, 1));
    ui_fill(54, 130, 148, 14, SHADE(MAIL, 0));
    ui_fill(50, 88, 156, 16, UI_RAMP(RAMP_RARITY + 4, 1));
    ui_fill(50, 90, 156, 10, UI_RAMP(RAMP_RARITY + 4, 2));
    ui_fill(50, 91, 156, 3, UI_RAMP(RAMP_RARITY + 4, 3));
    for (int k = g.count - 1; k >= 0; k--)
    {
        int left = g.part[k].x - g.frame;
        if (g.part[k].state || left > 60 || left < -13)
            continue;
        bool now = left <= 8 && left >= -8;
        circle(g.part[k].y, 95, 10, 3, now ? UI_WHITE : UI_INK);
        circle(g.part[k].y, 95, 10 + (left > 0 ? left * 2 / 3 : 0), 2, now ? MINT : GOLD);
    }
    if (g.flash) // Szikrák
        for (int k = 0; k < 10; k++)
        {
            int a = k * 3277, r = (13 - g.flash) * 3 + 4;
            dot(g.pen_x + (sinLerp(a) * r >> 12), 94 + (cosLerp(a) * r >> 13), 1, g.good ? GOLD : MUTE);
        }
}

static void draw_sew(void)
{
    ui_fill(8, 40, 240, 98, SHADE(CLOTH, 1));
    ui_outline(8, 40, 240, 98, SHADE(CLOTH, 3));
    for (int x = 10; x < 246; x += 9)
        ui_fill(x, 88, 5, 1, SHADE(CLOTH, 0));
    for (int k = 1; k < g.next; k++)
        line(g.part[k - 1].x, g.part[k - 1].y, g.part[k].x, g.part[k].y, 1, UI_CREAM);
    if (g.next && g.next < g.count && g.down)
        line(g.part[g.next - 1].x, g.part[g.next - 1].y, g.pen_x, g.pen_y, 0, UI_CREAM);
    for (int k = g.count - 1; k >= 0; k--)
    {
        bool here = k == g.next;
        dot(g.part[k].x, g.part[k].y, here ? 6 + (g.frame >> 3 & 1) : 4, UI_INK);
        dot(g.part[k].x, g.part[k].y, here ? 4 : 2, here ? MINT : k < g.next ? UI_CREAM : GOLD);
    }
}

static void draw_carve(void)
{
    card(70, 26, 116, 126, SHADE(GHOST, 3));
    ui_fill(76, 32, 104, 114, SHADE(MAIL, 1));
    for (int k = 0; k < dot_count; k++)
        dot(dots[k].x, dots[k].y, 4, SHADE(MAIL, 0));
    for (int k = 0; k < dot_count; k++)
        if (dots[k].cut)
            dot(dots[k].x, dots[k].y, 3, UI_RAMP(RAMP_RARITY + 3, 2 + (g.frame / 8 + k) % 7 / 6));
    dot(dots[0].x, dots[0].y, 3, dots[0].cut ? UI_WHITE : MINT);
    if (g.down)
        dot(g.pen_x, g.pen_y, 2, g.flash && !g.good ? ROSE : UI_WHITE);
}

static void draw_facet(void)
{
    dot(128, 90, 60, UI_INK);
    circle(128, 90, 58, 2, SHADE(GOLD, 2));
    dot(128, 90, 36, UI_RAMP(RAMP_RARITY + 2, 1));
    dot(128, 90, 27, UI_RAMP(RAMP_RARITY + 2, 2));
    dot(120, 80, 9, UI_RAMP(RAMP_RARITY + 2, 3));
    int s = sinLerp(g.angle), c = cosLerp(g.angle);
    line(128 + (s * 30 >> 12), 90 + (c * 30 >> 12), 128 + (s * 55 >> 12), 90 + (c * 55 >> 12), 1, UI_WHITE);
    for (int k = 0; k < g.count; k++)
    {
        int a = g.part[k].x & 32767, x = 128 + (sinLerp(a) * 46 >> 12), y = 90 + (cosLerp(a) * 46 >> 12);
        int off = turn(a, g.angle);
        bool now = !g.part[k].state && off > -1300 && off < 1300;
        dot(x, y, 8, UI_INK);
        dot(x, y, now ? 7 : 6, g.part[k].state ? UI_CREAM : now ? MINT : GOLD);
    }
}

static void draw_catch(void)
{
    static const uint8_t good[] = { ICON_SHROOM, ICON_ROOT, ICON_HERB, ICON_LEG };
    static const uint8_t bad[] = { ICON_BOMB, ICON_TRAP };
    for (int k = 0; k < g.count; k++)
    {
        const Part *p = &g.part[k];
        int y = fall_y(p);
        if (p->state > 2 || g.frame < p->y || y > 130)
            continue;
        int icon = p->state == 2 ? bad[k & 1] : good[k & 3];
        if (p->state == 2)
            circle(p->x, y, 13, 2, ROSE);
        ui_sprite_double(icon % 16 * 16, SHEET_CRAFT + icon / 16 * 16, 16, 16, p->x - 16, y - 16,
                         p->state == 2 ? RAMP_MAIL : RAMP_SKIN + 1 + k % 3 * 2);
    }
    int x = g.pen_x;
    dot(x, 134, 20, UI_INK);
    dot(x, 134, 18, SHADE(MAIL, 1));
    ui_fill(x - 24, 118, 48, 8, UI_INK);
    ui_fill(x - 22, 119, 44, 5, g.flash ? g.good ? MINT : ROSE : SHADE(MAIL, 3));
}

static void draw_repeat(void)
{
    static const uint8_t ramps[] = { RAMP_SKIN + 1, RAMP_RARITY + 2, RAMP_RARITY + 1, RAMP_GOLD };
    int lit = -1, t = g.frame - 20;
    if (g.frame < g.start)
        lit = t >= 0 && t % 26 < 18 && t / 26 < g.count ? g.part[t / 26].state : -1;
    else if (g.flash)
        lit = g.angle;
    for (int k = 0; k < 4; k++)
    {
        int x = button_x(k), y = button_y(k);
        card(x, y, 96, 52, UI_RAMP(ramps[k], k == lit ? 3 : 1));
        dot(x + 48, y + 26, 13, UI_INK);
        dot(x + 48, y + 26, 11, UI_RAMP(ramps[k], k == lit ? 2 : 0));
    }
    for (int k = 0; k < g.count; k++)
        dot(128 + (k * 2 - g.count + 1) * 6, 150, 3, k < g.next ? MINT : UI_INK);
}

void craft_game_draw(void)
{
    static const char *help[PROF_COUNT] = { "", "Kavard! A jelölő maradjon a zöldben", "Üss, amikor összeér a gyűrű!",
        "Húzd a tűt öltésről öltésre!", "Véssed végig a jelet!", "Koppints, ha a fény a laphoz ér!",
        "Kapd el a hozzávalót, a vasat ne!", "" };
    wood(0, VIEW_H);
    const char *text = g.prof == PROF_TINKER ? g.frame < g.start ? "Figyeld a sorrendet..." : "Most te!" : help[g.prof];
    label(8, 6, GOLD, text);
    switch (g.prof)
    {
        case PROF_ALCHEMIST:  draw_stir(); break;
        case PROF_SMITH:      draw_hammer(); break;
        case PROF_TAILOR:     draw_sew(); break;
        case PROF_RUNECARVER: draw_carve(); break;
        case PROF_JEWELER:    draw_facet(); break;
        case PROF_COOK:       draw_catch(); break;
        default:              draw_repeat(); break;
    }
    ui_fill(4, 19, 248, 5, UI_INK);
    int left = g.limit > g.frame ? 246 * (g.limit - g.frame) / g.limit : 0;
    ui_fill(5, 20, left, 3, left < 60 ? ROSE : MINT);
}
