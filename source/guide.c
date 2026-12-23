#include "guide.h"

#include <nds.h>
#include <stdio.h>

#include "craft_work.h"
#include "drop_table.h"
#include "menu_style.h"
#include "packs.h"
#include "panel.h"
#include "regions.h"

#define LIST_W  92
#define LIST_Y  41
#define ENTRY_H 18
#define ENTRIES 4
#define LOOT_X  98
#define ROW_H   10

static bool open, halls;
static int land, hall, chosen;

static int step_land(int from, int by)
{
    do
        from = (from + by + FIRST_HALL) % FIRST_HALL;
    while (!region_name(from));
    return from;
}

void guide_open(const Hero *h)
{
    int area = habitat(h->x >> 12, h->z >> 12), depth = dungeon(area);
    open = true;
    chosen = 0;
    halls = depth > 0;
    if (halls)
        hall = depth - 1;
    else
        land = region_name(area) ? area : GREEN;
    panel_changed();
}

bool guide_shown(void) { return open; }

bool guide_close(void)
{
    bool was = open;
    open = false;
    return was;
}

// Az oldal lakói egymás után, ismétlés nélkül. A darabszámot adja vissza.
static int residents(uint8_t out[ENTRIES])
{
    int n = 0;
    if (halls)
    {
        out[n++] = MOB_MOTHER + hall;
        for (int i = 0; i < 3; i++)
        {
            int kind = hall_guard(hall, i), k = 0;
            while (k < n && out[k] != kind)
                k++;
            if (k == n)
                out[n++] = kind;
        }
        return n;
    }
    for (int i = 0; i < PACK_KINDS && region_pack(land, i); i++)
        out[n++] = region_pack(land, i)->kind;
    if (region_rare(land))
        out[n++] = region_rare(land);
    return n;
}

static void turn(int by)
{
    if (halls)
        hall = (hall + by + HALL_COUNT) % HALL_COUNT;
    else
        land = step_land(land, by);
    chosen = 0;
}

static void swap(bool to)
{
    halls = to;
    chosen = 0;
}

void guide_touch(int x, int y)
{
    uint8_t list[ENTRIES];
    int n = residents(list);
    panel_changed();
    if (y < 22)
    {
        if (x < 60)
            turn(-1);
        else if (x >= 196)
            turn(1);
    }
    else if (x < LIST_W + 4 && y >= LIST_Y && y < LIST_Y + n * ENTRY_H)
        chosen = (y - LIST_Y) / ENTRY_H;
    else if (x < LIST_W + 4 && y >= 135)
        guide_close();
    else if (x < LIST_W + 4 && y >= 115)
        swap(x >= 48);
}

void guide_key(const Input *input)
{
    uint8_t list[ENTRIES];
    int n = residents(list), down = !!(input->pressed & KEY_DOWN) - !!(input->pressed & KEY_UP);
    int side = !!(input->pressed & (KEY_RIGHT | KEY_R)) - !!(input->pressed & (KEY_LEFT | KEY_L));
    if (!input->pressed)
        return;
    if (input->pressed & KEY_B)
        guide_close();
    if (input->pressed & KEY_A)
        swap(!halls);
    if (side)
        turn(side);
    else if (down)
        chosen = (chosen + down + n) % n;
    panel_changed();
}

static void draw_loot(const Hero *h, int kind)
{
    int count, y = 41;
    const Drop *d = drop_rows(kind, &count);
    char text[64];
    card(LOOT_X, 23, 155, 130, INK);
    label(LOOT_X + 6, 27, GOLD, ui_name(content_mob(kind)->name));
    if (!halls && region_rare(land) == kind)
        label(LOOT_X + 149 - ui_text_width("ritka"), 27, PLUM, "ritka");
    for (int i = 0; i < count; i++, y += ROW_H - (count > 9))
    {
        const ItemDef *item = d[i].type == DROP_ITEM ? content_item(d[i].what) : NULL;
        bool mine = !item || class_can_use(content_class(h->progress.class_id), item);
        drop_name(&d[i], text, sizeof(text));
        label(LOOT_X + 6, y, d[i].type == DROP_JUNK ? MUTE : d[i].type <= DROP_MAT ? MINT : !item ? PAPER : mine ? GOLD : ROSE,
              ui_name(text));
        snprintf(text, sizeof(text), "%d%%", drop_pct(&d[i], h->progress.class_id, craft_mine.prof));
        label(LOOT_X + 150 - ui_text_width(text), y, PAPER, text);
    }
}

void guide_draw(const Hero *h)
{
    uint8_t list[ENTRIES];
    int n = residents(list), low, high;
    char text[64];
    wood(0, 156);
    const char *name = halls ? gates[HALL_GATE + 2 * hall].label : region_name(land);
    if (halls)
    {
        low = content_mob(MOB_MOTHER + hall)->min_level;
        high = content_mob(MOB_MOTHER + hall)->max_level;
    }
    else
        region_levels(land, &low, &high);
    card(4, 3, 40, 18, SLATE);
    ui_text_center(24, 7, "Előző", PAPER, false);
    card(212, 3, 40, 18, SLATE);
    ui_text_center(232, 7, "Másik", PAPER, false);
    snprintf(text, sizeof(text), "%s   %d-%d. szint", name, low, high);
    ui_text_center(128, 7, text, GOLD, true);

    card(4, 23, LIST_W, 91, INK);
    label(10, 27, MUTE, halls ? "Őrzői" : "Lakói");
    for (int i = 0; i < n; i++)
    {
        int y = LIST_Y + i * ENTRY_H;
        bool special = halls ? !i : list[i] == region_rare(land);
        if (i == chosen)
            ui_fill(6, y, LIST_W - 4, ENTRY_H - 1, DEEP);
        label(10, y + 4, i == chosen ? MINT : special ? PLUM : PAPER, ui_name(content_mob(list[i])->name));
    }
    for (int i = 0; i < 2; i++)
    {
        card(4 + i * 47, 115, 45, 18, i == halls ? DEEP : SLATE);
        ui_text_center(26 + i * 47, 119, i ? "Dungeon" : "Világ", i == halls ? MINT : PAPER, false);
    }
    card(4, 135, LIST_W, 18, SLATE);
    ui_text_center(50, 139, "B   Vissza", PAPER, false);
    draw_loot(h, list[chosen]);
    label(LOOT_X + 6, 140, MUTE, halls && !chosen ? "Fegyver, szív, arany: Csapat" : "Zöld: anyag   Piros: más kaszté");
}
