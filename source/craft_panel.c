#include "craft_panel.h"

#include <stdio.h>
#include <string.h>

#include "bag.h"
#include "breeds.h"
#include "craft_game.h"
#include "craft_work.h"
#include "duties.h"
#include "feed.h"
#include "fx.h"
#include "menu_style.h"
#include "panel.h"
#include "sfx.h"
#include "hall.h"
#include "trades.h"

#define TOP      42 // Ez alatt a lapok tartalma
#define ROWS     6
#define ROW_H    19
#define COLUMNS  10
#define CELL_W   25
#define CELL_H   21
#define PLAIN    255 // Az italgomb eredeti itala a készletek közt
#define MORE     254 // Lapoz
#define CELLS    40

static int page, picked = -1, first_row, recipe, gift_to, gift_kind, amount = 1;
static uint8_t cells[CELLS];
static int cell_count, cell_page;
static uint8_t trial[NEEDS];
static CraftResult result;
static Parts parts;     // Amiből a kiválasztott tárgy épül
static bool lord_row;    // A dísz sorában a bossok rajzai látszanak
static int touched_part; // Amelyikről a sor ír
static int score, game_hp;
static char message[64];

static void change(void) { panel_changed(); }

static void tell(const char *text)
{
    snprintf(message, sizeof(message), "%s", text);
    panel_notice(message);
}

void craft_panel_open(int to)
{
    craft_game_stop();
    page = to;
    picked = -1;
    cell_page = 0;
    amount = 1;
    memset(trial, 0, sizeof(trial));
    change();
}

void craft_panel_reset(void)
{
    craft_panel_open(PAGE_RECIPES);
    first_row = recipe = 0;
}

void craft_panel_gift(int to)
{
    craft_panel_open(PAGE_GIFT);
    gift_to = to;
    gift_kind = 0;
}

int craft_panel_friend(void) { return gift_to; }
int craft_panel_page(void) { return page; }

void craft_panel_leave(void)
{
    if (page == PAGE_GAME || page == PAGE_RESULT)
        page = PAGE_DETAIL;
    craft_game_stop();
    if ((page == PAGE_DETAIL && craft_mine.side) || page == PAGE_ARTS) // A másik mesterséghez nem illene
        page = PAGE_RECIPES;
}

bool craft_panel_busy(void) { return craft_game_running(); }
bool craft_panel_whole(void) { return page == PAGE_GAME; }

// --- Rajzolási segédek -------------------------------------------------------

static void icon(int id, int ramp, int x, int y, bool big)
{
    (big ? ui_sprite_double : ui_sprite)(id % 16 * 16, SHEET_CRAFT + id / 16 * 16, 16, 16, x, y, ramp);
}

void craft_icon(int kind, int x, int y, bool big)
{
    const MaterialDef *m = craft_material(kind);
    const GoodDef *g = craft_good(kind - GOOD_BASE);
    if (m)
        icon(m->icon, m->ramp, x, y, big);
    else if (g)
        icon(g->icon, g->ramp, x, y, big);
    else if (kind == PLAIN)
        icon(ICON_BOTTLE, RAMP_SKIN + 1, x, y, big);
    else if (kind > JUNK_BASE && junk_def(kind - JUNK_BASE))
    {
        // A limlomnak nincs saját képe: a rá leginkább hasonlító anyagé, fakó színnel.
        static const uint8_t looks[] = { ICON_BONE, ICON_BONE, ICON_HIDE, ICON_ORE, ICON_FIBER, ICON_ORE, ICON_FEATHER, ICON_HEART,
            ICON_SHROOM, ICON_SCROLL, ICON_SCROLL, ICON_HIDE, ICON_HIDE, ICON_ROOT, ICON_BOTTLE, ICON_BONE, ICON_DUST, ICON_ROOT,
            ICON_HIDE, ICON_SCROLL, ICON_BOMB, ICON_FLASK, ICON_BOWL, ICON_HIDE, ICON_CUT, ICON_BOWL, ICON_BONE, ICON_GEM,
            ICON_FLASK, ICON_FEATHER };
        static const uint8_t ramps[] = { RAMP_IRON, RAMP_LEATHER, RAMP_WOOD, RAMP_CLOTH };
        int id = kind - JUNK_BASE;
        icon(id < (int)sizeof(looks) ? looks[id] : ICON_DUST, ramps[id % 4], x, y, big);
    }
}

void craft_sack_icon(int x, int y) { icon(ICON_BAG, RAMP_LEATHER, x, y, false); }

static void recipe_icon(const RecipeDef *r, int x, int y, bool big)
{
    if (r->out == OUT_GOOD)
        craft_icon(GOOD_BASE + r->id, x, y, big);
    else if (r->out == OUT_BAG)
        icon(ICON_BAG, RAMP_LEATHER, x, y, big);
    else
    {
        Item sample = { .base_id = r->id, .rarity = r->skill < 2 * RANK_STEP ? RARITY_FINE : RARITY_RARE };
        if (big)
            bag_icon(&sample, x + 4, y + 4);
        else
            bag_icon_small(&sample, x, y);
    }
}

static void button(int x, int y, int w, int h, const char *text, bool on)
{
    card(x, y, w, h, on ? GOLD : SLATE);
    ui_text_center(x + w / 2, y + h / 2 - 5, text, on ? NIGHT : MUTE, false);
}

static bool inside(int px, int py, int x, int y, int w, int h)
{
    return px >= x && py >= y && px < x + w && py < y + h;
}

// --- Rács --------------------------------------------------------------------

static int grid_rows(void) { return page == PAGE_MATS || page == PAGE_TRY ? 4 : 3; }

// Ami egy lapra nem fér, annak az utolsó hely lapoz.
static void fill_cells(const Hero *h)
{
    uint8_t all[GOOD_END + BAG_MAX];
    int n = 0, room = grid_rows() * COLUMNS;
    bool goods = page == PAGE_GOODS || (page == PAGE_GIFT && gift_kind == 2);
    if (page == PAGE_CRUSH || (page == PAGE_GIFT && !gift_kind))
    {
        for (int i = 0; i < h->bag_size; i++)
            if (h->bag[i].base_id)
                all[n++] = i;
    }
    else
    {
        if (page == PAGE_GOODS)
            all[n++] = PLAIN;
        for (int id = 1; id < (goods ? GOOD_END : MAT_END); id++)
        {
            int kind = goods ? GOOD_BASE + id : id;
            if ((goods ? !craft_good(id) : !craft_material(id))
                || (!craft_have(&craft_mine, kind) && page != PAGE_MATS) || (page == PAGE_TRY && id >= MAT_BOSSHEART))
                continue;
            all[n++] = kind;
        }
    }
    bool more = n > room;
    if (more)
        room--;
    if (cell_page * room >= n)
        cell_page = 0;
    cell_count = n - cell_page * room < room ? n - cell_page * room : room;
    memcpy(cells, all + cell_page * room, cell_count);
    if (more)
        cells[cell_count++] = MORE;
}

static bool item_cells(void) { return page == PAGE_CRUSH || (page == PAGE_GIFT && !gift_kind); }

static int cell_at(int x, int y)
{
    int step = item_cells() ? 25 : CELL_H, column = (x - 3) / CELL_W, row = (y - TOP) / step;
    int k = row * COLUMNS + column;
    if (x < 3 || y < TOP || column >= COLUMNS || row >= grid_rows() || k >= cell_count)
        return -1;
    if (cells[k] != MORE)
        return k;
    cell_page++;
    return -1;
}

static void draw_cells(const Hero *h)
{
    int step = item_cells() ? 25 : CELL_H;
    for (int k = 0; k < grid_rows() * COLUMNS; k++)
    {
        int x = 3 + k % COLUMNS * CELL_W, y = TOP + k / COLUMNS * step;
        ui_fill(x, y, CELL_W - 1, step - 1, k == picked ? DEEP : INK);
        ui_outline(x, y, CELL_W - 1, step - 1, k == picked ? MINT : UI_INK);
        if (k >= cell_count)
            continue;
        if (cells[k] == MORE)
        {
            for (int i = 0; i < 6; i++) // Nyíl jobbra
                ui_fill(x + 9 + i, y + step / 2 - 6 + i, 1, 11 - 2 * i, GOLD);
            continue;
        }
        if (item_cells())
        {
            const Item *item = &h->bag[cells[k]];
            bag_icon(item, x, y);
            ui_outline(x, y, CELL_W - 1, step - 1, k == picked ? MINT : UI_RAMP(RAMP_RARITY + item->rarity, 1));
            continue;
        }
        int have = cells[k] == PLAIN ? h->potions : craft_have(&craft_mine, cells[k]);
        craft_icon(cells[k], x + 1, y + 1, false);
        if (!have)
            ui_darken(x + 1, y + 1, CELL_W - 3, step - 3);
        else
        {
            char text[8];
            snprintf(text, sizeof(text), "%d", have);
            ui_text(x + CELL_W - 2 - ui_text_width(text), y + 10, text, UI_WHITE, true);
        }
    }
}

// --- Fejléc ------------------------------------------------------------------

static int tab_count(void) { return PAGE_TABS; }

static void draw_page_tabs(void)
{
    static const char *names[] = { "Receptek", "Anyagok", "Készlet", "Kísérlet", "Bontás" };
    int n = tab_count(), w = 250 / n, on = page == PAGE_ARTS ? -1 : page >= PAGE_TABS ? page == PAGE_SLOTS ? PAGE_GOODS : PAGE_RECIPES : page;
    for (int k = 0; k < n; k++)
    {
        card(3 + k * w, 23, w - 1, 17, k == on ? DEEP : SLATE);
        ui_text_center(3 + k * w + w / 2, 27, names[k], k == on ? MINT : PAPER, false);
    }
}

// --- Receptek ----------------------------------------------------------------

static int hue_color(RecipeHue hue)
{
    static const uint8_t colors[] = { 0, 0, UI_GREEN, UI_GOLD, 0 };
    return hue == HUE_ORANGE ? UI_RAMP(RAMP_RARITY + 4, 2) : hue == HUE_GREY || hue == HUE_LOCKED ? MUTE : colors[hue];
}

static const char *source_hint(const RecipeDef *r)
{
    static const char *hints[] = { "A mester tanítja", "Ellenfelek tekercsében", "Elrejtett jegyzetben",
                                   "Kísérletezd ki", "A mester küldetése" };
    return hints[r->source];
}

static void draw_recipes(void)
{
    char text[64];
    if (!craft_mine.prof)
    {
        card(4, TOP, 248, 112, INK);
        label(12, 50, GOLD, "Még nincs mesterséged");
        label(12, 64, PAPER, "Válassz egy mestert Alsókorty déli utcáin:");
        for (int k = 0; k < 7; k++)
        {
            int x = 12 + (k & 1) * 120, y = 78 + (k >> 1) * 17;
            icon(ICON_PROF + k, RAMP_SKIN + 1, x, y, false);
            label(x + 21, y + 4, MINT, craft_prof_name(k + 1));
        }
        return;
    }
    int n = craft_recipe_count(craft_mine.prof);
    if (first_row >= n) // A másik mesterségnek kevesebb is lehet
        first_row = 0;
    for (int k = 0; k < ROWS && first_row + k < n; k++)
    {
        int index = first_row + k, y = TOP + k * ROW_H;
        const RecipeDef *r = craft_recipe(craft_mine.prof, index);
        bool known = craft_knows(&craft_mine, index);
        ui_fill(4, y, 222, ROW_H - 1, INK);
        ui_outline(4, y, 222, ROW_H - 1, UI_INK);
        snprintf(text, sizeof(text), "%d", r->skill);
        if (!known)
        {
            label(28, y + 6, MUTE, r->source == FROM_TEACH ? ui_name(craft_recipe_name(r)) : source_hint(r));
            label(8, y + 6, MUTE, text);
            continue;
        }
        recipe_icon(r, 7, y + 1, false);
        label(28, y + 6, hue_color(craft_hue(&craft_mine, r, NULL)), ui_name(craft_recipe_name(r)));
        if (r->out == OUT_ITEM)
            label(166, y + 6, MUTE, "te építed");
        for (int j = 0; j < NEEDS; j++)
        {
            if (!r->need[j].n || r->out == OUT_ITEM)
                continue;
            int x = 136 + j * 30;
            bool enough = craft_have(&craft_mine, r->need[j].mat) >= r->need[j].n;
            craft_icon(r->need[j].mat, x, y + 1, false);
            snprintf(text, sizeof(text), "%d", r->need[j].n);
            label(x + 18, y + 7, enough ? MINT : ROSE, text);
        }
    }
    for (int k = 0; k < 2; k++)
    {
        bool can = k ? first_row + ROWS < n : first_row > 0;
        button(229, TOP + k * 57, 24, 56, "", can);
        for (int i = 0; i < 6; i++) // Nyíl
            ui_fill(241 - i, TOP + k * 57 + (k ? 32 - i : 24 + i), 2 * i + 1, 1, can ? NIGHT : MUTE);
    }
}

static const Parts *parts_for(const RecipeDef *r) { return r->out == OUT_BAG ? NULL : &parts; }

static const char *cannot(const Hero *h, const RecipeDef *r) // Miért nem készíthető, vagy NULL
{
    if (craft_mine.skill < r->skill)
        return "Még nem értesz hozzá";
    if (craft_mine.skill < craft_skill(r, parts_for(r)))
        return "Ehhez az anyaghoz még kevés vagy";
    if (r->out == OUT_ITEM && parts_lord(&parts) && !lord_known(&trades_mine, parts_lord(&parts) - 1))
        return "Még nincs meg a rajza";
    if (r->out == OUT_BAG && h->bag_size >= breed_bag(look_breed(&h->look), r->id))
        return "Már ekkora a táskád";
    if (!craft_affordable(&craft_mine, r, parts_for(r)))
        return "Kevés az anyag";
    if (!craft_place_ok(h, r))
        return r->place == AT_FIRE ? "Tábortűz kell hozzá" : "Műhely kell hozzá";
    if (r->out == OUT_ITEM && craft_free_slot(h) < 0)
        return "Tele a táska";
    if (r->out == OUT_GOOD && craft_have(&craft_mine, GOOD_BASE + r->id) + r->count + spice_extra(parts.spice) > STACK_MAX)
        return "Ebből már van elég";
    return NULL;
}

// --- Építés ------------------------------------------------------------------

#define BUILD_X   50 // Az anyagok sorának kezdete
#define BUILD_Y   61
#define BUILD_ROW 18
#define BUILD_W   18

static int options(int part) { return part == PART_MAIN ? MAIN_COUNT : part == PART_BIND ? BIND_COUNT : lord_row ? LORD_COUNT : DECO_COUNT; }
static int step_of(int part) { return part == PART_DECO && lord_row ? 16 : BUILD_W; } // Tizenkét boss egy sorban
static int value_of(int part, int k) { return part == PART_DECO && lord_row ? DECO_COUNT + k : k; }

// A bossok rajzai: szívek, mindegyik más színnel.
static void lord_icon(int hall, int x, int y)
{
    static const uint8_t ramps[LORD_COUNT] = { RAMP_SKIN, RAMP_IRON, RAMP_SKIN + 2, RAMP_RARITY + 2, RAMP_SKIN + 1, RAMP_CLOTH,
        RAMP_GOLD, RAMP_LEATHER, RAMP_RARITY + 3, RAMP_RARITY + 4, RAMP_MAIL, RAMP_RARITY + 1 };
    icon(ICON_HEART, ramps[hall], x, y, false);
}
static uint8_t *chosen(Parts *p, int part) { return part == PART_MAIN ? &p->main : part == PART_BIND ? &p->bind : &p->deco; }

// Csak az az egy rész számít: megvan-e, és ért-e hozzá.
static bool option_ok(int part, int k, int base_id)
{
    Parts p = craft_plain(craft_mine.prof);
    *chosen(&p, part) = k;
    int mat = parts_material(&p, part);
    if (parts_lord(&p) && !lord_known(&trades_mine, parts_lord(&p) - 1))
        return false;
    return !mat || (craft_mine.skill >= parts_skill(&p) && craft_have(&craft_mine, mat) >= parts_need(&p, part, base_id));
}

static void open_recipe(int index)
{
    recipe = index;
    page = PAGE_DETAIL;
    const RecipeDef *r = craft_recipe(craft_mine.prof, index);
    parts = craft_plain(craft_mine.prof);
    touched_part = PART_MAIN;
    lord_row = false;
    parts.extra = tree_level(&trades_mine, &craft_mine, r);
    if (r->out != OUT_ITEM)
        return;
    for (int k = 0; k < TIERS; k++) // A legjobb, amiből telik. A ritkát magától nem használja el.
        if (option_ok(PART_MAIN, k, r->id))
            parts.main = k;
}

static void part_line(const RecipeDef *r, const Item *sample, char *out, int size)
{
    if (touched_part == PART_COUNT)
    {
        snprintf(out, size, "%d/1 Főnökszív: egy fokkal ritkább (%d. szinttől)", craft_have(&craft_mine, MAT_BOSSHEART), HEART_SKILL);
        return;
    }
    int mat = parts_material(&parts, touched_part), own = touched_part == PART_MAIN ? 1 : 0;
    if (!mat)
    {
        snprintf(out, size, touched_part == PART_BIND ? "Válassz hozzá: egy tulajdonságot ad" : "Válassz díszt: különleges fogást ad");
        return;
    }
    Parts only = craft_plain(craft_mine.prof);
    *chosen(&only, touched_part) = *chosen(&parts, touched_part);
    int lord = touched_part == PART_DECO ? parts_lord(&parts) : 0;
    if (lord && !lord_known(&trades_mine, lord - 1))
    {
        snprintf(out, size, "A rajza a bossnál van: %s", ui_name(content_mob(hall_boss(lord - 1))->name));
        return;
    }
    int have = craft_have(&craft_mine, mat), need = parts_need(&parts, touched_part, r->id), skill = parts_skill(&only);
    if (craft_mine.skill < skill)
        snprintf(out, size, "%s: %d. mesterségszinttől", lord ? knack_name(parts_knack(&parts, r->id)) : craft_kind_name(mat), skill);
    else if (touched_part == PART_DECO)
        snprintf(out, size, "%d/%d %s: %s", have, need, knack_name(parts_knack(&parts, r->id)), knack_text(parts_knack(&parts, r->id)));
    else if (own)
        snprintf(out, size, "%d/%d %s: legfeljebb %d. szintű", have, need, craft_kind_name(mat), parts_level(&parts));
    else
        snprintf(out, size, "%d/%d %s: %s +%d", have, need, craft_kind_name(mat),
                 sample->affixes[0].id ? ui_name(content_affix(sample->affixes[0].id)->name) : "semmi", sample->affixes[0].value);
}

static void draw_build(const Hero *h, const RecipeDef *r)
{
    static const struct { uint8_t stat; const char *name; } shown[] = {
        { STAT_ATTACK, "ütés" }, { STAT_ARMOR, "páncél" }, { STAT_HP, "élet" }, { STAT_MANA, "füst" }, { STAT_CRIT, "krit" } };
    char text[96];
    Rng dice; // Mindig ugyanaz: ne ugráljon a szám
    rng_init(&dice, 7);
    Item sample;
    int rarity = craft_rarity(r, &parts, SCORE_GOOD);
    parts_make(&dice, r->id, rarity, craft_item_level(&parts, h->progress.level), &parts, &sample);

    card(4, TOP, 248, 19, INK);
    bag_icon_small(&sample, 6, TOP + 1);
    snprintf(text, sizeof(text), "%s, %d. szint", ui_name(craft_recipe_name(r)), sample.level);
    label(26, TOP + 5, hue_color(craft_hue(&craft_mine, r, &parts)), text); // Tanul-e még ebből az anyagból
    label(150, TOP + 5, UI_RAMP(RAMP_RARITY + rarity, 2), ui_name(content_rarity(rarity)->name));
    ui_fill(230, TOP + 1, 17, 17, parts.heart ? DEEP : INK);
    ui_outline(230, TOP + 1, 17, 17, parts.heart ? MINT : UI_INK);
    craft_icon(MAT_BOSSHEART, 230, TOP + 1, false);
    if (craft_mine.skill < HEART_SKILL || !craft_have(&craft_mine, MAT_BOSSHEART))
        ui_darken(231, TOP + 2, 15, 15);

    for (int part = 0; part < PART_COUNT; part++)
    {
        int y = BUILD_Y + part * BUILD_ROW;
        card(4, y, 248, BUILD_ROW - 1, part == touched_part ? SLATE : INK);
        bool flips = part == PART_DECO && trades_mine.lords;
        label(8, y + 5, flips ? GOLD : PAPER, flips && lord_row ? "Boss" : parts_name(part, r->id));
        if (flips) // Koppints rá: díszek és bossrajzok közt vált
            ui_fill(8, y + 15, 24, 1, GOLD);
        for (int k = 0; k < options(part); k++)
        {
            int x = BUILD_X + k * step_of(part), value = value_of(part, k);
            bool on = *chosen(&parts, part) == value;
            Parts one = parts;
            *chosen(&one, part) = value;
            int mat = parts_material(&one, part);
            if (parts_lord(&one) && part == PART_DECO)
                lord_icon(k, x, y + 1);
            else if (mat)
                craft_icon(mat, x, y + 1, false);
            else
                ui_fill(x + 5, y + 8, 7, 2, MUTE); // Semmi
            if (!option_ok(part, value, r->id))
                ui_darken(x, y + 1, 16, 16);
            if (on)
                ui_outline(x - 1, y, step_of(part), BUILD_ROW - 1, MINT);
        }
    }
    card(4, 115, 248, 25, INK);
    part_line(r, &sample, text, sizeof(text));
    label(9, 118, option_ok(touched_part < PART_COUNT ? touched_part : PART_MAIN,
                            touched_part < PART_COUNT ? *chosen(&parts, touched_part) : parts.main, r->id) ? MINT : ROSE, text);
    Stats stats = { 0 };
    item_add_stats(&sample, &stats);
    int x = 9;
    for (unsigned k = 0; k < sizeof(shown) / sizeof(shown[0]) && x < 200; k++)
    {
        int value = stats.value[shown[k].stat], versus = bag_versus(h, &sample, shown[k].stat);
        if (!value && !versus)
            continue;
        if (shown[k].stat == STAT_CRIT)
            snprintf(text, sizeof(text), "%d,%d%% krit", value / 10, value % 10);
        else
            snprintf(text, sizeof(text), "%d %s", value, shown[k].name);
        label(x, 128, versus > 0 ? MINT : versus < 0 ? ROSE : PAPER, text);
        x += ui_text_width(text) + 8;
    }
    const char *why = cannot(h, r);
    button(4, 141, 60, 15, "Vissza", false);
    button(67, 141, 185, 15, why ? why : "Készítés", !why);
}

// --- Adalékok ----------------------------------------------------------------

#define SPICE_X 58
#define SPICE_Y 109
#define SPICE_W 20

static bool spiced(const RecipeDef *r) { return r->out == OUT_GOOD && craft_good(r->id)->kind < GOOD_MAGIC; }

static void draw_brew(const Hero *h, const RecipeDef *r)
{
    char text[96];
    card(4, TOP, 248, 98, INK);
    recipe_icon(r, 10, 46, true);
    label(50, 47, hue_color(craft_hue(&craft_mine, r, NULL)), ui_name(craft_recipe_name(r)));
    label(50, 58, PAPER, craft_good(r->id)->text);
    label(50, 69, craft_place_ok(h, r) ? MINT : ROSE, craft_place_name(r));
    for (int j = 0; j < NEEDS; j++)
    {
        if (!r->need[j].n)
            continue;
        int x = 12 + j * 80, have = craft_have(&craft_mine, r->need[j].mat);
        craft_icon(r->need[j].mat, x, 81, false);
        snprintf(text, sizeof(text), "%d/%d", have, r->need[j].n);
        label(x + 20, 85, have >= r->need[j].n ? MINT : ROSE, text);
        label(x, 97, MUTE, craft_kind_name(r->need[j].mat));
    }
    label(12, SPICE_Y + 5, PAPER, "Adalék");
    for (int k = 0; k < SPICE_COUNT; k++)
    {
        int x = SPICE_X + k * SPICE_W;
        if (k)
            craft_icon(spice_material(k), x, SPICE_Y + 1, false);
        else
            ui_fill(x + 5, SPICE_Y + 8, 7, 2, MUTE);
        if (!spice_fits(r->id, k) || (k && !craft_have(&craft_mine, spice_material(k))))
            ui_darken(x, SPICE_Y + 1, 16, 16);
        if (parts.spice == k)
            ui_outline(x - 1, SPICE_Y, 18, 18, MINT);
    }
    int spice = parts.spice;
    if (spice)
        snprintf(text, sizeof(text), "%d/1 %s: %s", craft_have(&craft_mine, spice_material(spice)), craft_kind_name(spice_material(spice)), spice_text(spice));
    else
        snprintf(text, sizeof(text), "Tehetsz bele valamit, vagy marad az eredeti");
    label(12, 128, spice ? craft_have(&craft_mine, spice_material(spice)) ? MINT : ROSE : MUTE, text);
    const char *why = cannot(h, r);
    button(4, 141, 60, 15, "Vissza", false);
    button(67, 141, 185, 15, why ? why : "Készítés", !why);
}

static void draw_detail(const Hero *h)
{
    static const char *hues[] = { "Még nem értesz hozzá", "Szürke: ebből már nem tanulsz", "Zöld: néha tanulsz belőle",
                                  "Sárga: többnyire tanulsz belőle", "Narancs: mindig tanulsz belőle" };
    const RecipeDef *r = craft_recipe(craft_mine.prof, recipe);
    char text[64];
    if (r->out == OUT_ITEM)
    {
        draw_build(h, r);
        return;
    }
    if (spiced(r))
    {
        draw_brew(h, r);
        return;
    }
    card(4, TOP, 248, 82, INK);
    recipe_icon(r, 10, 47, true);
    label(50, 48, GOLD, ui_name(craft_recipe_name(r)));
    if (r->out == OUT_GOOD)
        snprintf(text, sizeof(text), "%s", craft_good(r->id)->text);
    else
        snprintf(text, sizeof(text), "%d helyes hátizsák", breed_bag(look_breed(&h->look), r->id));
    label(50, 60, PAPER, text);
    label(50, 72, craft_place_ok(h, r) ? MINT : ROSE, craft_place_name(r));
    RecipeHue hue = craft_hue(&craft_mine, r, NULL);
    label(12, 85, hue_color(hue), hues[hue]);
    for (int j = 0; j < NEEDS; j++)
    {
        if (!r->need[j].n)
            continue;
        int x = 12 + j * 80, have = craft_have(&craft_mine, r->need[j].mat);
        craft_icon(r->need[j].mat, x, 95, false);
        snprintf(text, sizeof(text), "%d/%d", have, r->need[j].n);
        label(x + 20, 100, have >= r->need[j].n ? MINT : ROSE, text);
        label(x, 113, MUTE, craft_kind_name(r->need[j].mat));
    }
    const char *why = cannot(h, r);
    button(4, 126, 70, 28, "Vissza", false);
    button(77, 126, 175, 28, why ? why : "Készítés", !why);
}

static void start_game(Hero *h)
{
    const RecipeDef *r = craft_recipe(craft_mine.prof, recipe);
    const char *why = cannot(h, r);
    if (why)
    {
        tell(why);
        return;
    }
    game_hp = h->fighter.hp;
    page = PAGE_GAME;
    craft_game_start(craft_mine.prof, rng_range(&craft_rng, 1, 30000), (craft_skill(r, parts_for(r)) - 1) / RANK_STEP);
}

static void touch_build(Hero *h, int x, int y)
{
    int part = (y - BUILD_Y) / BUILD_ROW, k = (x - BUILD_X + 1) / step_of(part);
    if (y >= 139)
    {
        if (x < 66)
            page = PAGE_RECIPES;
        else
            start_game(h);
    }
    else if (y < BUILD_Y && x >= 224)
    {
        touched_part = PART_COUNT;
        if (parts.heart)
            parts.heart = false;
        else if (craft_mine.skill < HEART_SKILL)
            tell("A szívhez még kevés vagy");
        else if (!craft_have(&craft_mine, MAT_BOSSHEART))
            tell("Szívet a főellenségek adnak");
        else
            parts.heart = true;
    }
    else if (y >= BUILD_Y && part < PART_COUNT)
    {
        touched_part = part;
        if (x >= BUILD_X - 1 && k < options(part))
            *chosen(&parts, part) = value_of(part, k); // Ami nincs meg, azt is megnézheti: a gomb mondja meg, mi hiányzik
        else if (x < BUILD_X - 1 && part == PART_DECO && trades_mine.lords)
        {
            lord_row = !lord_row;
            parts.deco = 0;
        }
    }
}

static void touch_brew(Hero *h, int x, int y)
{
    int k = (x - SPICE_X + 1) / SPICE_W;
    if (y >= 139)
    {
        if (x < 66)
            page = PAGE_RECIPES;
        else
            start_game(h);
    }
    else if (y >= SPICE_Y - 2 && y < SPICE_Y + 20 && x >= SPICE_X - 1 && k < SPICE_COUNT)
    {
        if (spice_fits(craft_recipe(craft_mine.prof, recipe)->id, k))
            parts.spice = k;
        else
            tell("Ebbe nem való");
    }
}

static void finish(Hero *h, int points)
{
    const RecipeDef *made = craft_recipe(craft_mine.prof, recipe);
    score = tree_score(&trades_mine, &craft_mine, made, points);
    page = PAGE_RESULT;
    if (craft_recipe(craft_mine.prof, recipe)->out == OUT_ITEM && craft_free_slot(h) < 0)
    {
        // Játék közben telt meg: ne vesszen oda se az anyag, se a mű.
        page = PAGE_DETAIL;
        tell("Közben betelt a táska");
        return;
    }
    batch_trim(&trades_mine, &craft_mine);
    if (!craft_make(&craft_rng, &craft_mine, recipe, &parts, score, h->progress.level, &result))
    {
        page = PAGE_DETAIL;
        return;
    }
    tree_after(&trades_mine, &craft_mine, &craft_rng, made, &parts, &result);
    if (!craft_mine.side)
        duty_note(&craft_mine, DUTY_CRAFT, recipe, 1);
    feed_from("Készítés");
    if (result.kind)
        batch_add(&trades_mine, result.kind - GOOD_BASE, parts.spice, result.count);
    if (result.kind)
        feed_add(craft_kind_name(result.kind), result.count, OVER_GREEN);
    if (result.bag) // A Bozontos plusz zsebeivel együtt
        result.bag = breed_bag(look_breed(&h->look), result.bag);
    if (result.bag > h->bag_size)
        feed_add("Nagyobb hátizsák", 0, OVER_GOLD);
    if (result.item.base_id)
    {
        int slot = craft_free_slot(h);
        if (slot >= 0)
            feed_add(ui_name(content_item(result.item.base_id)->name), 1, OVER_RARITY + result.item.rarity);
        if (slot >= 0)
            h->bag[slot] = result.item;
    }
    if (result.bag > h->bag_size)
        h->bag_size = result.bag;
    sfx_play(score >= SCORE_PERFECT ? SFX_BLESS : score >= SCORE_GOOD ? SFX_READY : SFX_HURT, 0);
    change();
}

static void draw_result(void)
{
    const RecipeDef *r = craft_recipe(craft_mine.prof, recipe);
    char text[64];
    card(4, TOP, 248, 82, INK);
    label(50, 48, score >= SCORE_PERFECT ? GOLD : score >= SCORE_GOOD ? MINT : ROSE,
          score >= SCORE_PERFECT ? "Mestermunka!" : score >= SCORE_GOOD ? "Rendes munka" : "Hát... valami lett");
    if (result.item.base_id)
    {
        bag_icon(&result.item, 14, 51);
        snprintf(text, sizeof(text), "%s  (%s, %d. szint)", ui_name(craft_recipe_name(r)),
                 ui_name(content_rarity(result.item.rarity)->name), result.item.level);
    }
    else
    {
        recipe_icon(r, 10, 47, true);
        if (result.bag)
            snprintf(text, sizeof(text), "%d hely a hátizsákban", result.bag);
        else
            snprintf(text, sizeof(text), "%d db  %s", result.count, ui_name(craft_recipe_name(r)));
    }
    label(50, 61, PAPER, text);
    snprintf(text, sizeof(text), "Pontszám: %d", score);
    label(50, 74, MUTE, text);
    ui_fill(12, 94, 232, 9, UI_INK);
    ui_fill(13, 95, 230 * score / 100, 7, score >= SCORE_PERFECT ? GOLD : score >= SCORE_GOOD ? UI_SMOKE : ROSE);
    ui_fill(13 + 230 * SCORE_GOOD / 100, 94, 1, 9, UI_WHITE);
    ui_fill(13 + 230 * SCORE_PERFECT / 100, 94, 1, 9, UI_WHITE);
    if (result.skill_up)
        snprintf(text, sizeof(text), "Fejlődtél: %d. szint", craft_mine.skill);
    else
        snprintf(text, sizeof(text), craft_rank_price(&craft_mine) ? "Előléptetés vár a mesterednél!" : "Ebből most nem tanultál");
    label(12, 109, result.skill_up ? MINT : MUTE, text);
    button(4, 126, 70, 28, "Vissza", false);
    button(77, 126, 175, 28, "Még egyet", true);
}

// --- Anyagok, készletek ------------------------------------------------------

static const char *material_hint(int id)
{
    static const char *places[] = { "", "Zöldhonban terem", "Liget, part, láp, Éjerdő", "Hamuföld, Lángtorok, Túlfüst",
                                    "Fagyperem, Feketejég, Hamutál" };
    if (id == MAT_SCROLL || id == MAT_NOTE)
        return craft_mine.prof ? "Új receptet rejt" : "Mesterség kell hozzá";
    if (id == MAT_BOSSHEART)
        return "A főellenségekből";
    if (id >= MAT_HIDE)
        return "Ellenfelekből";
    if (id >= MAT_GOLDNUGGET)
        return "Csak a mestere találja";
    return places[craft_material(id)->tier];
}

static void draw_mats(const Hero *h)
{
    fill_cells(h);
    draw_cells(h);
    card(3, 128, 250, 27, INK);
    if (picked < 0)
    {
        label(10, 138, MUTE, "Mindenki gyűjthet, a mestere duplán");
        return;
    }
    label(10, 132, GOLD, craft_kind_name(cells[picked]));
    label(10, 143, MUTE, material_hint(cells[picked]));
    if (cells[picked] >= MAT_SCROLL)
        button(182, 131, 68, 21, "Elolvasom", craft_mine.prof && craft_have(&craft_mine, cells[picked]));
}

static void read_recipe(int kind)
{
    if (!craft_mine.prof || !craft_have(&craft_mine, kind))
        return;
    int index = craft_read(&craft_rng, &craft_mine, kind);
    if (index == READ_TRICK)
    {
        tell("Nincs benne új recept, de tanultál belőle");
        sfx_play(SFX_BLESS, 0);
    }
    else if (index < 0)
        tell("Előbb lépj feljebb a mesterednél");
    else
    {
        snprintf(message, sizeof(message), "Új: %s", ui_name(craft_recipe_name(craft_recipe(craft_mine.prof, index))));
        panel_notice(message);
        sfx_play(SFX_BLESS, 0);
    }
}

static bool wearable(int kind)
{
    const GoodDef *g = craft_good(kind - GOOD_BASE);
    return g && g->kind >= GOOD_GEM;
}

static void draw_goods(const Hero *h)
{
    fill_cells(h);
    draw_cells(h);
    card(3, 107, 250, 48, INK);
    if (picked < 0)
    {
        label(10, 116, PAPER, "Itt választhatsz az italgombra.");
        label(10, 130, MUTE, "A gombot hosszan nyomva is ide jutsz.");
        return;
    }
    int kind = cells[picked];
    bool plain = kind == PLAIN;
    label(10, 111, GOLD, plain ? "Kocsmai ital" : craft_kind_name(kind));
    int spice = plain ? 0 : batch_next(&trades_mine, &craft_mine, kind - GOOD_BASE);
    label(10, 122, spice ? MINT : PAPER, plain ? "Az élet 40%-a. Csikknél kapható." : spice ? spice_text(spice) : craft_good(kind - GOOD_BASE)->text);
    if (wearable(kind))
        button(6, 134, 244, 19, "Rakd egy viselt tárgyra", true);
    else
    {
        bool here = plain ? !craft_mine.quick : craft_mine.quick == kind - GOOD_BASE;
        if (!plain)
            button(6, 134, 120, 19, "Használd", !h->potion_wait);
        button(130, 134, 120, 19, here ? "A gombon van" : "Tedd a gombra", !here);
    }
}

static void draw_slots(const Hero *h)
{
    static const char *names[SLOT_COUNT] = { "Jobb", "Bal", "Fej", "Test", "Kéz", "Láb", "Gyűrű", "Lánc" };
    int kind = cells[picked];
    const GoodDef *g = craft_good(kind - GOOD_BASE);
    char text[64];
    card(3, TOP, 250, 22, INK);
    craft_icon(kind, 7, TOP + 3, false);
    snprintf(text, sizeof(text), "%s: melyik tárgyra?", g->name);
    label(28, TOP + 7, GOLD, text);
    for (int s = 0; s < SLOT_COUNT; s++)
    {
        int x = 3 + s % 4 * 63, y = 67 + s / 4 * 31;
        const Item *item = &h->equipment[s];
        Item copy = *item;
        bool fits = craft_enchant(&copy, kind - GOOD_BASE);
        card(x, y, 61, 29, s == amount - 1 ? DEEP : INK);
        if (item->base_id)
            bag_icon(item, x + 4, y + 3);
        label(x + 30, y + 10, fits ? PAPER : MUTE, names[s]);
    }
    int s = amount - 1;
    if (s >= 0)
    {
        const Item *item = &h->equipment[s];
        int old = item->affixes[g->kind == GOOD_RUNE ? EXTRA_RUNE : EXTRA_GEM].extra, stat, value;
        bool scales;
        static const char *stats[STAT_COUNT] = { [STAT_ATTACK] = "támadás", [STAT_ARMOR] = "páncél", [STAT_HP] = "élet",
                                                 [STAT_MANA] = "füst", [STAT_CRIT] = "kritikus" };
        item_extra(kind - GOOD_BASE, &stat, &value, &scales);
        if (scales)
            value = scale_by_level(value, item->level);
        if (stat == STAT_CRIT)
            snprintf(text, sizeof(text), "+%d,%d%% kritikus", value / 10, value % 10);
        else
            snprintf(text, sizeof(text), "+%d %s", value, stats[stat]);
        label(80, 132, MINT, text);
        label(80, 145, ROSE, old ? "A régi elvész!" : "");
        button(184, 130, 69, 24, "Ráteszem", true);
    }
    else
        label(80, 138, MUTE, "Válassz egy viselt tárgyat");
    button(3, 130, 70, 24, "Vissza", false);
}

static void put_on(Hero *h)
{
    int kind = cells[picked], s = amount - 1;
    if (s < 0 || !craft_enchant(&h->equipment[s], kind - GOOD_BASE))
        return;
    craft_take(&craft_mine, kind, 1);
    sfx_play(SFX_BLESS, 0);
    tell("Rajta van, szépen áll");
    craft_panel_open(PAGE_GOODS);
}

// --- Kísérlet és szétszedés -------------------------------------------------------

static void draw_try(const Hero *h)
{
    fill_cells(h);
    draw_cells(h);
    card(3, 128, 250, 27, INK);
    int used = 0;
    for (int k = 0; k < NEEDS; k++)
    {
        int x = 8 + k * 24;
        ui_fill(x, 131, 21, 21, SLATE);
        ui_outline(x, 131, 21, 21, trial[k] ? GOLD : UI_INK);
        if (trial[k])
            craft_icon(trial[k], x + 2, 133, false);
        used += !!trial[k];
    }
    if (used)
        button(150, 131, 100, 21, "Próbáld ki", used > 1 && craft_mine.prof);
    else
        label(86, 138, MUTE, craft_mine.prof ? "Két-három anyag, aztán imádkozz" : "Mesterség kell hozzá");
}

static void touch_try(int x, int y)
{
    int k = cell_at(x, y);
    if (k >= 0)
    {
        for (int i = 0; i < NEEDS; i++)
            if (trial[i] == cells[k])
                return;
        for (int i = 0; i < NEEDS; i++)
            if (!trial[i])
            {
                trial[i] = cells[k];
                return;
            }
    }
    else if (y >= 128 && x < 80)
        trial[fx_clamp((x - 8) / 24, 0, NEEDS - 1)] = 0;
    else if (y >= 128 && x >= 150 && craft_mine.prof && !!trial[0] + !!trial[1] + !!trial[2] > 1)
    {
        int index = 0;
        TryResult got = craft_try(&craft_mine, trial, &index);
        const char *name = got >= TRY_FOUND ? ui_name(craft_recipe_name(craft_recipe(craft_mine.prof, index))) : "";
        if (got == TRY_FOUND)
            snprintf(message, sizeof(message), "Kitaláltad: %s!", name);
        else if (got == TRY_EARLY)
            snprintf(message, sizeof(message), "Ígéretes! %d. szinten próbáld újra",
                     craft_recipe(craft_mine.prof, index)->skill);
        else
            snprintf(message, sizeof(message), got == TRY_WARM ? "Majdnem! Egy anyag nem stimmel" : "Büdös lett. Más semmi.");
        panel_notice(message);
        sfx_play(got == TRY_FOUND ? SFX_BLESS : got == TRY_NOTHING ? SFX_HURT : SFX_READY, 0);
        memset(trial, 0, sizeof(trial));
    }
}

static void draw_crush(const Hero *h)
{
    fill_cells(h);
    draw_cells(h);
    card(3, 119, 250, 36, INK);
    if (picked < 0)
    {
        label(10, 126, PAPER, "Bármelyik tárgyból visszakapsz anyagot.");
        label(10, 140, MUTE, "Néha a receptjére is rájössz.");
        return;
    }
    const Item *item = &h->bag[cells[picked]];
    label(10, 124, GOLD, ui_name(content_item(item->base_id)->name));
    label(10, 138, MUTE, ui_name(content_rarity(item->rarity)->name));
    button(130, 124, 118, 26, amount == 2 ? "Biztosan?" : "Szedd szét", true);
}

static void crush(Hero *h)
{
    Item *item = &h->bag[cells[picked]];
    if (item->rarity >= RARITY_RARE && amount != 2) // Ritkánál rákérdez
    {
        amount = 2;
        return;
    }
    Salvage got;
    craft_salvage(&craft_rng, &craft_mine, item, &got);
    *item = (Item){ 0 };
    feed_from("Szétszedve");
    int at = 0;
    message[0] = 0;
    for (int k = 0; got.mats[k]; k++)
    {
        feed_add(craft_kind_name(got.mats[k]), got.counts[k], OVER_GREEN);
        if (at < (int)sizeof(message) - 1)
            at += snprintf(message + at, sizeof(message) - at, "%s%d %s", k ? ", " : "+", got.counts[k], craft_kind_name(got.mats[k]));
    }
    if (got.recipe >= 0)
        snprintf(message, sizeof(message), "Rájöttél: %s!", ui_name(craft_recipe_name(craft_recipe(craft_mine.prof, got.recipe))));
    if (!message[0])
        snprintf(message, sizeof(message), "Tele vagy ilyen anyaggal");
    sfx_play(SFX_HIT, 0);
    picked = -1;
    amount = 1;
}

// --- Két mesterség és a szakosodás -------------------------------------------

#define ARTS_Y 70
#define ART_H  22

void craft_star(int x, int y) { icon(ICON_PROF + craft_mine.prof - 1, RAMP_GOLD, x, y, false); }

static void plate(int x, int y, int w, int h, int color) // Sima, hogy két sor szöveg is elférjen
{
    ui_fill(x, y, w, h, color);
    ui_outline(x, y, w, h, UI_INK);
}

static void draw_arts(void)
{
    char text[64];
    for (int k = 0; k < 2; k++)
    {
        bool front = k == craft_mine.side;
        int prof = front ? craft_mine.prof : trades_mine.side_prof, skill = front ? craft_mine.skill : trades_mine.side_skill;
        int x = 4 + k * 125;
        plate(x, TOP, 123, 26, front ? DEEP : SLATE);
        if (!prof)
        {
            label(x + 6, TOP + 3, PAPER, "Nincs mellék");
            label(x + 6, TOP + 13, MUTE, "Bármelyik mester ad");
            continue;
        }
        icon(ICON_PROF + prof - 1, RAMP_SKIN + 1, x + 4, TOP + 5, false);
        label(x + 24, TOP + 3, front ? MINT : PAPER, craft_prof_name(prof));
        snprintf(text, sizeof(text), "%s  %d / %d", k ? "Mellék" : "Fő", skill, k ? SIDE_CAP : SKILL_CAP);
        label(x + 24, TOP + 13, GOLD, text);
    }
    int left = tree_free(&trades_mine, &craft_mine);
    for (int row = 0; row < TREE_ROWS; row++)
    {
        int y = ARTS_Y + row * ART_H, have = trades_mine.tree[craft_mine.side][row];
        plate(4, y, 248, ART_H - 1, INK);
        label(10, y, have ? GOLD : PAPER, tree_name(craft_mine.prof, row));
        label(10, y + 10, MUTE, tree_text(craft_mine.prof, row));
        for (int k = 0; k < TREE_MAX; k++)
        {
            ui_fill(150 + k * 11, y + 3, 9, 6, UI_WHITE);
            ui_fill(151 + k * 11, y + 4, 7, 4, k < have ? GOLD : SLATE);
        }
        button(224, y + 2, 25, ART_H - 5, "+", left && have < TREE_MAX);
    }
    snprintf(text, sizeof(text), "Szabad pont: %d", left);
    label(10, 142, left ? MINT : MUTE, text);
    snprintf(text, sizeof(text), "Újrakezdem: %d garas", TREE_RESET);
    bool spent = trades_mine.tree[craft_mine.side][0] || trades_mine.tree[craft_mine.side][1] || trades_mine.tree[craft_mine.side][2];
    button(112, 138, 140, 18, amount == 2 ? "Biztosan?" : text, spent);
}

static void touch_arts(int x, int y)
{
    int row = (y - ARTS_Y) / ART_H;
    bool was_sure = amount == 2;
    amount = 1;
    if (y < ARTS_Y - 1)
    {
        if ((x >= 128) != craft_mine.side && trades_mine.side_prof)
        {
            trades_swap(&trades_mine, &craft_mine);
            first_row = recipe = 0;
        }
    }
    else if (y >= ARTS_Y && row < TREE_ROWS)
    {
        if (x >= 215 && tree_add(&trades_mine, &craft_mine, row))
            sfx_play(SFX_BLESS, 0);
        else if (x >= 215 && !tree_free(&trades_mine, &craft_mine))
            tell("Minden 25. szint ad egy pontot");
    }
    else if (y >= 137 && x >= 112)
    {
        const uint8_t *tree = trades_mine.tree[craft_mine.side];
        if (!tree[0] && !tree[1] && !tree[2])
            return;
        if (net_party()->rewards[net_local_slot()].garas < TREE_RESET || net_craft_busy())
            tell(net_craft_busy() ? "Várj egy kicsit" : "Nincs elég garas");
        else if (!was_sure)
            amount = 2;
        else
        {
            net_craft_action(PAY, TREE_RESET, 0);
            tree_reset(&trades_mine, &craft_mine);
        }
    }
}

// --- Ajándék -----------------------------------------------------------------

static void draw_gift(const Hero *h)
{
    static const char *kinds[] = { "Tárgyak", "Anyagok", "Készlet" };
    for (int k = 0; k < 3; k++)
    {
        card(3 + k * 83, 23, 82, 17, k == gift_kind ? DEEP : SLATE);
        ui_text_center(44 + k * 83, 27, kinds[k], k == gift_kind ? MINT : PAPER, false);
    }
    fill_cells(h);
    draw_cells(h);
    card(3, 119, 250, 36, INK);
    char text[32];
    if (picked < 0)
    {
        label(10, 132, MUTE, cell_count ? "Mit adsz neki?" : "Ebből nincs semmid");
        return;
    }
    if (item_cells())
    {
        const Item *item = &h->bag[cells[picked]];
        label(10, 124, GOLD, ui_name(content_item(item->base_id)->name));
        label(10, 138, MUTE, ui_name(content_rarity(item->rarity)->name));
    }
    else
    {
        label(10, 124, GOLD, craft_kind_name(cells[picked]));
        snprintf(text, sizeof(text), "%d db", amount);
        button(8, 135, 24, 17, "-", amount > 1);
        ui_text_center(56, 138, text, PAPER, false);
        button(80, 135, 24, 17, "+", amount < craft_have(&craft_mine, cells[picked]));
    }
    button(130, 124, 118, 26, "Odaadom", !net_craft_busy());
}

static void touch_gift(Hero *h, int x, int y)
{
    int have = picked >= 0 && !item_cells() ? craft_have(&craft_mine, cells[picked]) : 1;
    if (y < 41)
    {
        gift_kind = fx_clamp((x - 3) / 83, 0, 2);
        cell_page = 0;
        picked = -1;
    }
    else if (y < 119)
    {
        picked = cell_at(x, y);
        amount = 1;
    }
    else if (picked < 0)
        return;
    else if (!item_cells() && inside(x, y, 3, 132, 45, 24))
        amount -= amount > 1;
    else if (!item_cells() && inside(x, y, 68, 132, 50, 24))
        amount += amount < have && amount < GIFT_MAX;
    else if (x >= 130)
    {
        if (!net_party()->players[gift_to].id || net_craft_busy())
            tell("Várj egy kicsit");
        else if (item_cells())
        {
            Item *item = &h->bag[cells[picked]];
            if (net_give(item, gift_to))
            {
                *item = (Item){ 0 };
                tell("Odaadtad");
                picked = -1;
            }
        }
        else if (craft_take(&craft_mine, cells[picked], amount))
        {
            net_craft_action(GIFT, cells[picked], gift_to | amount << 2);
            tell("Odaadtad");
            picked = -1;
        }
        amount = 1;
    }
}

// --- Vezérlés ----------------------------------------------------------------

void craft_panel_touch(Hero *h, int x, int y)
{
    change();
    if (page == PAGE_GAME)
        return;
    if (page == PAGE_GIFT)
    {
        fill_cells(h);
        touch_gift(h, x, y);
        return;
    }
    if (y < 41)
    {
        craft_panel_open(fx_clamp((x - 3) / (250 / tab_count()), 0, tab_count() - 1));
        return;
    }
    if (page < PAGE_TABS)
        fill_cells(h);
    int kind = picked >= 0 && page != PAGE_CRUSH ? cells[picked] : 0;
    switch (page)
    {
        case PAGE_RECIPES:
        {
            int n = craft_mine.prof ? craft_recipe_count(craft_mine.prof) : 0, row = (y - TOP) / ROW_H;
            if (x >= 228)
            {
                int to = first_row + (y < TOP + 57 ? -ROWS : ROWS);
                first_row = to < 0 ? 0 : to < n ? to : first_row;
            }
            else if (row >= 0 && row < ROWS && craft_knows(&craft_mine, first_row + row) && first_row + row < n)
            {
                open_recipe(first_row + row);
            }
            break;
        }
        case PAGE_DETAIL: case PAGE_RESULT:
            if (page == PAGE_DETAIL && craft_recipe(craft_mine.prof, recipe)->out == OUT_ITEM)
            {
                touch_build(h, x, y);
                break;
            }
            if (page == PAGE_DETAIL && spiced(craft_recipe(craft_mine.prof, recipe)))
            {
                touch_brew(h, x, y);
                break;
            }
            if (y >= 126 && x < 76)
                page = PAGE_RECIPES;
            else if (y >= 126)
            {
                if (page == PAGE_RESULT && cannot(h, craft_recipe(craft_mine.prof, recipe)))
                    page = PAGE_DETAIL;
                else
                    start_game(h);
            }
            break;
        case PAGE_MATS:
            if (y < 128)
                picked = cell_at(x, y);
            else if (kind >= MAT_SCROLL && x >= 182)
                read_recipe(kind);
            break;
        case PAGE_GOODS:
            if (y < 107)
                picked = cell_at(x, y);
            else if (picked < 0 || y < 132)
                break;
            else if (wearable(kind))
            {
                page = PAGE_SLOTS;
                amount = 0;
            }
            else if (x >= 128)
                craft_mine.quick = kind == PLAIN ? 0 : kind - GOOD_BASE;
            else if (kind != PLAIN)
            {
                craft_use(h, kind - GOOD_BASE);
                if (!craft_have(&craft_mine, kind))
                    picked = -1;
            }
            break;
        case PAGE_SLOTS:
            if (y >= 128 && x < 76)
                craft_panel_open(PAGE_GOODS);
            else if (y >= 128 && x >= 184)
                put_on(h);
            else if (y >= 67 && y < 129)
            {
                int s = (y - 67) / 31 * 4 + fx_clamp((x - 3) / 63, 0, 3);
                Item copy = h->equipment[s];
                amount = craft_enchant(&copy, kind - GOOD_BASE) ? s + 1 : 0;
                if (!amount)
                    tell("Erre nem fér rá");
            }
            break;
        case PAGE_TRY:
            touch_try(x, y);
            break;
        case PAGE_ARTS:
            touch_arts(x, y);
            break;
        case PAGE_CRUSH:
            if (y < 119)
            {
                picked = cell_at(x, y);
                amount = 1;
            }
            else if (picked >= 0 && x >= 130)
                crush(h);
            break;
    }
}

void craft_panel_update(Hero *h, const Input *input)
{
    if (page != PAGE_GAME)
        return;
    if (h->fighter.hp < game_hp || !craft_game_running())
    {
        craft_panel_leave();
        page = PAGE_DETAIL;
        tell("Megzavartak, az anyag megmaradt");
        change();
        return;
    }
    game_hp = h->fighter.hp;
    int points = craft_game_update(input->touching, input->pressed & KEY_TOUCH, input->touch_x, input->touch_y);
    if (points >= 0)
        finish(h, points);
}

void craft_panel_draw(const Hero *h)
{
    if (page == PAGE_GAME)
    {
        craft_game_draw();
        return;
    }
    if (page != PAGE_GIFT)
        draw_page_tabs();
    switch (page)
    {
        case PAGE_RECIPES: draw_recipes(); break;
        case PAGE_DETAIL:  draw_detail(h); break;
        case PAGE_RESULT:  draw_result(); break;
        case PAGE_MATS:    draw_mats(h); break;
        case PAGE_GOODS:   draw_goods(h); break;
        case PAGE_SLOTS:   draw_slots(h); break;
        case PAGE_TRY:     draw_try(h); break;
        case PAGE_CRUSH:   draw_crush(h); break;
        case PAGE_ARTS:    draw_arts(); break;
        case PAGE_GIFT:    draw_gift(h); break;
    }
}
