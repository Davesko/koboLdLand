#include "panel.h"

#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "bag.h"
#include "sky.h"
#include "ui.h"
#include "world.h"

#define MAP_X         128 // A korong közepe
#define MAP_Y         74
#define MAP_RADIUS    51
#define CELL_PIXELS   4   // Egy mező a térképen
#define MAP_FRAMES    4   // Ennyi képkockánként rajzolódik újra
#define RING_INNER    57
#define RING_OUTER    62
#define RING_MAX      2400
#define RING_LEVELS   128
#define BUTTON_W      54
#define SKILL_H       51
#define QUICK_Y       113
#define QUICK_H       39
#define TAB_Y         157
#define NOTICE_FRAMES 100

enum { TAB_BAG, TAB_SKILLS, TAB_QUESTS, TAB_PARTY, TAB_MENU, TAB_COUNT };

static const uint8_t skill_pos[SKILL_SLOTS][2] = { { 3, 3 }, { 199, 3 }, { 3, 57 }, { 199, 57 } };

// Az élet és a füst íve: a gyűrű képpontjai és a magasságuk az íven.
static struct
{
    uint8_t x, y;
    uint8_t level; // 0 lent, RING_LEVELS - 1 fent
    bool right;
} ring[RING_MAX];
static int ring_count;

static bool bag_shown;
static bool changed;
static const char *notice;
static int notice_left;
static int clock_frames;

// A legutóbb kirajzolt állapot: csak a változás rajzolódik újra.
static int drawn_skill[SKILL_SLOTS], drawn_life, drawn_smoke, drawn_potion, drawn_sky;
static const char *drawn_text;

static void find_ring(void)
{
    // Csak a foglalat sötét medre festhető, a rálógó díszek nem.
    int bed = ui_sheet(MAP_X - 60, SHEET_PLAY + MAP_Y);
    ring_count = 0;
    for (int y = -RING_OUTER; y <= RING_OUTER; y++)
    {
        for (int x = -RING_OUTER; x <= RING_OUTER; x++)
        {
            int d = x * x + y * y;
            if (d < RING_INNER * RING_INNER || d > RING_OUTER * RING_OUTER || x == 0
                || ui_sheet(MAP_X + x, SHEET_PLAY + MAP_Y + y) != bed || ring_count == RING_MAX)
                continue;
            // Lentről felfelé 0-tól 16384-ig, mindkét oldalon.
            int angle = fx_heading(x < 0 ? -x : x, y) & 32767;
            int level = angle * RING_LEVELS / 16384;
            if (level < 4 || level >= RING_LEVELS)
                continue; // Rés a két ív között
            ring[ring_count].x = MAP_X + x;
            ring[ring_count].y = MAP_Y + y;
            ring[ring_count].level = level;
            ring[ring_count].right = x > 0;
            ring_count++;
        }
    }
}

void panel_init(void)
{
    ui_init();
    find_ring();
    bag_shown = false;
    notice_left = 0;
    clock_frames = 0;
    changed = true;
}

void panel_changed(void)
{
    changed = true;
    bag_changed();
}

void panel_notice(const char *text)
{
    notice = text;
    notice_left = NOTICE_FRAMES;
}

bool panel_close(void)
{
    if (!bag_shown)
        return false;
    bag_shown = false;
    changed = true;
    return true;
}

static PanelAction touch_tab(int tab)
{
    static const char *const soon[TAB_COUNT] = {
        NULL, "Képességek: hamarosan", "Küldetések: hamarosan", "Csapat: hamarosan",
        "Menü: hamarosan",
    };
    if (tab == TAB_BAG && !panel_close())
    {
        bag_shown = true;
        changed = true;
        bag_open();
    }
    else if (tab != TAB_BAG)
    {
        panel_close(); // Az üzenet a harci nézet szalagján látszik
        panel_notice(soon[tab]);
    }
    return PANEL_NONE;
}

PanelAction panel_touch(Hero *hero, int x, int y, int *index)
{
    if (y >= TAB_Y)
        return touch_tab(fx_clamp((x - 3) / 50, 0, TAB_COUNT - 1));

    if (bag_shown)
    {
        BagAction action = bag_touch(hero, x, y);
        return action == BAG_LOOK ? PANEL_LOOK : action == BAG_CLASS ? PANEL_CLASS : PANEL_NONE;
    }

    bool left = x < 3 + BUTTON_W;
    if (!left && x < 199)
    {
        panel_notice("A nagy térkép még készül");
        return PANEL_NONE;
    }
    if (y >= QUICK_Y)
    {
        if (left)
            return PANEL_POTION;
        panel_notice("Még nincs társállatod");
        return PANEL_NONE;
    }
    *index = (y >= 56 ? 2 : 0) + !left;
    return PANEL_SKILL;
}

static void draw_tabs(void)
{
    ui_background(SHEET_PLAY, 0, TAB_Y - 1, UI_WIDTH, UI_HEIGHT - TAB_Y + 1);
    for (int i = 0; i < TAB_COUNT; i++)
    {
        int x = 4 + i * 50;
        ui_sprite(i * 24, SHEET_TABS, 22, 22, x + 13, 164, RAMP_GOLD);
        if (i == TAB_BAG && bag_shown)
        {
            ui_outline(x, 160, 48, 30, UI_GOLD);
            ui_outline(x + 1, 161, 46, 28, UI_WHITE);
        }
    }
}

static void draw_skill(const Hero *hero, int slot)
{
    const SkillDef *skill = content_skill(hero->skills.id[slot]);
    int x = skill_pos[slot][0], y = skill_pos[slot][1];
    ui_background(SHEET_PLAY, x, y, BUTTON_W, SKILL_H);
    if (!skill)
        return;

    int icon = skill->id - 1;
    int wait = hero->skills.cooldown[slot];
    int cost = skill_mana_cost(skill, &hero->fighter);
    bool affordable = hero->fighter.mana >= cost;
    char text[16];

    ui_sprite(icon % 8 * 32, SHEET_SKILLS + icon / 8 * 32, 32, 32, x + 11, y + 4, RAMP_GOLD);
    if (!affordable)
        ui_darken(x + 4, y + 4, BUTTON_W - 8, SKILL_H - 8);
    else if (wait)
    {
        // Fentről lefelé világosodik ki.
        int full = skill->cooldown * COMBAT_FPS / 10;
        int h = (wait * (SKILL_H - 8) + full - 1) / full;
        ui_darken(x + 4, y + SKILL_H - 4 - h, BUTTON_W - 8, h);
    }
    if (wait)
    {
        snprintf(text, sizeof(text), "%d", (wait + COMBAT_FPS - 1) / COMBAT_FPS);
        ui_text_center(x + BUTTON_W / 2, y + 15, text, UI_WHITE, true);
    }
    snprintf(text, sizeof(text), "%d", cost);
    ui_text_center(x + BUTTON_W / 2, y + 36, text, affordable ? UI_GREEN : UI_RED, true);
}

// Amitől a gomb képe függ, egy számban.
static int skill_state(const Hero *hero, int slot)
{
    const SkillDef *skill = content_skill(hero->skills.id[slot]);
    if (!skill)
        return 0;
    int cost = skill_mana_cost(skill, &hero->fighter);
    // Elég másodpercenként néhányszor lépni.
    return (hero->skills.cooldown[slot] + 9) / 10 * 2 + (hero->fighter.mana >= cost)
           + skill->id * 4096;
}

static void draw_quick(const Hero *hero)
{
    char text[8];
    ui_background(SHEET_PLAY, 3, QUICK_Y, BUTTON_W, QUICK_H);
    ui_sprite(0, SHEET_QUICK, 32, 32, 3 + 6, QUICK_Y + 3, RAMP_GOLD);
    if (!hero->potions || hero->potion_wait)
        ui_darken(3 + 4, QUICK_Y + 4, BUTTON_W - 8, QUICK_H - 8);
    if (hero->potion_wait && hero->potions)
        snprintf(text, sizeof(text), "%d", (hero->potion_wait + COMBAT_FPS - 1) / COMBAT_FPS);
    else
        snprintf(text, sizeof(text), "x%d", hero->potions);
    ui_text(3 + 39, QUICK_Y + 22, text, UI_CREAM, true);
}

static void draw_pet(void)
{
    ui_sprite(32, SHEET_QUICK, 32, 32, 199 + 11, QUICK_Y + 3, RAMP_GOLD);
    ui_darken(199 + 4, QUICK_Y + 4, BUTTON_W - 8, QUICK_H - 8);
}

static void draw_ring(int life, int smoke)
{
    for (int i = 0; i < ring_count; i++)
    {
        int value = ring[i].right ? smoke : life;
        int bright = ring[i].right ? UI_SMOKE : UI_LIFE;
        int color = ring[i].level >= value ? UI_EMPTY
                    : ring[i].level >= value - 2 ? UI_WHITE : bright;
        // Vékony sötét perem alul, hogy domborúnak hasson.
        int dx = ring[i].x - MAP_X, dy = ring[i].y - MAP_Y;
        if (color == bright && dx * dx + dy * dy < (RING_INNER + 2) * (RING_INNER + 2))
            color = bright + 1;
        ui_row(ring[i].y)[ring[i].x] = color;
    }
}

static void draw_ribbon(const char *text, bool is_notice)
{
    ui_background(SHEET_PLAY, 57, 134, 142, 22);
    ui_text_center(MAP_X, 139, text, is_notice ? UI_LIFE_DARK : UI_INK, false);
}

static int map_mark(PropId prop, GroundId ground)
{
    switch (prop)
    {
        case PROP_TREE:         return ground == GROUND_SNOW ? 1 : 0;
        case PROP_BIG_MUSHROOM: return 2;
        case PROP_ROCK:         return 3;
        case PROP_HOUSE:        return 4;
        case PROP_TENT:         return 5;
        case PROP_CAMPFIRE:     return 6;
        case PROP_MINE:         return 7;
        default:                return -1;
    }
}

static bool on_map(int dx, int dy)
{
    return dx * dx + dy * dy <= MAP_RADIUS * MAP_RADIUS;
}

static void draw_ground(int px, int pz)
{
    // A mezők színe egyszer kell, nem képpontonként.
    enum { CELLS = MAP_RADIUS * 2 / CELL_PIXELS + 3 };
    static uint8_t ground[CELLS];
    int first = (px - MAP_RADIUS) >> 2, row_cell = INT32_MIN;

    for (int dy = -MAP_RADIUS; dy <= MAP_RADIUS; dy++)
    {
        int cell_z = (pz + dy) >> 2;
        if (cell_z != row_cell)
        {
            row_cell = cell_z;
            for (int i = 0; i < CELLS; i++)
            {
                int id = world_ground(first + i, cell_z);
                ground[i] = UI_GROUND + 2 * (id == GROUND_BRIDGE ? GROUND_PATH : id);
            }
        }
        uint8_t *row = ui_row(MAP_Y + dy) + MAP_X;
        int half = MAP_RADIUS;
        while (!on_map(half, dy))
            half--;
        for (int dx = -half; dx <= half; dx++)
        {
            int x = px + dx, z = pz + dy;
            // Ritkás pöttyök, hogy ne legyen egyszínű.
            int spot = ((x * 7 + z * 13) & 15) < 3 && ((x ^ z) & 3) == 1;
            row[dx] = ground[(x >> 2) - first] + spot;
        }
    }
}

static void draw_marks(int px, int pz)
{
    int reach = MAP_RADIUS / CELL_PIXELS;
    for (int cz = (pz >> 2) - reach; cz <= (pz >> 2) + reach; cz++)
    {
        for (int cx = (px >> 2) - reach; cx <= (px >> 2) + reach; cx++)
        {
            int mark = map_mark(world_prop(cx, cz), world_ground(cx, cz));
            if (mark < 0)
                continue;
            int left = cx * CELL_PIXELS + 2 - 4 - px, top = cz * CELL_PIXELS + 2 - 5 - pz;
            for (int v = 0; v < 8; v++)
                for (int u = 0; u < 8; u++)
                {
                    int color = ui_sheet(mark * 8 + u, SHEET_MARKS + v);
                    if (color && on_map(left + u, top + v))
                        ui_row(MAP_Y + top + v)[MAP_X + left + u] = color;
                }
        }
    }
}

static void draw_dot(int dx, int dy, int color)
{
    for (int y = -3; y <= 3; y++)
        for (int x = -3; x <= 3; x++)
        {
            int d = x * x + y * y;
            if (d <= 10)
                ui_row(MAP_Y + dy + y)[MAP_X + dx + x] = d <= 5 ? color : UI_INK;
        }
}

// Háromszög a közepén, amerre a kobold néz.
static void draw_arrow(int16_t yaw)
{
    int32_t fx = sinLerp(yaw), fy = cosLerp(yaw);
    for (int y = -8; y <= 8; y++)
        for (int x = -8; x <= 8; x++)
        {
            int ahead = (x * fx + y * fy) >> 8;                    // 16 = egy képpont
            int side = (x * fy - y * fx) >> 8;
            side = side < 0 ? -side : side;
            int edge = ahead < -72 ? 99 : side * 2 + ahead - 104;  // A háromszög széle 0
            if (edge <= 0 && ahead > -64 + side / 2)
                ui_row(MAP_Y + y)[MAP_X + x] = edge > -36 || ahead < -40 + side / 2 ? UI_INK : UI_WHITE;
        }
}

static void draw_map(const Hero heroes[], int count, int local)
{
    int px = heroes[local].x >> 10, pz = heroes[local].z >> 10; // Negyed mező = képpont
    draw_ground(px, pz);
    draw_marks(px, pz);
    for (int i = 0; i < count; i++)
    {
        if (i == local)
            continue;
        int32_t dx = (heroes[i].x >> 10) - px, dy = (heroes[i].z >> 10) - pz;
        int32_t distance = fx_length(dx, dy);
        if (distance > MAP_RADIUS - 4)
        {
            // Messzi társ: a korong szélén mutatja az irányt.
            dx = dx * (MAP_RADIUS - 4) / distance;
            dy = dy * (MAP_RADIUS - 4) / distance;
        }
        draw_dot(dx, dy, UI_RAMP(RAMP_SKIN + heroes[i].look.skin, 3));
    }
    draw_arrow(heroes[local].yaw);
}

static int arc_level(int value, int max)
{
    return max > 0 ? value * RING_LEVELS / max : 0;
}

static void draw_play(const Hero heroes[], int count, int local, bool all)
{
    const Hero *hero = &heroes[local];
    const Stats *stats = &hero->fighter.stats;

    if (all)
    {
        ui_background(SHEET_PLAY, 0, 0, UI_WIDTH, TAB_Y);
        draw_pet();
    }
    for (int i = 0; i < SKILL_SLOTS; i++)
    {
        int state = skill_state(hero, i);
        if (all || state != drawn_skill[i])
            draw_skill(hero, i);
        drawn_skill[i] = state;
    }

    int potion = hero->potions + (hero->potion_wait + COMBAT_FPS - 1) / COMBAT_FPS * 256;
    if (all || potion != drawn_potion)
        draw_quick(hero);
    drawn_potion = potion;

    int life = arc_level(hero->fighter.hp, stats->value[STAT_HP]);
    int smoke = arc_level(hero->fighter.mana, stats->value[STAT_MANA]);
    if (all || life != drawn_life || smoke != drawn_smoke)
        draw_ring(life, smoke);
    drawn_life = life;
    drawn_smoke = smoke;

    int sky = sky_phase();
    if (all || sky != drawn_sky)
    {
        ui_background(SHEET_PLAY, 121, 2, 15, 15);
        ui_sprite((8 + sky) * 8, SHEET_MARKS, 8, 8, 124, 5, RAMP_GOLD);
    }
    drawn_sky = sky;

    const char *text = notice_left ? notice : world_place_name(hero->x >> 12, hero->z >> 12);
    if (all || text != drawn_text)
        draw_ribbon(text, notice_left);
    drawn_text = text;

    if (all || clock_frames % MAP_FRAMES == 0)
        draw_map(heroes, count, local);
}

void panel_draw(const Hero heroes[], int count, int local)
{
    bool all = changed;
    changed = false;
    clock_frames++;
    if (notice_left)
        notice_left--;

    if (all)
        draw_tabs();
    if (bag_shown)
        bag_draw(&heroes[local]);
    else
        draw_play(heroes, count, local, all);
    ui_flush();
}
