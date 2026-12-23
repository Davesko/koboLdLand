#include "sell_page.h"

#include <stdio.h>

#include "bag.h"
#include "craft_panel.h"
#include "craft_work.h"
#include "fx.h"
#include "menu_style.h"
#include "net_party.h"
#include "panel.h"
#include "sfx.h"
#include "stash.h"

#define COLUMNS  10
#define ROWS     3
#define EACH     (COLUMNS * ROWS)
#define CELL_W   24
#define CELL_H   18
#define GRID_X   8
#define GRID_Y   41
#define FAST_Y   22 // A gyors gombok sora
#define FAST_H   17
#define JUNK_W   98
#define WEAK_W   104
#define PAGE_W   42
#define BUTTON_Y 131

enum { ASK_NOTHING, ASK_ONE, ASK_ALL, ASK_WEAK }; // Mire vár megerősítést

static uint16_t entries[STASH_MAX];
static int count, chosen, ask;

void sell_open(void)
{
    chosen = 0;
    ask = ASK_NOTHING;
}

static void gather(const Hero *hero)
{
    count = stash_list(hero, entries);
    if (chosen >= count)
        chosen = count ? count - 1 : 0;
}

static bool earn(int garas)
{
    int have = net_party()->rewards[net_local_slot()].garas + craft_owed();
    if (!garas)
        return false;
    if (have + garas > GARAS_MAX)
    {
        panel_notice("Nem fér több garas az erszényedbe");
        return false;
    }
    craft_owe(garas);
    sfx_play(SFX_READY, 0);
    return true;
}

static void sell(Hero *hero, bool whole)
{
    int entry = entries[chosen], want = whole ? ASK_ALL : ASK_ONE;
    if (!count)
        return;
    if (stash_precious(hero, entry) && ask != want)
    {
        ask = want;
        return;
    }
    int n = whole ? stash_count(hero, entry) : 1;
    if (earn(n * stash_price(hero, entry)))
        stash_remove(hero, entry, n);
    // Ritkából darabonként kérdez, így nem csúszik el véletlenül kettő.
    ask = ASK_NOTHING;
}

// Ami biztosan nem kell: nem ritka, és nem jobb semmiben a viseltnél, vagy más kasztnak való.
static bool weak(const Hero *hero, int entry)
{
    if (entry >= STASH_STUFF || stash_precious(hero, entry))
        return false;
    const Item *item = &hero->bag[entry];
    if (!class_can_use(content_class(hero->progress.class_id), content_item(item->base_id)))
        return true;
    BagVerdict v = bag_verdict(hero, item);
    return v == BAG_WORSE || v == BAG_SAME;
}

static bool junk(const Hero *hero, int entry)
{
    (void)hero;
    return entry >= STASH_STUFF + JUNK_BASE;
}

static int many(const Hero *hero, bool (*fits)(const Hero *, int))
{
    int sum = 0;
    for (int i = 0; i < count; i++)
        if (fits(hero, entries[i]))
            sum += stash_count(hero, entries[i]) * stash_price(hero, entries[i]);
    return sum;
}

static void sell_many(Hero *hero, bool (*fits)(const Hero *, int))
{
    bool chosen_ones[STASH_MAX]; // Előbb dönt, mert az árulás közben változna a lista
    for (int i = 0; i < count; i++)
        chosen_ones[i] = fits(hero, entries[i]);
    if (!earn(many(hero, fits)))
        return;
    for (int i = 0; i < count; i++)
        if (chosen_ones[i])
            stash_remove(hero, entries[i], stash_count(hero, entries[i]));
}

static void sell_weak(Hero *hero)
{
    if (ask != ASK_WEAK && many(hero, weak))
    {
        ask = ASK_WEAK;
        return;
    }
    sell_many(hero, weak);
    ask = ASK_NOTHING;
}

static int pages(void) { return count ? (count + EACH - 1) / EACH : 1; }

bool sell_touch(Hero *hero, int x, int y)
{
    gather(hero);
    if (y >= BUTTON_Y)
    {
        if (x < 58)
            return false;
        sell(hero, x < 155);
        return true;
    }
    if (y >= FAST_Y && y < FAST_Y + FAST_H)
    {
        if (x < 5 + JUNK_W)
        {
            sell_many(hero, junk);
            ask = ASK_NOTHING;
        }
        else if (x < 5 + JUNK_W + WEAK_W)
            sell_weak(hero);
        else
        {
            chosen = (chosen / EACH + 1) % pages() * EACH;
            ask = ASK_NOTHING;
        }
        return true;
    }
    int column = (x - GRID_X) / CELL_W, row = (y - GRID_Y) / CELL_H;
    if (x >= GRID_X && y >= GRID_Y && column < COLUMNS && row < ROWS)
    {
        int at = chosen / EACH * EACH + row * COLUMNS + column;
        if (at < count)
            chosen = at;
        ask = ASK_NOTHING;
    }
    return true;
}

void sell_key(Hero *hero, const Input *input)
{
    int step = (input->pressed & KEY_DOWN ? COLUMNS : 0) - (input->pressed & KEY_UP ? COLUMNS : 0)
               + !!(input->pressed & KEY_RIGHT) - !!(input->pressed & KEY_LEFT);
    gather(hero);
    if (step && count)
    {
        chosen = fx_clamp(chosen + step, 0, count - 1);
        ask = ASK_NOTHING;
    }
    if (input->pressed & KEY_A)
        sell(hero, false);
    else if (input->pressed & KEY_X)
        sell(hero, true);
    if (step || input->pressed & (KEY_A | KEY_X))
        panel_changed();
}

// --- Rajz --------------------------------------------------------------------

static void button(int x, int y, int w, int h, const char *text, bool on, bool hot)
{
    card(x, y, w, h, !on ? SLATE : hot ? ROSE : GOLD);
    ui_text_center(x + w / 2, y + h / 2 - 5, text, on ? NIGHT : MUTE, false);
}

static void draw_info(const Hero *hero, int entry)
{
    char text[64];
    int kind = entry - STASH_STUFF, price = stash_price(hero, entry), n = stash_count(hero, entry);
    label(11, 101, GOLD, stash_name(hero, entry));
    if (kind < 0)
    {
        const Item *item = &hero->bag[entry];
        bool mine = class_can_use(content_class(hero->progress.class_id), content_item(item->base_id));
        BagVerdict v = bag_verdict(hero, item);
        snprintf(text, sizeof(text), "%d. %s", hero_item_level(item), ui_name(content_rarity(item->rarity)->name));
        label(244 - ui_text_width(text), 101, UI_RAMP(RAMP_RARITY + item->rarity, 2), text);
        label(11, 115, !mine || v == BAG_WORSE || v == BAG_SAME ? MUTE : ROSE,
              !mine ? "Más kasztnak való, nyugodtan eladhatod."
              : v == BAG_WORSE ? "Gyengébb, mint amit viselsz."
              : v == BAG_SAME ? "Ugyanolyan, mint amit viselsz."
              : v == BAG_BETTER ? "Jobb, mint amit viselsz! Inkább vedd fel."
                                : "Van, amiben jobb a viseltnél.");
        return;
    }
    snprintf(text, sizeof(text), "%d db, darabja %d", n, price);
    label(244 - ui_text_width(text), 101, PAPER, text);
    const GoodDef *good = craft_good(kind - GOOD_BASE);
    label(11, 115, MUTE, kind >= JUNK_BASE ? "Limlom: eladni való, másra nem jó."
          : good ? good->text : kind == MAT_SCROLL || kind == MAT_NOTE ? "Receptet rejt: a Tudás fülön olvasható el."
          : "Alapanyag: a mesterségekhez kell.");
}

void sell_draw(const Hero *hero)
{
    char text[48];
    gather(hero);
    int scrap = many(hero, junk), spare = many(hero, weak);
    snprintf(text, sizeof(text), "Limlom mind: %d", scrap);
    button(5, FAST_Y, JUNK_W - 1, FAST_H, text, scrap, false);
    snprintf(text, sizeof(text), ask == ASK_WEAK ? "Biztos? %d garas" : "Gyenge holmi: %d", spare);
    button(5 + JUNK_W, FAST_Y, WEAK_W - 1, FAST_H, text, spare, ask == ASK_WEAK);
    snprintf(text, sizeof(text), "%d/%d >", chosen / EACH + 1, pages());
    card(5 + JUNK_W + WEAK_W, FAST_Y, PAGE_W, FAST_H, SLATE);
    ui_text_center(5 + JUNK_W + WEAK_W + PAGE_W / 2, FAST_Y + 3, text, pages() > 1 ? MINT : MUTE, false);

    int first = chosen / EACH * EACH;
    for (int i = 0; i < EACH; i++)
    {
        int x = GRID_X + i % COLUMNS * CELL_W, y = GRID_Y + i / COLUMNS * CELL_H, k = first + i;
        bool on = k == chosen && count;
        ui_fill(x, y, CELL_W - 1, CELL_H - 1, on ? DEEP : INK);
        if (k < count && entries[k] < STASH_STUFF)
            bag_icon_small(&hero->bag[entries[k]], x + 3, y);
        else if (k < count)
        {
            craft_icon(entries[k] - STASH_STUFF, x + 1, y, false);
            snprintf(text, sizeof(text), "%d", stash_count(hero, entries[k]));
            ui_text(x + CELL_W - 2 - ui_text_width(text), y + 7, text, UI_WHITE, true);
        }
        ui_outline(x, y, CELL_W - 1, CELL_H - 1, on ? GOLD : UI_INK);
    }
    card(5, 97, 246, 32, INK);
    card(5, BUTTON_Y, 51, 23, SLATE);
    ui_text_center(30, BUTTON_Y + 6, "B Vissza", PAPER, false);
    if (!count)
    {
        label(11, 101, MINT, "Nincs mit eladni.");
        label(11, 115, MUTE, "Amit viselsz, azt előbb le kell venni.");
        button(58, BUTTON_Y, 95, 23, "X Mindet", false, false);
        button(155, BUTTON_Y, 96, 23, "A Egyet", false, false);
        return;
    }
    int entry = entries[chosen], n = stash_count(hero, entry), price = stash_price(hero, entry);
    draw_info(hero, entry);
    snprintf(text, sizeof(text), ask == ASK_ALL ? "X Biztos? %d" : "X Mindet: %d", n * price);
    button(58, BUTTON_Y, 95, 23, text, n > 1, ask == ASK_ALL);
    snprintf(text, sizeof(text), ask == ASK_ONE ? "A Biztos? %d" : "A Egyet: %d", price);
    button(155, BUTTON_Y, 96, 23, text, true, ask == ASK_ONE);
}
