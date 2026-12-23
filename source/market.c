#include "market.h"

#include <nds.h>
#include <stdio.h>

#include "bag.h"
#include "craft_panel.h"
#include "feed.h"
#include "flock.h"
#include "menu_style.h"
#include "paint.h"
#include "panel.h"
#include "pets.h"
#include "pocket.h"
#include "sfx.h"
#include "stable.h"
#include "story.h"

#define COLUMNS 5
#define CELL_W  49
#define SHOP_COLUMNS 6 // A pulton tárgyak, a végén egy nagyobb táska
#define SHOP_W  41
#define CELL_H  37
#define POT_H 25
#define GRID_X  5
#define GRID_Y  23
#define ROW_H   11
#define LIST_Y  39
#define BUTTON_Y 131
#define CHIP_X 124
#define CHIP_W 62
#define BAG_COLUMNS 10
#define BAG_W 24
#define BAG_ROW 18

static int open = -1, chosen;
static bool selling, sure; // Az Eladás lap. sure: ritka tárgyat kétszer kell megnyomni
static bool flock; // Az istállóban a kísérők lapja
static Item stock[SHOP_SLOTS];

static bool shop(void) { return !selling && open < SHOP_COUNT; }
static bool paints(void) { return !selling && open == MARKET_PAINT; } // A cellák a festékek 1-től

void market_open(int kind)
{
    open = kind;
    chosen = 0;
    selling = sure = false;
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
    return market_shown() && !selling && !shop() && !paints() ? animal() : 0;
}

static int purse(void) { return net_party()->rewards[net_local_slot()].garas; }

// Minden boltban kapható a következő méretű táska. A szabó receptje ugyanezt adja olcsóbban.
static const struct { uint8_t size; uint16_t price; const char *name; } sacks[] = {
    { 25, 200, "Toldott batyu" }, { 30, 700, "Kétfülű iszák" }, { 35, 2000, "Málhás hátizsák" }, { 40, 5000, "Feneketlen hátizsák" },
};
_Static_assert(BAG_MAX == 40, "A legnagyobb táska a mentésbe is belefér");

static int next_sack(const Hero *hero)
{
    for (unsigned i = 0; i < sizeof(sacks) / sizeof(sacks[0]); i++)
        if (sacks[i].size > hero->bag_size)
            return i;
    return -1;
}

static bool sack_chosen(void) { return shop() && chosen == SHOP_SLOTS; }

static void buy_sack(Hero *hero)
{
    static char text[48];
    int k = next_sack(hero);
    if (k < 0)
        panel_notice("Ennél nagyobbat nem varrnak");
    else if (purse() < sacks[k].price)
        panel_notice("Nincs elég garas");
    else if (!net_craft_busy())
    {
        net_craft_action(PAY, sacks[k].price & 255, sacks[k].price >> 8);
        hero->bag_size = sacks[k].size;
        feed_from(shop_name(open));
        feed_add(sacks[k].name, 1, OVER_GOLD);
        sfx_play(SFX_BLESS, 0);
        snprintf(text, sizeof(text), "Új táska: már %d hely van benne", sacks[k].size);
        panel_notice(text);
    }
}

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
        feed_from(shop_name(open));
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

// Az istálló kivételével mindenki vesz: a táska tárgyait egyenként, a limlomot egyben.
static bool buyer(void) { return open != MARKET_STABLE; }

static void swap(void)
{
    if (!buyer())
        return;
    selling = !selling;
    sure = false;
    chosen = 0;
    panel_changed();
}

static void sell(Hero *hero)
{
    Item *item = &hero->bag[chosen];
    if (!item->base_id || net_craft_busy())
        return;
    if (item->rarity >= RARITY_RARE && !sure)
    {
        sure = true;
        return;
    }
    int price = item_value(item);
    net_craft_action(SELL, price & 255, price >> 8);
    hero_drop(hero, chosen);
    sure = false;
    sfx_play(SFX_READY, 0);
}

static void sell_junk(void)
{
    int price = pocket_value();
    if (!price || net_craft_busy())
        return;
    if (price > 65535)
        price = 65535;
    net_craft_action(SELL, price & 255, price >> 8);
    pocket_empty();
    sfx_play(SFX_READY, 0);
    panel_changed();
}

static void press(Hero *hero)
{
    if (selling)
    {
        sell(hero);
        panel_changed();
        return;
    }
    if (sack_chosen())
        buy_sack(hero);
    else if (shop())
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
    if (y < 20 && x >= CHIP_X && x < CHIP_X + CHIP_W)
    {
        swap();
        return;
    }
    if (selling)
    {
        int column = (x - 8) / BAG_W, row = (y - GRID_Y) / BAG_ROW;
        if (y >= BUTTON_Y && x < 58)
            market_close();
        else if (y >= BUTTON_Y && x < 150)
            sell_junk();
        else if (y >= BUTTON_Y)
            press(hero);
        else if (x >= 8 && y >= GRID_Y && column < BAG_COLUMNS && row * BAG_COLUMNS + column < hero->bag_size)
        {
            chosen = row * BAG_COLUMNS + column;
            sure = false;
        }
        return;
    }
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
        int column = (x - GRID_X) / SHOP_W, row = (y - GRID_Y) / CELL_H;
        if (x >= GRID_X && y >= GRID_Y && column < SHOP_COLUMNS && row * SHOP_COLUMNS + column <= SHOP_SLOTS)
            chosen = row * SHOP_COLUMNS + column;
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
    if (input->pressed & KEY_Y)
        swap();
    if (selling && input->pressed & KEY_X)
        sell_junk();
    bool grid = selling || shop() || paints();
    int count = selling ? hero->bag_size : paints() ? PAINT_COLORS - 1 : shop() ? SHOP_SLOTS + 1 : flock ? PET_COUNT : MOUNT_COUNT;
    int down = selling ? BAG_COLUMNS : shop() ? SHOP_COLUMNS : grid ? COLUMNS : 1;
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
        sure = false;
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

static void draw_sack(const Hero *hero)
{
    char text[64];
    int k = next_sack(hero);
    if (k < 0)
    {
        label(11, 103, GOLD, "Nagyobb táska");
        label(11, 116, MUTE, "A tiédnél nagyobbat nem varrnak.");
        button("Elfogyott", false);
        return;
    }
    label(11, 103, GOLD, sacks[k].name);
    snprintf(text, sizeof(text), "%d helyes, a tiéd most %d helyes.", sacks[k].size, hero->bag_size);
    label(11, 116, PAPER, text);
    snprintf(text, sizeof(text), "A   Megveszem: %d garas", sacks[k].price);
    button(text, purse() >= sacks[k].price);
}

// "Támadás 12 (+3)": zárójelben, mennyivel több vagy kevesebb a viseltnél.
static int offer_stat(const Hero *hero, const Item *item, StatId stat, const char *name, int x)
{
    char text[32];
    Stats gives = { 0 };
    item_add_stats(item, &gives);
    int d = bag_versus(hero, item, stat);
    if (!gives.value[stat] && !d)
        return x;
    snprintf(text, sizeof(text), "%s %d ", name, gives.value[stat]);
    label(x, 116, PAPER, text);
    x += ui_text_width(text);
    snprintf(text, sizeof(text), "(%s%d)", d > 0 ? "+" : "", d);
    label(x, 116, d > 0 ? MINT : d < 0 ? ROSE : MUTE, text);
    return x + ui_text_width(text) + 7;
}

static void draw_shop(const Hero *hero)
{
    char text[64];
    for (int i = 0; i < SHOP_SLOTS; i++)
    {
        const Item *item = &stock[i];
        int x = GRID_X + i % SHOP_COLUMNS * SHOP_W, y = GRID_Y + i / SHOP_COLUMNS * CELL_H;
        card(x, y, SHOP_W - 1, CELL_H - 1, i == chosen ? DEEP : INK);
        if (!item->base_id)
            continue;
        bool young = item->level > hero->progress.level;
        bag_icon(item, x + 1, y + 1);
        snprintf(text, sizeof(text), "%d", item->level);
        ui_text(x + 26, y + 6, text, young ? UI_RED : UI_GREEN, true);
        snprintf(text, sizeof(text), "%d", shop_price(item));
        ui_text_center(x + 20, y + 24, text, shop_price(item) <= purse() ? UI_GOLD : UI_RED, true);
        if (young)
            ui_darken(x + 1, y + 4, 24, 20);
    }
    int sack = next_sack(hero), sx = GRID_X + SHOP_SLOTS % SHOP_COLUMNS * SHOP_W, sy = GRID_Y + SHOP_SLOTS / SHOP_COLUMNS * CELL_H;
    card(sx, sy, SHOP_W - 1, CELL_H - 1, sack_chosen() ? DEEP : INK);
    craft_sack_icon(sx + 12, sy + 5);
    if (sack >= 0)
    {
        snprintf(text, sizeof(text), "%d", sacks[sack].price);
        ui_text_center(sx + 20, sy + 24, text, sacks[sack].price <= purse() ? UI_GOLD : UI_RED, true);
    }
    card(5, 98, 246, 32, INK);
    if (sack_chosen())
    {
        draw_sack(hero);
        return;
    }
    const Item *item = &stock[chosen];
    if (!item->base_id)
        return;
    const ItemDef *def = content_item(item->base_id);
    label(11, 103, GOLD, ui_name(def->name));
    snprintf(text, sizeof(text), "%d. szinttől", hero_item_level(item));
    label(244 - ui_text_width(text), 103, item->level > hero->progress.level ? ROSE : MINT, text);
    if (!class_can_use(content_class(hero->progress.class_id), def))
        label(11, 116, MUTE, "más kasztnak való");
    else
    {
        int x = offer_stat(hero, item, STAT_ATTACK, "Támadás", 11);
        x = offer_stat(hero, item, STAT_ARMOR, "Páncél", x);
        const Perk *effect = weapon_perk(item->base_id);
        if (effect->text && item->base_id >= ITEM_RIME && x + ui_text_width(effect->text) < 246)
            label(x, 116, GOLD, effect->text);
        else if (x < 120)
            offer_stat(hero, item, STAT_HP, "Élet", x);
    }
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

static void draw_selling(const Hero *hero)
{
    char text[64];
    for (int i = 0; i < hero->bag_size; i++)
    {
        int x = 8 + i % BAG_COLUMNS * BAG_W, y = GRID_Y + i / BAG_COLUMNS * BAG_ROW;
        ui_fill(x, y, BAG_W - 1, BAG_ROW - 1, i == chosen ? DEEP : INK);
        ui_outline(x, y, BAG_W - 1, BAG_ROW - 1, i == chosen ? GOLD : UI_INK);
        if (hero->bag[i].base_id)
            bag_icon_small(&hero->bag[i], x + 3, y);
    }
    const Item *item = &hero->bag[chosen];
    card(5, 98, 246, 32, INK);
    if (item->base_id)
    {
        const ItemDef *def = content_item(item->base_id);
        Stats gives = { 0 };
        item_add_stats(item, &gives);
        label(11, 103, GOLD, ui_name(def->name));
        snprintf(text, sizeof(text), "%d. %s", hero_item_level(item), ui_name(content_rarity(item->rarity)->name));
        label(244 - ui_text_width(text), 103, UI_RAMP(RAMP_RARITY + item->rarity, 2), text);
        snprintf(text, sizeof(text), "Támadás %d   Páncél %d", gives.value[STAT_ATTACK], gives.value[STAT_ARMOR]);
        label(11, 116, PAPER, text);
        bool mine = class_can_use(content_class(hero->progress.class_id), def);
        label(244 - ui_text_width(mine ? "neked való" : "más kasztnak"), 116, mine ? ROSE : MUTE,
              mine ? "neked való" : "más kasztnak");
    }
    else
    {
        snprintf(text, sizeof(text), "Limlom a zsebedben: %d darab", pocket_count());
        label(11, 103, MINT, text);
        label(11, 116, MUTE, "Jelölj ki egy tárgyat, ha azt is eladnád.");
    }
    card(5, BUTTON_Y, 51, 23, SLATE);
    ui_text_center(30, BUTTON_Y + 6, "B Vissza", PAPER, false);
    int junk = pocket_value();
    card(58, BUTTON_Y, 91, 23, junk ? GOLD : SLATE);
    snprintf(text, sizeof(text), "X Limlom: %d g", junk);
    ui_text_center(103, BUTTON_Y + 6, text, junk ? NIGHT : MUTE, false);
    card(151, BUTTON_Y, 100, 23, item->base_id ? GOLD : SLATE);
    snprintf(text, sizeof(text), sure ? "A Biztos? %d g" : "A Eladom: %d g", item->base_id ? item_value(item) : 0);
    ui_text_center(201, BUTTON_Y + 6, text, item->base_id ? NIGHT : MUTE, false);
}

void market_draw(const Hero *hero)
{
    char text[32];
    wood(0, 156);
    label(9, 8, GOLD, selling ? "Eladás" : shop() ? shop_name(open) : paints() ? "Pacás Pista festékei" : open == MARKET_PETS ? "Nyihaha és Társa" : "Állataim");
    snprintf(text, sizeof(text), "%d garas", purse());
    label(246 - ui_text_width(text), 8, PAPER, text);
    if (buyer())
    {
        card(CHIP_X, 3, CHIP_W, 18, SLATE);
        ui_text_center(CHIP_X + CHIP_W / 2, 7, selling ? "Y Vétel" : "Y Eladás", MINT, false);
    }
    if (selling)
        draw_selling(hero);
    else if (paints())
        draw_paints();
    else if (shop())
        draw_shop(hero);
    else
        draw_stable(hero);
}
