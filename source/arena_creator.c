#include "arena_creator.h"

#include <nds.h>
#include <stdio.h>

#include "breeds.h"
#include "emote.h"
#include "fx.h"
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

// Az első lap sorai: nép, kaszt, a kaszt fegyvere.
enum { ROW_BREED, ROW_CLASS, ROW_WEAPON };
#define BREED_Y  26
#define BREED_H  29
#define CLASS_Y  58
#define CLASS_H  32
#define STORY_Y  93
#define STORY_H  66
#define GLAD     150 // Ennyi képkockát táncol, akit épp kiválasztottak

static int row, cls, weapon, page, tab, glad;
static bool restyle;
static KoboldLook look;
static Rng rng;

bool creator_left(const Input *in)
{
    return !page && (in->pressed & KEY_B || (in->pressed & KEY_TOUCH && in->touch_y >= 163 && in->touch_x < 74));
}
bool creator_restyling(void) { return restyle; }
const KoboldLook *creator_look(void) { return &look; }
bool creator_close_up(void) { return page && tab; }

void creator_open(void)
{
    page = row = tab = 0;
    glad = GLAD;
    restyle = false;
    look = look_first();
}

void creator_restyle(const KoboldLook *from)
{
    creator_open();
    restyle = true;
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

static void step(int d) { look_step(&look, tabs[tab].first + row, d); }

static void set_breed(int breed)
{
    look_set_breed(&look, breed);
    row = ROW_BREED;
    glad = GLAD;
}

static void set_class(int next)
{
    if (next != cls)
        weapon = 0;
    cls = next;
    row = ROW_CLASS;
    glad = 0; // A fegyvere látsszon
}

static void shuffle(void)
{
    int breed = look_breed(&look);
    look = look_random(&rng);
    look_set_breed(&look, breed);
}

void creator_mood(KoboldPose *pose)
{
    int beat = pose->beat + 1;
    if (glad)
        glad--;
    *pose = (KoboldPose){ .emote = glad && !page ? EMOTE_DANCE : EMOTE_NONE, .beat = beat };
}

// Az első lap: mindhárom sora egyszerre látszik.
static void choose(unsigned k, int x, int y)
{
    int d = !!(k & KEY_RIGHT) - !!(k & KEY_LEFT), rows = restyle ? 1 : 3;
    if (k & KEY_TOUCH)
    {
        if (y >= 163)
            k |= x < 74 ? 0 : x < 156 ? KEY_X : KEY_A;
        else if (y >= BREED_Y && y < BREED_Y + BREED_H)
            set_breed(fx_clamp((x - 5) / 83, 0, BREED_COUNT - 1));
        else if (y >= CLASS_Y && y < CLASS_Y + CLASS_H && !restyle)
            set_class(fx_clamp((x - 5) / 41, 0, 5));
        else if (y >= STORY_Y + 38 && y < STORY_Y + STORY_H && row != ROW_BREED)
        {
            weapon = x / 128;
            row = ROW_WEAPON;
        }
    }
    if (k & (KEY_DOWN | KEY_UP))
        row = (row + (k & KEY_DOWN ? 1 : rows - 1)) % rows;
    if (d && row == ROW_BREED)
        set_breed((look_breed(&look) + BREED_COUNT + d) % BREED_COUNT);
    else if (d && row == ROW_CLASS)
        set_class((cls + 6 + d) % 6);
    else if (d)
        weapon ^= 1;
    if (k & KEY_X)
        shuffle();
    if (k & KEY_A)
    {
        page = 1;
        set_tab(0);
    }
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
    if (!page)
    {
        choose(k, x, y);
        return false;
    }
    int d = !!(k & KEY_RIGHT) - !!(k & KEY_LEFT);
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
        shuffle();
    if (k & KEY_B)
        page = row = 0;
    return k & KEY_A;
}

// Apró rajz a nép gombjára: agancs, bozont vagy két nagy fül egy fejen.
static void draw_crest(int breed, int x, int y, bool on)
{
    int fur = on ? MINT : MUTE, mark = on ? GOLD : MUTE;
    ui_fill(x + 6, y + 8, 12, 10, fur);
    ui_fill(x + 8, y + 12, 2, 2, UI_INK);
    ui_fill(x + 14, y + 12, 2, 2, UI_INK);
    for (int side = 0; side < 2; side++)
    {
        int s = side ? 1 : -1, at = x + (side ? 15 : 7);
        if (breed == BREED_HORNED)
        {
            ui_fill(at, y + 1, 2, 7, mark);
            ui_fill(at + s * 3, y, 2, 5, mark);
            ui_fill(side ? at : at - 3, y + 4, 5, 2, mark);
        }
        else if (breed == BREED_SHAGGY)
            for (int i = 0; i < 5; i++)
                ui_fill(side ? x + 18 : x + 4 - i % 2, y + 7 + i * 3, 2 + i % 2, 2, mark);
        else
            for (int i = 0; i < 6; i++)
                ui_fill(side ? x + 18 + i : x + 5 - i, y + 9 - i, 1, 8 - i, mark);
    }
    if (breed == BREED_SHAGGY)
        for (int i = 0; i < 6; i++)
            ui_fill(x + 6 + i * 2, y + 4 + i % 2 * 2, 2, 5, mark);
}

static const struct { const char *role, *text[2]; } trades[] = {
    { "Közelharc", { "Odamegy és megüti. Ha nem elég,", "megint megüti." } },
    { "Távolsági", { "Messziről lő, hogy ne kelljen", "senkivel beszélnie." } },
    { "Területi", { "Mindent felgyújt, aztán", "megkérdezi, mi volt az." } },
    { "Gyógyító", { "Összerakja a haverokat,", "és közben prédikál." } },
    { "Méreg", { "Csendes, gyors, és senki nem", "kóstolja meg a főztjét." } },
    { "Védelem", { "Nagy, lassú és mérges. Előre", "áll, hogy mögé állhass." } },
};

static void draw_foot(const char *next)
{
    card(5, 163, 66, 26, INK);
    ui_text_center(38, 170, "B  Vissza", PAPER, false);
    card(74, 163, 80, 26, INK);
    ui_text_center(114, 170, "X  Véletlen", MINT, false);
    card(157, 163, 94, 26, GOLD);
    ui_text_center(204, 170, next, NIGHT, false);
}

static void draw_choice(void)
{
    char text[48];
    for (int i = 0; i < BREED_COUNT; i++)
    {
        int x = 5 + i * 83;
        bool on = i == look_breed(&look);
        card(x, BREED_Y, 80, BREED_H, on ? DEEP : INK);
        ui_outline(x, BREED_Y, 80, BREED_H, on ? GOLD : row == ROW_BREED ? MUTE : UI_INK);
        draw_crest(i, x + 3, BREED_Y + 4, on);
        ui_text_center(x + 53, BREED_Y + 9, breed_def(i)->name, on ? PAPER : MUTE, false);
    }
    if (restyle)
    {
        ui_text_center(128, CLASS_Y + 4, "A kasztod, a szinted és a holmid marad.", MUTE, false);
        ui_text_center(128, CLASS_Y + 16, "A népedet most ingyen megválaszthatod.", MINT, false);
    }
    for (int i = 0; i < 6 && !restyle; i++)
    {
        int x = 5 + i * 41;
        bool on = i == cls;
        card(x, CLASS_Y, 39, CLASS_H, on ? DEEP : INK);
        ui_outline(x, CLASS_Y, 39, CLASS_H, on ? GOLD : row == ROW_CLASS ? MUTE : UI_INK);
        ui_skill_small(i * 4 + 1, x + 8, CLASS_Y + 3);
    }
    card(5, STORY_Y, 246, STORY_H, INK);
    if (row == ROW_BREED)
    {
        const BreedDef *b = breed_def(look_breed(&look));
        label(12, STORY_Y + 4, GOLD, b->name);
        snprintf(text, sizeof(text), "Innen indul: %s", b->home);
        label(244 - ui_text_width(text), STORY_Y + 4, MUTE, text);
        label(12, STORY_Y + 16, PAPER, b->story[0]);
        label(12, STORY_Y + 26, PAPER, b->story[1]);
        for (int i = 0; i < 2; i++)
        {
            label(12, STORY_Y + 38 + i * 11, MINT, b->gift[i].name);
            label(88, STORY_Y + 38 + i * 11, PAPER, b->gift[i].text);
        }
    }
    else
    {
        label(12, STORY_Y + 4, GOLD, class_name(content_classes[cls].id));
        label(244 - ui_text_width(trades[cls].role), STORY_Y + 4, MUTE, trades[cls].role);
        label(12, STORY_Y + 16, PAPER, trades[cls].text[0]);
        label(12, STORY_Y + 26, PAPER, trades[cls].text[1]);
        for (int i = 0; i < 2 && !restyle; i++)
        {
            int x = 9 + i * 120;
            card(x, STORY_Y + 40, 118, 19, i == weapon ? DEEP : SLATE);
            ui_outline(x, STORY_Y + 40, 118, 19, i == weapon ? row == ROW_WEAPON ? GOLD : MINT : UI_INK);
            ui_text_center(x + 59, STORY_Y + 44, weapon_name(arena_weapon(content_classes[cls].id, i)), i == weapon ? PAPER : MUTE, false);
        }
    }
    draw_foot("A  Külseje");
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
        int nth = 0, all = 0; // Csak a fajtájának járók
        for (int k = 0; k < o->count; k++)
            if (look_fits(look_breed(&look), option, k))
                all++, nth += k <= value;
        snprintf(text, sizeof(text), "%d/%d", nth, all);
        label(236 - ui_text_width(text), y + 7, MUTE, text);
    }
    draw_foot(restyle ? "A  Ilyen legyen" : "A  Jöhet a neve");
}

void arena_preview(void)
{
    panel_begin(page ? "Külső" : restyle ? "Ki vagy?" : "Ki leszel?", "L / R  Forgat");
    if (page)
        draw_look();
    else
        draw_choice();
}
