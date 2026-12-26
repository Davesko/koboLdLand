#include "paint_ui.h"

#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bag.h"
#include "gear.h"
#include "gfx.h"
#include "menu_style.h"
#include "paint.h"
#include "sfx.h"
#include "world.h"

#define ZOOM      8
#define CANVAS_X  4
#define CANVAS_Y  25
#define CANVAS    (PAINT_SIDE * ZOOM)
#define FACE_X    137
#define FACE_W    53
#define FACE_H    25
#define POT_X   193
#define POT_W   20
#define POT_H   25
#define STATUS_Y  154
#define TOOL_Y    168
#define TOOL_W    36
#define UNDO      8
#define REST      150 // Ennyi tétlen képkocka után forogni kezd

enum { BRUSH, FILL, ERASER, MIRROR, SIZE, BACK, WIPE, TOOLS };

static bool shown, all, touched; // all: mindent újra kell rajzolni, touched: csak a rajzot
static int place, face, color, tool, size, idle;
static bool mirror, drawing;
static int last_x, last_y;
static uint8_t before[PAINT_BYTES], now[PAINT_BYTES], past[UNDO][PAINT_BYTES];
static int steps, newest;
static const char *notice;
static const char full[] = "Betelt: 12 festett holmid lehet.";
static int16_t view;

static int paint_ink(int c) { return UI_RAMP(RAMP_FREE, c); }

static Item *item_at(Hero *hero, int p) { return &hero->equipment[paint_slot(p)]; }

static bool paintable(const Hero *hero, int p)
{
    const Item *item = &hero->equipment[paint_slot(p)];
    return item->base_id && paint_place(item) == p;
}

static void take_up(const Hero *hero, int p)
{
    const uint8_t *art = paint_art(&hero->equipment[paint_slot(p)]);
    place = p;
    face = 0;
    steps = 0;
    drawing = false;
    if (art)
        memcpy(before, art, PAINT_BYTES);
    else
        memset(before, 0, PAINT_BYTES);
    memcpy(now, before, PAINT_BYTES);
    // Ne a kész rajznál derüljön ki, hogy nincs hova tenni.
    notice = !art && !paint_free(hero->equipment, hero->bag, hero->bag_size) ? full : NULL;
    all = true;
}

bool paint_ui_open(const Hero *hero)
{
    static const uint8_t order[] = { PAINT_BODY, PAINT_HEAD, PAINT_LEGS, PAINT_HANDS, PAINT_SHIELD };
    for (unsigned i = 0; i < sizeof(order); i++)
        if (paintable(hero, order[i]))
        {
            take_up(hero, order[i]);
            shown = true;
            tool = BRUSH;
            size = idle = 0;
            view = hero->yaw + 16384;
            // Az első szín, amiből van is.
            for (color = 1; color < PAINT_COLORS - 1 && !paint_mine.stock[color]; color++) {}
            return true;
        }
    return false;
}

bool paint_ui_shown(void) { return shown; }
const uint8_t *paint_ui_art(int p) { return shown && p == place ? now : NULL; }

// Hamis, ha nincs több hely a festett tárgyaknak.
static bool commit(Hero *hero)
{
    if (!memcmp(before, now, PAINT_BYTES))
        return true;
    if (!paint_commit(item_at(hero, place), now, hero->equipment, hero->bag, hero->bag_size))
    {
        notice = paint_art(item_at(hero, place)) || paint_free(hero->equipment, hero->bag, hero->bag_size)
                 ? "Nincs rá elég festéked." : full;
        all = true;
        return false;
    }
    memcpy(before, now, PAINT_BYTES);
    return true;
}

void paint_ui_close(Hero *hero, bool keep)
{
    if (keep && !commit(hero))
        return;
    shown = false;
}

// Ami semmit sem változtatott, az nem lépés: a Vissza ne tűnjön hatástalannak.
static void forget(void)
{
    while (steps && !memcmp(past[newest], now, PAINT_BYTES))
    {
        newest = (newest + UNDO - 1) % UNDO;
        steps--;
    }
}

static void remember(void)
{
    forget();
    newest = (newest + 1) % UNDO;
    memcpy(past[newest], now, PAINT_BYTES);
    if (steps < UNDO)
        steps++;
}

static void undo(void)
{
    forget();
    if (!steps)
        return;
    memcpy(now, past[newest], PAINT_BYTES);
    newest = (newest + UNDO - 1) % UNDO;
    steps--;
    touched = true;
}

static void dot(int x, int y)
{
    int c = tool == ERASER ? 0 : color;
    if (x < 0 || y < 0 || x >= PAINT_SIDE || y >= PAINT_SIDE || paint_get(now, face, x, y) == c)
        return;
    // Ami már eleve ilyen színű volt, az nem kerül semmibe.
    if (paint_get(before, face, x, y) != c && !paint_enough(before, now, c))
    {
        notice = "Elfogyott ez a festék.";
        touched = true; // A felirat húzás közben is kikerüljön
        return;
    }
    paint_put(now, face, x, y, c);
    touched = true;
}

static void stamp(int x, int y)
{
    int from = -(size / 2);
    for (int v = 0; v <= size; v++)
        for (int u = 0; u <= size; u++)
        {
            dot(x + from + u, y + from + v);
            if (mirror)
                dot(PAINT_SIDE - 1 - (x + from + u), y + from + v);
        }
}

// Gyors húzásnál a két mérés közti képpontok is kellenek.
static void stroke(int x, int y)
{
    int dx = x - last_x, dy = y - last_y;
    int count = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    for (int i = 1; i <= count; i++)
        stamp(last_x + (dx * i + (dx < 0 ? -count : count) / 2) / count,
              last_y + (dy * i + (dy < 0 ? -count : count) / 2) / count);
    last_x = x;
    last_y = y;
}

static void draw_on_canvas(int x, int y, bool first)
{
    // A vászonról kihúzott toll nem fest a szélére: a kinti pontokat a dot() elengedi.
    x = (x - CANVAS_X + ZOOM * PAINT_SIDE) / ZOOM - PAINT_SIDE;
    y = (y - CANVAS_Y + ZOOM * PAINT_SIDE) / ZOOM - PAINT_SIDE;
    idle = 0;
    if (first)
    {
        remember();
        notice = NULL;
        all = true;
        if (tool == FILL)
        {
            paint_fill(before, now, face, x, y, color);
            if (mirror)
                paint_fill(before, now, face, PAINT_SIDE - 1 - x, y, color);
            if (paint_get(now, face, x, y) != color)
                notice = "Elfogyott ez a festék.";
            touched = true;
            return;
        }
        drawing = true;
        last_x = x;
        last_y = y;
        stamp(x, y);
    }
    else if (drawing && (x != last_x || y != last_y))
        stroke(x, y);
}

static void use_tool(int pressed)
{
    all = true;
    switch (pressed)
    {
        case MIRROR: mirror = !mirror; break;
        case SIZE:   size = (size + 1) % 3; break;
        case BACK:   undo(); break;
        case WIPE:
            remember();
            memset(now + face * PAINT_FACE, 0, PAINT_FACE);
            break;
        default:     tool = pressed; break;
    }
}

static void pick_color(int c)
{
    color = c;
    if (tool == ERASER)
        tool = BRUSH;
}

static void touch(Hero *hero, int x, int y)
{
    notice = NULL;
    if (x >= CANVAS_X && x < CANVAS_X + CANVAS && y >= CANVAS_Y && y < CANVAS_Y + CANVAS)
    {
        draw_on_canvas(x, y, true);
        return;
    }
    all = true;
    if (y < 21)
    {
        if (x >= 208)
            paint_ui_close(hero, false);
        else if (x >= 158)
            paint_ui_close(hero, true);
        else if (x < PAINT_PLACES * 22 + 2 && (x - 2) / 22 != place && paintable(hero, (x - 2) / 22) && commit(hero))
            take_up(hero, (x - 2) / 22);
    }
    else if (y >= TOOL_Y)
        use_tool(fx_clamp((x - 2) / TOOL_W, 0, TOOLS - 1));
    else if (x >= FACE_X && x < FACE_X + FACE_W && y >= CANVAS_Y && y < CANVAS_Y + FACE_H * PAINT_FACES)
    {
        // A pajzsnak csak két oldala van.
        int next = (y - CANVAS_Y) / FACE_H;
        if (place != PAINT_SHIELD || next < 2)
            face = next;
        idle = 0;
    }
    else if (x >= POT_X && y >= CANVAS_Y && y < CANVAS_Y + POT_H * 5)
        pick_color((y - CANVAS_Y) / POT_H * 3 + fx_clamp((x - POT_X) / POT_W, 0, 2) + 1);
}

// Erről az oldalról látszik jól, amit fest.
// A szögeket a CSAK_NEZET=1 előnézet mérte ki: onnan látszik a legtöbb a rajzból.
static int side_view(void)
{
    static const int16_t views[PAINT_PLACES][PAINT_FACES] = {
        [PAINT_HEAD] = { 0, 16384, -8192, 8192, -5000 },
        [PAINT_BODY] = { 0, 16384, -9000, 9000, -5000 },
        [PAINT_HANDS] = { 0, 16384, 8192, 0, -5000 },   // A bal kar külseje
        [PAINT_LEGS] = { 0, 16384, 10240, -2048, 2048 }, // A bal láb külseje, a kar mögül
        [PAINT_SHIELD] = { 6144, 16384 },
    };
    return views[place][face];
}

void paint_ui_update(Hero *hero, const Input *input)
{
    if (!paintable(hero, place))
    {
        shown = false;
        return;
    }
    unsigned k = input->pressed;
    idle++;
    if (k & KEY_TOUCH)
        touch(hero, input->touch_x, input->touch_y);
    else if (input->touching && drawing)
        draw_on_canvas(input->touch_x, input->touch_y, false);
    if (!input->touching)
        drawing = false;
    if (!shown)
        return;

    int faces = place == PAINT_SHIELD ? 2 : PAINT_FACES;
    int d = !!(k & KEY_DOWN) - !!(k & KEY_UP), c = !!(k & KEY_RIGHT) - !!(k & KEY_LEFT);
    if (d)
    {
        face = (face + faces + d) % faces;
        idle = 0;
    }
    if (c)
        pick_color((color - 1 + c + PAINT_COLORS - 1) % (PAINT_COLORS - 1) + 1);
    if (k & KEY_X)
        undo();
    if (k & KEY_Y)
        tool = tool == FILL ? BRUSH : FILL;
    if (k)
        all = true;

    int turn = !!(input->held & KEY_L) - !!(input->held & KEY_R);
    if (turn)
    {
        view += turn * 330;
        idle = REST;
    }
    else if (idle > 3 * REST)
        view += 90;
    else if (idle < REST)
        view += fx_turn(view, hero->yaw + 16384 + side_view()) / 8;
    if (k & KEY_B)
        paint_ui_close(hero, false);
    else if (k & (KEY_A | KEY_START))
        paint_ui_close(hero, true);
}

void paint_ui_camera(const Hero *hero, Camera *camera)
{
    int32_t s = sinLerp(view), c = cosLerp(view);
    int32_t back = world_clear_view(hero->x, hero->z, -s, -c, FX(2.1));
    if (back < FX(1.1))
        back = FX(1.1);
    bool above = place == PAINT_HEAD && face == FACE_EXTRA;
    camera->yaw = view;
    camera->shift = 0;
    camera->x = hero->x - fx_mul(s, back);
    camera->z = hero->z - fx_mul(c, back);
    camera->y = hero->y + (above ? FX(2.3) : FX(1.1));
}

// --- Rajz ------------------------------------------------------------------

// A festetlen képpont a tárgy anyaga, sakktáblás árnyalatban.
static int pixel(int f, int x, int y)
{
    int c = paint_get(now, f, x, y);
    return c ? paint_ink(c) : UI_FREE + ((x ^ y) & 1);
}

static void draw_canvas(void)
{
    for (int y = 0; y < PAINT_SIDE; y++)
        for (int x = 0; x < PAINT_SIDE; x++)
            ui_fill(CANVAS_X + x * ZOOM, CANVAS_Y + y * ZOOM, ZOOM, ZOOM, pixel(face, x, y));
    if (mirror)
        ui_fill(CANVAS_X + CANVAS / 2, CANVAS_Y, 1, CANVAS, GOLD);
}

static void draw_face(int f)
{
    int y = CANVAS_Y + f * FACE_H;
    if (place == PAINT_SHIELD && f > 1)
        return;
    ui_fill(FACE_X, y, FACE_W, FACE_H - 1, f == face ? DEEP : INK);
    ui_outline(FACE_X, y, FACE_W, FACE_H - 1, f == face ? GOLD : UI_INK);
    for (int v = 0; v < PAINT_SIDE; v++)
    {
        uint8_t *row = ui_row(y + 4 + v) + FACE_X + 3;
        for (int u = 0; u < PAINT_SIDE; u++)
            row[u] = pixel(f, u, v);
    }
    label(FACE_X + 21, y + 9, f == face ? MINT : PAPER, paint_face_name(place, f));
}

static void draw_paints(void)
{
    char text[16];
    uint16_t cost[PAINT_COLORS];
    paint_cost(before, now, cost);
    for (int i = 1; i < PAINT_COLORS; i++)
    {
        int x = POT_X + (i - 1) % 3 * POT_W, y = CANVAS_Y + (i - 1) / 3 * POT_H;
        int left = paint_mine.stock[i] - cost[i];
        ui_fill(x, y, POT_W - 1, POT_H - 1, i == color ? DEEP : INK);
        ui_outline(x, y, POT_W - 1, POT_H - 1, i == color ? UI_WHITE : UI_INK);
        ui_fill(x + 2, y + 2, POT_W - 5, 9, paint_ink(i));
        // Négy számjegy nem fér ki.
        snprintf(text, sizeof(text), left > 999 ? "%dK" : "%d", left > 999 ? left / 1000 : left);
        ui_text_center(x + POT_W / 2, y + 12, text, left ? PAPER : ROSE, false);
    }
    wood(STATUS_Y - 2, 14);
    if (notice)
        label(6, STATUS_Y + 1, ROSE, notice);
    else
    {
        char status[64];
        snprintf(status, sizeof(status), "%s: még %d képpont", paint_defs[color].name,
                 paint_mine.stock[color] - cost[color]);
        label(6, STATUS_Y + 1, PAPER, status);
    }
}

static void draw_rest(const Hero *hero)
{
    static const char *const names[TOOLS] = { "Ecset", "Önt", "Kapar", "Tükör", NULL, "Vissza", "Tiszta" };
    static const char *const sizes[] = { "1x1", "2x2", "3x3" };
    Gear g = gear_of(&hero->equipment[paint_slot(place)]);
    for (int i = 1; i < PAINT_COLORS; i++)
        ui_color(paint_ink(i), paint_defs[i].color);
    ui_color(UI_FREE, g.main);
    ui_color(UI_FREE + 1, gear_mix(g.main, 0, 4));

    wood(0, UI_HEIGHT);
    for (int p = 0; p < PAINT_PLACES; p++)
    {
        int x = 2 + p * 22;
        ui_fill(x, 1, 20, 20, p == place ? DEEP : INK);
        ui_outline(x, 1, 20, 20, p == place ? GOLD : UI_INK);
        if (paintable(hero, p))
            bag_icon_small(&hero->equipment[paint_slot(p)], x + 2, 3);
    }
    card(158, 1, 47, 20, GOLD);
    ui_text_center(181, 5, "A Kész", NIGHT, false);
    card(208, 1, 46, 20, INK);
    ui_text_center(231, 5, "B Mégse", PAPER, false);
    ui_outline(CANVAS_X - 1, CANVAS_Y - 1, CANVAS + 2, CANVAS + 2, UI_INK);
    for (int f = 0; f < PAINT_FACES; f++)
        draw_face(f);
    for (int i = 0; i < TOOLS; i++)
    {
        int x = 2 + i * TOOL_W;
        bool on = i == tool || (i == MIRROR && mirror);
        card(x, TOOL_Y, TOOL_W - 1, 22, on ? DEEP : INK);
        ui_text_center(x + TOOL_W / 2, TOOL_Y + 6, i == SIZE ? sizes[size] : names[i],
                       on ? MINT : i == BACK && !steps ? MUTE : PAPER, false);
    }
}

void paint_ui_draw(const Hero *hero)
{
    if (all)
        draw_rest(hero);
    if (all || touched)
    {
        draw_canvas();
        draw_face(face);
        draw_paints();
    }
    all = touched = false;
}
