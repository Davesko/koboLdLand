#include "market.h"

#include <nds.h>
#include <stdio.h>

#include "bag.h"
#include "flock.h"
#include "menu_style.h"
#include "paint.h"
#include "panel.h"
#include "pets.h"
#include "sfx.h"
#include "stable.h"
#include "story.h"

#define COLUMNS 5
#define CELL_W  49
#define CELL_H  37
#define POT_H 25
#define GRID_X  5
#define GRID_Y  23
#define ROW_H   11
#define LIST_Y  39
#define BUTTON_Y 131

static int open = -1, chosen;
static bool flock; // Az istállóban a kísérők lapja
static Item stock[SHOP_SLOTS];

static bool shop(void) { return open < SHOP_COUNT; }
static bool paints(void) { return open == MARKET_PAINT; } // A cellák a festékek 1-től

void market_open(int kind)
{
    open = kind;
    chosen = 0;
    if (shop())
        for (int i = 0; i < SHOP_SLOTS; i++)
            stock[i] = shop_item(kind, i);
    panel_changed();
}

bool market_shown(void) { return open >= 0; }

bool market_close(void)
{
    bool was = open >= 0;
    open = -1;
    return was;
}

static int animal(void)
{
    return flock ? PET_BYTE(0, chosen + 1) : PET_BYTE(chosen + 1, 0);
}

int market_preview(void)
{
    return market_shown() && !shop() && !paints() ? animal() : 0;
}

static int purse(void) { return net_party()->rewards[net_local_slot()].garas; }

static void buy(const Hero *hero)
{
    const Item *item = &stock[chosen];
    int room = 0;
    for (int i = 0; i < hero->bag_size; i++)
        room += !hero->bag[i].base_id;
    if (!item->base_id)
        return;
    if (item->level > hero->progress.level)
        panel_notice("Ehhez még fejlődnöd kell");
    else if (purse() < shop_price(item))
        panel_notice("Nincs elég garas");
    else if (!room)
        panel_notice("Tele a táska");
    else if (!net_craft_busy())
    {
        net_craft_action(BUY, open, chosen);
        sfx_play(SFX_READY, 0);
        panel_notice("Megvetted, a táskádban van");
    }
}

static void buy_paint(void)
{
    const PaintDef *paint = &paint_defs[chosen + 1];
    if (!paint->price)
        panel_notice("Ezt csak szörnyből lehet kirázni");
    else if (purse() < paint->price)
        panel_notice("Nincs elég garas");
    else if (paint_mine.stock[chosen + 1] > PAINT_MAX - PAINT_JAR)
        panel_notice("Ebből már nem fér több");
    else if (!net_craft_busy())
    {
        net_craft_action(PAY, paint->price, 0);
        paint_add(chosen + 1, PAINT_JAR);
        sfx_play(SFX_READY, 0);
    }
}

static void press(Hero *hero)
{
    if (shop())
        buy(hero);
    else if (paints())
        buy_paint();
    else if (stable_owns(animal()))
        stable_choose(hero, animal());
    else if (open == MARKET_PETS)
        panel_notice(stable_adopt(hero, purse(), animal()));
    else
        panel_notice("Ubul árulja, Alsókorty főterén");
    panel_changed();
}

// Hátasok, kísérők, és a harmadik lap: a szelídített társak listája.
static void turn(int page)
{
    flock = page == 1;
    if (page > 1)
    {
        market_close();
        flock_open();
    }
}

void market_touch(Hero *hero, int x, int y)
{
    panel_changed();
    if (y >= BUTTON_Y)
    {
        if (x < 82)
            market_close();
        else
            press(hero);
        return;
    }
    if (paints())
    {
        int column = (x - GRID_X) / CELL_W, line = (y - GRID_Y) / POT_H;
        if (x >= GRID_X && y >= GRID_Y && column < COLUMNS && line < 3)
            chosen = line * COLUMNS + column;
        return;
    }
    if (shop())
    {
        int column = (x - GRID_X) / CELL_W, row = (y - GRID_Y) / CELL_H;
        if (x >= GRID_X && y >= GRID_Y && column < COLUMNS && row < SHOP_SLOTS / COLUMNS)
            chosen = row * COLUMNS + column;
        return;
    }
    if (y < LIST_Y)
    {
        turn(x / 86);
        chosen = 0;
    }
    else if (y < LIST_Y + ROW_H * MOUNT_COUNT)
        chosen = (y - LIST_Y) / ROW_H;
}

void market_key(Hero *hero, const Input *input)
{
    bool grid = shop() || paints();
    int count = paints() ? PAINT_COLORS - 1 : shop() ? SHOP_SLOTS : flock ? PET_COUNT : MOUNT_COUNT;
    int down = grid ? COLUMNS : 1;
    int step = (input->pressed & KEY_DOWN ? down : 0) - (input->pressed & KEY_UP ? down : 0);
    if (grid)
        step += !!(input->pressed & KEY_RIGHT) - !!(input->pressed & KEY_LEFT);
    else if (input->pressed & (KEY_LEFT | KEY_RIGHT))
    {
        turn(flock + (input->pressed & KEY_RIGHT ? 1 : -1));
        panel_changed();
        return;
    }
    if (step)
    {
        chosen = (chosen + step + count) % count;
        panel_changed();
    }
    if (input->pressed & KEY_A)
        press(hero);
}

static void button(const char *text, bool enabled)
{
    card(5, BUTTON_Y, 74, 23, SLATE);
    ui_text_center(42, BUTTON_Y + 6, "B   Vissza", PAPER, false);
    card(82, BUTTON_Y, 169, 23, enabled ? GOLD : SLATE);
    ui_text_center(166, BUTTON_Y + 6, text, enabled ? NIGHT : MUTE, false);
}

static void draw_shop(const Hero *hero)
{
    char text[64];
    for (int i = 0; i < SHOP_SLOTS; i++)
    {
        const Item *item = &stock[i];
        int x = GRID_X + i % COLUMNS * CELL_W, y = GRID_Y + i / COLUMNS * CELL_H;
        card(x, y, CELL_W - 1, CELL_H - 1, i == chosen ? DEEP : INK);
        if (!item->base_id)
            continue;
        bool young = item->level > hero->progress.level;
        bag_icon(item, x + 4, y + 1);
        snprintf(text, sizeof(text), "%d", item->level);
        ui_text(x + 31, y + 6, text, young ? UI_RED : UI_GREEN, true);
        snprintf(text, sizeof(text), "%d", shop_price(item));
        ui_text_center(x + 24, y + 24, text, shop_price(item) <= purse() ? UI_GOLD : UI_RED, true);
        if (young)
            ui_darken(x + 4, y + 4, 24, 20);
    }
    const Item *item = &stock[chosen];
    card(5, 98, 246, 32, INK);
    if (!item->base_id)
        return;
    const ItemDef *def = content_item(item->base_id);
    Stats gives = { 0 };
    item_add_stats(item, &gives);
    label(11, 103, GOLD, ui_name(def->name));
    snprintf(text, sizeof(text), "%d. szinttől", hero_item_level(item));
    label(244 - ui_text_width(text), 103, item->level > hero->progress.level ? ROSE : MINT, text);
    snprintf(text, sizeof(text), "Támadás %d   Páncél %d", gives.value[STAT_ATTACK], gives.value[STAT_ARMOR]);
    const Perk *effect=weapon_perk(item->base_id);
    if(effect->text && item->base_id>=ITEM_RIME)
        snprintf(text,sizeof(text),"%d ATK  %s",gives.value[STAT_ATTACK],effect->text);
    label(11, 116, PAPER, text);
    bool mine = class_can_use(content_class(hero->progress.class_id), def);
    const char *fit = mine ? "neked való" : "más kasztnak";
    if(ui_text_width(text)+ui_text_width(fit)<230)
        label(244 - ui_text_width(fit), 116, mine ? MINT : MUTE, fit);
    snprintf(text, sizeof(text), "A   Megveszem: %d garas", shop_price(item));
    button(text, item->level <= hero->progress.level && shop_price(item) <= purse());
}

static void draw_paints(void)
{
    char text[48];
    for (int i = 0; i < PAINT_COLORS - 1; i++)
    {
        const PaintDef *paint = &paint_defs[i + 1];
        int x = GRID_X + i % COLUMNS * CELL_W, y = GRID_Y + i / COLUMNS * POT_H;
        ui_color(UI_RAMP(RAMP_FREE, i + 1), paint->color);
        ui_fill(x, y, CELL_W - 1, POT_H - 1, i == chosen ? DEEP : INK);
        ui_outline(x, y, CELL_W - 1, POT_H - 1, i == chosen ? GOLD : UI_INK);
        ui_fill(x + 3, y + 3, CELL_W - 7, 8, UI_RAMP(RAMP_FREE, i + 1));
        snprintf(text, sizeof(text), "%d", paint->price);
        ui_text_center(x + CELL_W / 2, y + 12, paint->price ? text : "-", purse() >= paint->price ? GOLD : ROSE, false);
    }
    const PaintDef *paint = &paint_defs[chosen + 1];
    card(5, 98, 246, 32, INK);
    label(11, 103, GOLD, paint->name);
    snprintf(text, sizeof(text), "Van: %d képpontra elég", paint_mine.stock[chosen + 1]);
    label(244 - ui_text_width(text), 103, MINT, text);
    snprintf(text, sizeof(text), "Egy tégely %d képpontra elég.", PAINT_JAR);
    label(11, 116, MUTE, paint->price ? text : "Nem árulom. Szörnyekben terem.");
    snprintf(text, sizeof(text), "A   Egy tégely: %d garas", paint->price);
    button(paint->price ? text : "Csak zsákmány", paint->price && purse() >= paint->price);
}

static void draw_stable(const Hero *hero)
{
    char text[64];
    static const char *const tabs[] = { "Hátasok", "Kísérők", "Szelídek" };
    for (int i = 0; i < 3; i++)
    {
        card(5 + i * 82, 21, 82, 17, i == flock ? DEEP : SLATE);
        ui_text_center(46 + i * 82, 24, tabs[i], i == flock ? MINT : PAPER, false);
    }
    int count = flock ? PET_COUNT : MOUNT_COUNT;
    for (int i = 0; i < count; i++)
    {
        int id = flock ? PET_BYTE(0, i + 1) : PET_BYTE(i + 1, 0), y = LIST_Y + i * ROW_H;
        const char *name = flock ? pet_def(i + 1)->name : mount_def(i + 1)->name;
        bool owned = stable_owns(id), used = i + 1 == (flock ? stable_mine.pet : stable_mine.mount);
        ui_fill(5, y, 246, ROW_H - 1, i == chosen ? DEEP : INK);
        label(10, y + 1, owned ? MINT : PAPER, name);
        if (!flock && mount_def(i + 1)->flies)
            label(116, y + 1, BLUE, "repül");
        snprintf(text, sizeof(text), "%d. szint", stable_level(id));
        label(152, y + 1, hero->progress.level >= stable_level(id) ? MUTE : ROSE, text);
        snprintf(text, sizeof(text), "%d", stable_price(id));
        const char *state = !owned ? text : used ? flock ? "Veled van" : "Ezen ülsz" : "Megvan";
        label(247 - ui_text_width(state), y + 1, !owned ? purse() < stable_price(id) ? ROSE : GOLD : used ? GOLD : MINT,
              state);
    }
    int id = animal();
    label(9, 120, PAPER, flock ? pet_def(chosen + 1)->text : mount_def(chosen + 1)->text);
    if (!stable_owns(id))
    {
        bool able = open == MARKET_PETS && purse() >= stable_price(id)
                    && (hero->progress.level >= stable_level(id) || story_trial());
        snprintf(text, sizeof(text), "A   Megveszem: %d garas", stable_price(id));
        button(open == MARKET_PETS ? text : "Alsókorty főterén kapható", able);
    }
    else if (flock)
        button(stable_mine.pet == chosen + 1 ? "A   Pihenjen" : "A   Jöjjön velem", true);
    else
        button("A   Ezt nyergelem", stable_mine.mount != chosen + 1);
}

void market_draw(const Hero *hero)
{
    char text[32];
    wood(0, 156);
    label(9, 8, GOLD, shop() ? shop_name(open) : paints() ? "Pacás Pista festékei" : open == MARKET_PETS ? "Nyihaha és Társa" : "Állataim");
    snprintf(text, sizeof(text), "%d garas", purse());
    label(246 - ui_text_width(text), 8, PAPER, text);
    if (paints())
        draw_paints();
    else if (shop())
        draw_shop(hero);
    else
        draw_stable(hero);
}
