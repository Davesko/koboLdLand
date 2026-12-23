#include "arena_creator.h"

#include <nds.h>
#include <stdio.h>

#include "menu_style.h"

#define TABS      6
#define TAB_Y     27
#define TAB_W     41
#define ROWS_Y    46
#define ROW_H     22
#define SWATCH_X  80
#define DYNAMIC   24 // Ennyi szabad színhely van a palettán

static const struct
{
    const char *name;
    uint8_t first, count; // LOOK_
} tabs[TABS] = {
    { "Bőr", LOOK_SKIN, 4 }, { "Haj", LOOK_HAIR, 3 }, { "Szem", LOOK_EYES, 5 },
    { "Orr", LOOK_NOSE, 3 }, { "Szarv", LOOK_EARS, 3 }, { "Dísz", LOOK_MARKS, 2 },
};

static int row, cls, weapon, page, tab;
static bool restyle;
static KoboldLook look;
static Rng rng;

bool creator_first(void) { return !page || restyle; }
bool creator_restyling(void) { return restyle; }
const KoboldLook *creator_look(void) { return &look; }
bool creator_close_up(void) { return page && tab; }

void creator_open(void)
{
    page = row = tab = 0;
    restyle = false;
    look = look_first();
}

void creator_restyle(const KoboldLook *from)
{
    creator_open();
    restyle = true;
    page = 1;
    look = *from;
}

PlayerPacket selection(void)
{
    int id = content_classes[cls].id;
    return (PlayerPacket){ .class_id = id, .weapon = arena_weapon(id, weapon) };
}

static void set_tab(int next)
{
    tab = (next + TABS) % TABS;
    row = 0;
}

static void step(int d)
{
    int option = tabs[tab].first + row, count = look_options[option].count;
    uint8_t *value = look_field(&look, option);
    *value = (*value + count + d) % count;
}

// Hányadik szín van az ujj alatt, vagy -1.
static int swatch_at(int option, int x, int y)
{
    const LookOption *o = &look_options[option];
    if (!o->colors || x < SWATCH_X)
        return -1;
    int per_row = (o->count + 1) / 2, wide = 168 / per_row;
    int at = (x - SWATCH_X) / wide + (y >= ROW_H / 2 ? per_row : 0);
    return (x - SWATCH_X) / wide < per_row && at < o->count ? at : -1;
}

static unsigned touch_look(int x, int y)
{
    if (y >= 163)
        return x < 74 ? KEY_B : x < 156 ? KEY_X : KEY_A;
    if (y >= TAB_Y && y < TAB_Y + 17 && x >= 5 && x < 5 + TABS * TAB_W)
        set_tab((x - 5) / TAB_W);
    int at = (y - ROWS_Y) / ROW_H;
    if (y < ROWS_Y || at >= tabs[tab].count)
        return 0;
    row = at;
    int option = tabs[tab].first + row;
    if (!look_options[option].colors)
        return x < 160 ? KEY_LEFT : KEY_RIGHT;
    int color = swatch_at(option, x, (y - ROWS_Y) % ROW_H);
    if (color >= 0)
        *look_field(&look, option) = color;
    return 0;
}

bool arena_creator_update(const Input *in)
{
    unsigned k = in->pressed;
    int x = in->touch_x, y = in->touch_y;
    rng_next(&rng); // A játékos üteme keveri
    if (k & KEY_TOUCH && page)
        k |= touch_look(x, y);
    else if (k & KEY_TOUCH)
    {
        if (y >= 163)
            k |= KEY_A;
        else if (y >= 28 && y < 118)
        {
            cls = (y - 28) / 30 * 2 + x / 128;
            weapon = 0;
        }
        else if (y >= 122 && y < 157)
            weapon = x / 128;
    }
    int d = !!(k & KEY_RIGHT) - !!(k & KEY_LEFT);
    if (!page)
    {
        int prior = cls;
        cls = (cls + 6 + 2 * !!(k & KEY_DOWN) - 2 * !!(k & KEY_UP) + d) % 6;
        if (prior != cls)
            weapon = 0;
        if (k & (KEY_L | KEY_R))
            weapon ^= 1;
        if (k & KEY_A)
            page = 1;
        return false;
    }
    if (d)
        step(d);
    // Az utolsó sor után a következő lap jön.
    if (k & KEY_DOWN && ++row >= tabs[tab].count)
        set_tab(tab + 1);
    if (k & KEY_UP && --row < 0)
    {
        set_tab(tab - 1);
        row = tabs[tab].count - 1;
    }
    if (k & KEY_Y)
        set_tab(tab + 1);
    if (k & KEY_X)
        look = look_random(&rng);
    if (k & KEY_B)
        page = 0;
    return k & KEY_A;
}

static void draw_classes(void)
{
    static const char *roles[] = { "Közelharc", "Távolsági", "Területi", "Gyógyító", "Méreg", "Védelem" };
    for (int i = 0; i < 6; i++)
    {
        int x = 7 + i % 2 * 123, y = 28 + i / 2 * 30;
        bool on = i == cls;
        card(x, y, 119, 27, on ? DEEP : INK);
        // Kicsinyített ikon az eredeti képességlapról.
        ui_skill_small(i * 4 + 1, x + 3, y + 2);
        label(x + 29, y + 4, on ? MINT : PAPER, class_name(content_classes[i].id));
        label(x + 29, y + 14, on ? PAPER : MUTE, roles[i]);
    }
    label(10, 122, MUTE, "Fegyver");
    label(213, 122, MUTE, "L / R");
    for (int i = 0; i < 2; i++)
    {
        int x = 7 + i * 123;
        card(x, 133, 119, 23, i == weapon ? DEEP : INK);
        label(x + 10, 141, i == weapon ? MINT : MUTE, weapon_name(arena_weapon(content_classes[cls].id, i)));
        if (i == weapon)
            label(x + 99, 141, MINT, "+");
    }
    card(7, 163, 242, 26, GOLD);
    ui_text_center(128, 170, "A  Testreszabás", NIGHT, false);
}

static void arrow(int x, int y, int direction, int color)
{
    for (int j = -4; j <= 4; j++)
    {
        int r = j < 0 ? -j : j;
        ui_fill(direction < 0 ? x + r : x - r, y + j, 2, 1, color);
    }
}

static int dynamic(int i) { return i < 16 ? UI_RAMP(RAMP_FREE, i) : UI_FREE + i - 16; }

static void draw_look(void)
{
    char text[24];
    for (int i = 0; i < TABS; i++)
    {
        int x = 5 + i * TAB_W;
        card(x, TAB_Y, TAB_W - 1, 17, i == tab ? DEEP : INK);
        ui_text_center(x + TAB_W / 2, TAB_Y + 3, tabs[i].name, i == tab ? MINT : MUTE, false);
    }
    for (int i = 0; i < tabs[tab].count; i++)
    {
        int option = tabs[tab].first + i, y = ROWS_Y + i * ROW_H, value = look_value(&look, option);
        const LookOption *o = &look_options[option];
        bool on = i == row;
        ui_fill(5, y, 246, ROW_H - 2, on ? DEEP : INK);
        ui_outline(5, y, 246, ROW_H - 2, on ? GOLD : UI_INK);
        label(11, y + 7, on ? MINT : MUTE, o->title);
        if (o->colors)
        {
            int per_row = (o->count + 1) / 2, wide = 168 / per_row;
            for (int c = 0; c < o->count && c < DYNAMIC; c++)
            {
                int sx = SWATCH_X + c % per_row * wide, sy = y + 1 + c / per_row * 9;
                ui_color(dynamic(c), o->colors[c]);
                ui_fill(sx, sy, wide - 1, 9, c == value ? UI_WHITE : UI_INK);
                ui_fill(sx + 1, sy + 1, wide - 3, 7, dynamic(c));
            }
            continue;
        }
        arrow(78, y + 10, -1, on ? GOLD : MUTE);
        arrow(244, y + 10, 1, on ? GOLD : MUTE);
        ui_text_center(145, y + 5, o->names[value], PAPER, true);
        snprintf(text, sizeof(text), "%d/%d", value + 1, o->count);
        label(236 - ui_text_width(text), y + 7, MUTE, text);
    }
    card(5, 163, 66, 26, INK);
    ui_text_center(38, 170, "B  Vissza", PAPER, false);
    card(74, 163, 80, 26, INK);
    ui_text_center(114, 170, "X  Véletlen", MINT, false);
    card(157, 163, 94, 26, GOLD);
    ui_text_center(204, 170, restyle ? "A  Ilyen legyen" : "A  Jöhet a neve", NIGHT, false);
}

void arena_preview(void)
{
    panel_begin(page ? "Külső" : "Koboldland", restyle ? "L / R  Forgat" : page ? "02 / 03" : "01 / 03");
    if (page)
        draw_look();
    else
        draw_classes();
}
