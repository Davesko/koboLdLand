#include "chest.h"

#include <stdio.h>
#include <string.h>

#include "autosave.h"
#include "bag.h"
#include "menu_style.h"
#include "save.h"

#define CELL    17
#define COLUMNS 5
#define GRID_Y  16
#define CHEST_X 3
#define BAG_X   168
#define MID_X   91
#define MID_W   74
#define NOTHING (-1)

static int selected = NOTHING; // 0-39: a láda, CHEST_SIZE-tól a táska
static const char *notice;
static bool changed;

void chest_changed(void) { changed = true; }

bool chest_open(void)
{
    selected = NOTHING;
    notice = NULL;
    changed = true;
    return save_chest_ok();
}

static Item *place(Hero *hero, int index)
{
    return index < CHEST_SIZE ? &save_chest()[index] : &hero->bag[index - CHEST_SIZE];
}

static int cell_at(const Hero *hero, int x, int y)
{
    int row = (y - GRID_Y) / CELL;
    if (y < GRID_Y || row >= CHEST_SIZE / COLUMNS)
        return NOTHING;
    if (x >= CHEST_X && x < CHEST_X + COLUMNS * CELL)
        return row * COLUMNS + (x - CHEST_X) / CELL;
    int index = row * COLUMNS + (x - BAG_X) / CELL;
    if (x >= BAG_X && x < BAG_X + COLUMNS * CELL && index < hero->bag_size)
        return CHEST_SIZE + index;
    return NOTHING;
}

static int free_art(void)
{
    uint32_t used = 0;
    for (int i = 0; i < CHEST_SIZE; i++)
        used |= 1u << item_paint(&save_chest()[i]);
    for (int i = 1; i <= CHEST_ART; i++)
        if (!(used >> i & 1))
            return i;
    return 0;
}

// A festett tárgy a rajzával együtt költözik. Hamis, ha annak már nincs hely.
static bool move_art(const Hero *hero, Item *item, bool in)
{
    int from = item_paint(item);
    if (!from)
        return true;
    int to = in ? free_art() : paint_free(hero->equipment, hero->bag, hero->bag_size);
    if (!to)
        return false;
    if (in)
        memcpy(save_chest_art(to - 1), paint_mine.art[from - 1], PAINT_BYTES);
    else
        memcpy(paint_mine.art[to - 1], save_chest_art(from - 1), PAINT_BYTES);
    item->affixes[EXTRA_PAINT].extra = to;
    return true;
}

static void carry_over(Hero *hero)
{
    bool in = selected >= CHEST_SIZE;
    int from = in ? 0 : CHEST_SIZE, count = in ? CHEST_SIZE : hero->bag_size;
    for (int i = from; i < from + count; i++)
    {
        if (place(hero, i)->base_id)
            continue;
        Item item = *place(hero, selected);
        if (!move_art(hero, &item, in))
        {
            notice = "Sok a festett!";
            return;
        }
        *place(hero, i) = item;
        *place(hero, selected) = (Item){ 0 };
        selected = NOTHING;
        // Előbb az íródik ki, ahová került: ha közben elmegy az áram, inkább
        // legyen kettő, mint egy se.
        bool ok = !in || save_chest_write();
        autosave_now(hero);
        if (!in)
            ok = save_chest_write();
        if (!ok && save_ready())
            notice = "Nem ment!";
        return;
    }
    notice = in ? "Tele a láda." : "Tele a táska.";
}

void chest_touch(Hero *hero, int x, int y)
{
    changed = true;
    notice = NULL;
    int cell = cell_at(hero, x, y);
    bool button = x >= MID_X && x < MID_X + MID_W && y >= 128;
    if (selected != NOTHING && (button || cell == selected))
        carry_over(hero);
    else if (cell != NOTHING)
        selected = place(hero, cell)->base_id ? cell : NOTHING;
}

static void draw_cell(const Item *item, int x, int y, bool on)
{
    ui_fill(x, y, CELL - 1, CELL - 1, item->base_id ? SLATE : INK);
    if (item->base_id)
        bag_icon_small(item, x, y);
    if (on)
        ui_outline(x - 1, y - 1, CELL + 1, CELL + 1, GOLD);
    else if (item->base_id && item->rarity)
        ui_outline(x, y, CELL - 1, CELL - 1, UI_RAMP(RAMP_RARITY + item->rarity, 2));
}

// Szóköznél tördelve. A következő sor helyét adja vissza.
static int wrap(int y, const char *text, int color)
{
    char line[40];
    snprintf(line, sizeof(line), "%s", text);
    char *space = ui_text_width(line) > MID_W - 10 ? strrchr(line, ' ') : NULL;
    if (space)
        *space = 0;
    label(MID_X + 5, y, color, line);
    if (space)
        label(MID_X + 5, y + 11, color, space + 1);
    return y + (space ? 22 : 11);
}

static void draw_info(const Item *item)
{
    static const struct { uint8_t stat; const char *name; } shown[] = {
        { STAT_ATTACK, "támadás" }, { STAT_ARMOR, "páncél" }, { STAT_STR, "erő" }, { STAT_AGI, "ügy." },
        { STAT_INT, "ész" }, { STAT_STA, "kitartás" }, { STAT_HP, "élet" }, { STAT_MANA, "füst" },
    };
    char text[32];
    Stats stats = { 0 };
    item_add_stats(item, &stats);
    bag_icon(item, MID_X + 25, 20);
    int y = wrap(49, ui_name(content_item(item->base_id)->name), PAPER);
    snprintf(text, sizeof(text), "%d. szintű", item->level);
    label(MID_X + 5, y, MUTE, text);
    y += 11;
    for (unsigned i = 0; i < sizeof(shown) / sizeof(shown[0]) && y < 118; i++)
    {
        if (!stats.value[shown[i].stat])
            continue;
        snprintf(text, sizeof(text), "+%d %s", stats.value[shown[i].stat], shown[i].name);
        label(MID_X + 5, y, MINT, text);
        y += 11;
    }
}

void chest_draw(const Hero *hero)
{
    if (!changed)
        return;
    changed = false;
    const Item *chest = save_chest();
    int in_chest = 0, in_bag = 0;
    char text[24];
    for (int i = 0; i < CHEST_SIZE; i++)
        in_chest += chest[i].base_id != 0;
    for (int i = 0; i < hero->bag_size; i++)
        in_bag += hero->bag[i].base_id != 0;

    wood(0, 156);
    snprintf(text, sizeof(text), "Láda %d / %d", in_chest, CHEST_SIZE);
    label(CHEST_X + 1, 5, GOLD, text);
    snprintf(text, sizeof(text), "Táska %d / %d", in_bag, hero->bag_size);
    label(BAG_X + 1, 5, PAPER, text);
    for (int i = 0; i < CHEST_SIZE; i++)
        draw_cell(&chest[i], CHEST_X + i % COLUMNS * CELL, GRID_Y + i / COLUMNS * CELL, selected == i);
    for (int i = 0; i < hero->bag_size; i++)
        draw_cell(&hero->bag[i], BAG_X + i % COLUMNS * CELL, GRID_Y + i / COLUMNS * CELL,
                  selected == CHEST_SIZE + i);

    card(MID_X, GRID_Y, MID_W, 110, INK);
    const Item *item = selected == NOTHING ? NULL
                       : selected < CHEST_SIZE ? &chest[selected] : &hero->bag[selected - CHEST_SIZE];
    if (item && item->base_id)
        draw_info(item);
    else
    {
        label(MID_X + 5, 32, notice ? ROSE : MUTE, notice ? notice : "Minden saját");
        if (!notice)
        {
            label(MID_X + 5, 43, MUTE, "koboldod");
            label(MID_X + 5, 54, MUTE, "eléri. Bökj");
            label(MID_X + 5, 65, MUTE, "egy tárgyra!");
        }
        item = NULL;
    }
    card(MID_X, 129, MID_W, 23, item ? GOLD : INK);
    ui_text_center(MID_X + MID_W / 2, 135, !item ? "-" : selected < CHEST_SIZE ? "Kiveszem" : "Berakom",
                   item ? NIGHT : MUTE, false);
}
