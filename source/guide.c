#include "guide.h"

#include <nds.h>
#include <stdio.h>

#include "bestiary.h"
#include "craft_work.h"
#include "drop_table.h"
#include "menu_style.h"
#include "packs.h"
#include "land.h"
#include "panel.h"
#include "plan.h"
#include "regions.h"
#include "lore.h"
#include "elements.h"

#define LIST_W  92
#define LIST_Y  41
#define ENTRY_H 18
#define ENTRIES (PACK_KINDS + 14)
#define SHOWN   4 // Ennyi fér ki egyszerre
#define LOOT_X  98
#define ROW_H   10
#define CELL_X  145 // A Reakciótan táblája
#define CELL_Y  54
#define CELL_W  21
#define CELL_H  11

static bool open, halls;
static enum { VIEW_LOOT, VIEW_BOOK, VIEW_LORE, VIEWS } view; // Mi áll a jobb oldalon
static int row, column = 1; // A Reakciótan kijelölt párja
static int land, hall, chosen;

static int residents(uint8_t out[ENTRIES]);

// Van-e mit mutatni róla: neve is, lakója is.
static bool peopled(int area)
{
    uint8_t list[ENTRIES];
    int kept = land;
    land = area;
    bool some = region_name(area) && residents(list);
    land = kept;
    return some;
}

static int step_land(int from, int by)
{
    do
        from = (from + by + FIRST_HALL) % FIRST_HALL;
    while (!peopled(from));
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
        land = peopled(area) ? area : GREEN;
    panel_changed();
}

bool guide_shown(void) { return open; }

bool guide_close(void)
{
    bool was = open;
    open = false;
    return was;
}

// Melyik vidéken van a résztáj. Egyszer nézi végig a térképet, az első megnyitáskor.
#define ZONES 80
static uint8_t zone_land[ZONES + 1];
static void find_zones(void)
{
    static bool done;
    if (done)
        return;
    done = true;
    for (int cz = 0; cz < PLAN_DEPTH / 8; cz++)
        for (int cx = 0; cx < PLAN_WIDTH / 8; cx++)
        {
            int zone = plan_zone(cx, cz), x, z;
            if (!zone || zone > ZONES || zone_land[zone] || plan_block(cx, cz))
                continue;
            land_from_layout(cx * 8 + 4, cz * 8 + 4, &x, &z);
            if (region_name(habitat(x, z)))
                zone_land[zone] = habitat(x, z) + 1;
        }
}

// Ahol ez a faj az úr. NULL: egész vidéken él.
static const char *lair_of(int kind)
{
    int lord, low, high;
    const char *name;
    for (int zone = 1; (name = plan_zone_lord(zone, &lord, &low, &high)); zone++)
        if (lord == kind && zone <= ZONES && zone_land[zone] == land + 1)
            return name;
    return NULL;
}

// Az oldal lakói egymás után, ismétlés nélkül. A darabszámot adja vissza.
static int residents(uint8_t out[ENTRIES])
{
    int n = 0;
    if (halls)
    {
        out[n++] = hall_boss(hall);
        for (int i = 0; i < mini_count(hall); i++)
            out[n++] = mini_boss(hall, i);
        for (int i = 0; i < 4; i++)
        {
            int kind = hall_crew(hall, i), k = 0;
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
    find_zones();
    int lord, low, high;
    for (int zone = 1; plan_zone_lord(zone, &lord, &low, &high) && n < ENTRIES; zone++)
    {
        int k = 0;
        while (k < n && out[k] != lord)
            k++;
        if (k == n && zone <= ZONES && zone_land[zone] == land + 1)
            out[n++] = lord;
    }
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
    else if (x < LIST_W + 4 && y < LIST_Y) // A fejléc lapoz
        chosen = (chosen / SHOWN + 1) * SHOWN < n ? (chosen / SHOWN + 1) * SHOWN : 0;
    else if (x < LIST_W + 4 && y < LIST_Y + SHOWN * ENTRY_H)
    {
        int entry = chosen / SHOWN * SHOWN + (y - LIST_Y) / ENTRY_H;
        chosen = entry < n ? entry : chosen;
    }
    else if (x < LIST_W + 4 && y >= 135)
        guide_close();
    else if (x < LIST_W + 4 && y >= 115)
        swap(x >= 48);
    else if (view == VIEW_LORE && x >= CELL_X && y >= CELL_Y && y < CELL_Y + 5 * CELL_H)
    {
        int r = (y - CELL_Y) / CELL_H, c = (x - CELL_X) / CELL_W + 1;
        if (c <= 5 && c > r)
        {
            row = r;
            column = c;
        }
    }
    else if (x >= LOOT_X)
        view = (view + 1) % VIEWS;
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
    if (input->pressed & KEY_X)
        view = (view + 1) % VIEWS;
    if (view == VIEW_LORE && (side || down)) // Itt a nyilak a párok közt lépnek
    {
        column += side ? side : down;
        if (column > 5)
        {
            row = (row + 1) % 5;
            column = row + 1;
        }
        else if (column <= row)
        {
            row = (row + 4) % 5;
            column = 5;
        }
    }
    else if (side)
        turn(side);
    else if (down)
    {
        n = residents(list); // Az A épp a másik oldalra is lapozhatott
        chosen = (chosen + down + n) % n;
    }
    panel_changed();
}

static void draw_stars(int x, int y, int stars)
{
    for (int i = 0; i < BOOK_STARS; i++)
        for (int k = -2; k <= 2; k++)
        {
            int half = 2 - (k < 0 ? -k : k);
            ui_fill(x + i * 7 + 2 - half, y + 2 + k, 2 * half + 1, 1, i < stars ? GOLD : NIGHT);
        }
}

// Szóközöknél tör. A sorok számát adja vissza.
static int paragraph(int x, int y, int width, int color, const char *text)
{
    char line[64];
    int rows = 0;
    while (*text)
    {
        int n = 0, fits = 0;
        while (text[n] && n < (int)sizeof(line) - 1)
        {
            line[n] = text[n];
            line[++n] = 0;
            if (text[n] && text[n] != ' ')
                continue;
            if (ui_text_width(line) > width && fits)
                break;
            fits = n;
        }
        if (!fits)
            fits = n;
        line[fits] = 0;
        label(x, y + 12 * rows++, color, line);
        text += fits;
        while (*text == ' ')
            text++;
    }
    return rows;
}

static void draw_page(int kind)
{
    char text[64];
    int kills = book_kills(kind), stars = book_stars(kind), total = book_total();
    card(LOOT_X, 23, 155, 130, INK);
    label(LOOT_X + 6, 27, GOLD, ui_name(content_mob(kind)->name));
    draw_stars(LOOT_X + 128, 30, stars);
    if (kills)
        paragraph(LOOT_X + 6, 43, 143, PAPER, book_text(kind));
    else
        paragraph(LOOT_X + 6, 43, 143, MUTE, "Üres lap. Győzz le egyet, és kiderül, ki ő.");
    if (!halls && lair_of(kind))
    {
        snprintf(text, sizeof(text), "Fészke: %s", lair_of(kind));
        label(LOOT_X + 6, 84, ROSE, text);
    }
    snprintf(text, sizeof(text), "Legyőzve: %d", kills);
    label(LOOT_X + 6, 96, MINT, text);
    if (stars < BOOK_STARS)
        snprintf(text, sizeof(text), "%d. csillag: %d   +%d garas", stars + 1, book_need(kind, stars + 1), book_garas(stars + 1));
    else
        snprintf(text, sizeof(text), "Mindent tudsz róla.");
    label(LOOT_X + 6, 108, MUTE, text);
    snprintf(text, sizeof(text), "%s", book_title(total));
    label(LOOT_X + 6, 125, GOLD, text);
    snprintf(text, sizeof(text), "%d / %d", total, book_max());
    label(LOOT_X + 149 - ui_text_width(text), 125, GOLD, text);
    label(LOOT_X + 6, 139, MUTE, "X vagy bökj ide: Reakciótan");
}

// Melyik elempárt próbáltuk már. Amelyik még üres, azt érdemes megkeresni.
static void draw_lore(void)
{
    static const char *const heads[5] = { "Jég", "Vil", "Mér", "Kő", "Víz" };
    char text[64];
    card(LOOT_X, 23, 155, 130, INK);
    label(LOOT_X + 6, 27, GOLD, "Reakciótan");
    snprintf(text, sizeof(text), "%d / %d", lore_count(), REACTIONS - 1);
    label(LOOT_X + 149 - ui_text_width(text), 27, GOLD, text);
    for (int r = 0; r < 5; r++)
    {
        ui_text_center(CELL_X + r * CELL_W + CELL_W / 2, CELL_Y - 13, heads[r], r + 1 == column ? MINT : MUTE, false);
        label(LOOT_X + 6, CELL_Y + r * CELL_H - 1, r == row ? MINT : MUTE, element_name(r + 1));
        for (int c = r + 1; c <= 5; c++)
        {
            int x = CELL_X + (c - 1) * CELL_W, y = CELL_Y + r * CELL_H;
            if (r == row && c == column)
                ui_fill(x, y, CELL_W - 1, CELL_H - 1, PAPER);
            ui_fill(x + 1, y + 1, CELL_W - 3, CELL_H - 3, lore_known(element_pair(r + 1, c + 1)) ? GOLD : NIGHT);
        }
    }
    int pair = element_pair(row + 1, column + 1);
    snprintf(text, sizeof(text), "%s + %s", element_name(row + 1), element_name(column + 1));
    label(LOOT_X + 6, 110, lore_known(pair) ? GOLD : MUTE, lore_known(pair) ? reaction_name(pair) : text);
    if (lore_known(pair))
        label(LOOT_X + 6, 122, PAPER, reaction_text(pair));
    else
    {
        snprintf(text, sizeof(text), "Még nem láttad.  +%d garas", LORE_GARAS);
        label(LOOT_X + 6, 122, PAPER, text);
    }
    label(LOOT_X + 6, 139, MUTE, "X vagy bökj ide: zsákmány");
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
    int n = residents(list), low, high = 0;
    char text[64];
    wood(0, 156);
    const char *name = halls ? gates[HALL_GATE + 2 * hall].label : region_name(land);
    if (halls)
    {
        low = hall_level(hall); // Végszinten a fokozatok nehezítik tovább
    }
    else
        region_levels(land, &low, &high);
    card(4, 3, 40, 18, SLATE);
    ui_text_center(24, 7, "Előző", PAPER, false);
    card(212, 3, 40, 18, SLATE);
    ui_text_center(232, 7, "Másik", PAPER, false);
    if (halls)
        snprintf(text, sizeof(text), "%s   %d. szinttől", name, low);
    else
        snprintf(text, sizeof(text), "%s   %d-%d. szint", name, low, high);
    ui_text_center(128, 7, text, GOLD, true);

    card(4, 23, LIST_W, 91, INK);
    int page = chosen / SHOWN, pages = (n + SHOWN - 1) / SHOWN;
    label(10, 27, MUTE, halls ? "Őrzői" : "Lakói");
    if (pages > 1)
    {
        snprintf(text, sizeof(text), "%d/%d >", page + 1, pages);
        label(LIST_W - 4 - ui_text_width(text), 27, MINT, text);
    }
    for (int i = page * SHOWN; i < n && i < (page + 1) * SHOWN; i++)
    {
        int y = LIST_Y + (i - page * SHOWN) * ENTRY_H;
        bool special = halls ? !i : list[i] == region_rare(land);
        if (i == chosen)
            ui_fill(6, y, LIST_W - 4, ENTRY_H - 1, DEEP);
        draw_stars(LIST_W - 21, y + 13, book_stars(list[i]));
        const char *name = ui_name(content_mob(list[i])->name);
        int over = 10 + ui_text_width(name) - (LIST_W + 2); // A leghosszabb nevek kicsit balrább kezdődnek
        label(10 - fx_clamp(over, 0, 5), y + 3, i == chosen ? MINT : special ? PLUM : PAPER, name);
    }
    for (int i = 0; i < 2; i++)
    {
        card(4 + i * 47, 115, 45, 18, i == halls ? DEEP : SLATE);
        ui_text_center(26 + i * 47, 119, i ? "Dungeon" : "Világ", i == halls ? MINT : PAPER, false);
    }
    card(4, 135, LIST_W, 18, SLATE);
    ui_text_center(50, 139, "B   Vissza", PAPER, false);
    if (view != VIEW_LOOT)
    {
        view == VIEW_BOOK ? draw_page(list[chosen]) : draw_lore();
        return;
    }
    draw_loot(h, list[chosen]);
    label(LOOT_X + 6, 140, MUTE, halls && !chosen ? "Fegyver, szív, arany: Csapat" : "X vagy bökj ide: Szörnykönyv");
}
