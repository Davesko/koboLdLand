#include "panel.h"
#include "regions.h"
#include "menu_style.h"

#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "bag.h"
#include "craft_panel.h"
#include "craft_work.h"
#include "town.h"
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
static bool atlas_open;
static int active_tab=-1, tracked, detail=-1;
static int aiming=-1;            // Erre a gombra várja a helyet a térképen
static bool aimed;               // Most érintette meg
static int aim_dx, aim_dy;       // Térképi képpont
static int chosen;               // Kijelölt hely a képességfán
static bool crafting;           // A Tudás fülön a mesterség látszik
static bool gifting;            // A Csapat fülön az ajándék
static int quick_hold;          // Mióta nyomja az italgombot
static bool sure;                // Az újraosztás első nyomása megvolt
static bool changed;
static const char *notice, *signal_text;
static int notice_left;
static int clock_frames;

// A legutóbb kirajzolt állapot: csak a változás rajzolódik újra.
static int drawn_skill[SKILL_SLOTS], drawn_life, drawn_smoke, drawn_potion, drawn_sky;
static char drawn_text[64];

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

void panel_signal(const char *text)
{
    signal_text = text;
}

void panel_notice(const char *text)
{
    notice = text;
    notice_left = NOTICE_FRAMES;
}

bool panel_close(void)
{
    if (town_close()) { changed=true; return true; }
    if (atlas_open) { atlas_open=false; changed=true; return true; }
    if (active_tab<0) return false;
    craft_panel_leave();
    active_tab=detail=-1;
    bag_shown = gifting = false;
    changed = true;
    return true;
}

static PanelAction touch_tab(int tab)
{
    atlas_open=false;
    if(tab==active_tab) panel_close();
    else
    {
        active_tab=tab;
        detail=aiming=-1;
        sure=gifting=false;
        craft_panel_leave();
        bag_shown=tab==TAB_BAG;
        if(bag_shown) bag_open();
        changed=true;
    }
    return PANEL_NONE;
}

void panel_craft(int page)
{
    if(active_tab!=TAB_SKILLS) touch_tab(TAB_SKILLS);
    crafting=true;
    craft_panel_open(page);
}

#define QUICK_FRAMES 24

bool panel_quick(bool touching)
{
    if(!quick_hold) return false;
    if(!touching)
    {
        quick_hold=0;
        return true;
    }
    if(++quick_hold>QUICK_FRAMES)
    {
        quick_hold=0;
        panel_craft(PAGE_GOODS);
    }
    return false;
}

int panel_aim(const Hero *hero, int *x, int *y)
{
    if (aimed)
    {
        // Egy térképi képpont negyed mező.
        aimed = false;
        *x = (hero->x >> 8) + aim_dx * 4;
        *y = (hero->z >> 8) + aim_dy * 4;
    }
    const SkillDef *s = aiming >= 0 ? content_skill(hero->skills.id[aiming]) : NULL;
    return s ? s->range : 0;
}

// Harc közben a gazda nem engedi átrendezni a képességeket.
static bool fighting(void)
{
    const HostPacket *v = net_party();
    const PlayerPacket *a = &v->players[net_local_slot()];
    for (int i = 0; i < BOSS; i++)
        if (v->mobs[i].hp && v->mobs[i].state & MOB_ANGRY
            && fx_length(v->mobs[i].x - a->x, v->mobs[i].y - a->y) < 260)
            return true;
    return boss_fighting(&v->boss)
           && fx_length(a->x - BOSS_HOME_X, a->y - BOSS_HOME_Y) < 256;
}

#define TREE_X  6
#define TREE_Y  39
#define TREE_W  46
#define TREE_H  38
#define PANE_X  148

static PanelAction study(int action, int *index)
{
    if (fighting())
    {
        panel_notice("Harcban nem lehet");
        sure = false;
        return PANEL_NONE;
    }
    *index = action;
    return PANEL_STUDY;
}

static PanelAction touch_tree(int x, int y, int *index)
{
    bool was_sure = sure;
    sure = false;
    changed = true;
    if (y < 22 && x < 128)
    {
        crafting = x >= 66;
        if (crafting)
            craft_panel_open(PAGE_RECIPES);
        return PANEL_NONE;
    }
    if (y < 22 && x >= 170)
    {
        sure = !was_sure;
        return was_sure ? study(RESPEC, index) : PANEL_NONE;
    }
    if (x < TREE_X + 3 * TREE_W && y >= TREE_Y)
    {
        chosen = (x < TREE_X ? 0 : (x - TREE_X) / TREE_W) * SKILL_TIERS
                 + fx_clamp((y - TREE_Y) / TREE_H, 0, SKILL_TIERS - 1);
        return PANEL_NONE;
    }
    if (x >= PANE_X && y >= 92 && y < 110)
        return study(LEARN + chosen, index);
    if (x >= PANE_X && y >= 122)
        return study(EQUIP + fx_clamp((x - PANE_X) / 26, 0, SKILL_SLOTS - 1) * SKILL_NODES + chosen, index);
    return PANEL_NONE;
}

PanelAction panel_touch(Hero *hero, int x, int y, int *index)
{
    if (craft_panel_busy())
        return PANEL_NONE;
    if (y >= TAB_Y)
    {
        town_close();
        return touch_tab(fx_clamp((x - 3) / 50, 0, TAB_COUNT - 1));
    }
    if (town_talking())
    {
        *index = town_touch(x, y);
        changed = true;
        return *index < 0 ? PANEL_NONE : PANEL_ACTION;
    }
    if(atlas_open) { panel_close(); return PANEL_NONE; }
    if (bag_shown)
    {
        BagAction action = bag_touch(hero, x, y);
        return action == BAG_LOOK ? PANEL_LOOK : action == BAG_CLASS ? PANEL_CLASS : PANEL_NONE;
    }

    if(active_tab>=0)
    {
        if(active_tab==TAB_QUESTS)
        {
            if(detail<0 && y>=26 && y<26+21*LINES)
                detail=(y-26)/21;
            else if(detail>=0 && y>=115)
            {
                if(x<85) detail=-1;
                else
                {
                    tracked=detail;
                    *index=CLAIM+detail;
                    panel_close();
                    if(journal_ready(&net_party()->rewards[net_local_slot()].journal,tracked)) return PANEL_ACTION;
                }
            }
        }
        else if(active_tab==TAB_PARTY)
        {
            // Egy társ sora hozzá visz, az alsó gomb haza.
            int row=(y-26)/31;
            if(gifting)
            {
                if(y<22) gifting=false;
                else craft_panel_touch(hero,x,y);
                changed=true;
                return PANEL_NONE;
            }
            if(y>=121 && x>=128) { panel_close(); return PANEL_HOME; }
            if(y>=26 && row<NET_MAX_PLAYERS && row!=net_local_slot() && net_party()->players[row].id)
            {
                if(x>=160 && x<203)
                {
                    gifting=changed=true;
                    craft_panel_gift(row);
                    return PANEL_NONE;
                }
                *index=row;
                panel_close();
                return PANEL_JOIN;
            }
        }
        else if(active_tab==TAB_SKILLS)
        {
            if(!crafting || y<22) return touch_tree(x,y,index);
            craft_panel_touch(hero,x,y);
            return PANEL_NONE;
        }
        else panel_close();
        changed=true;
        return PANEL_NONE;
    }
    if (aiming >= 0)
    {
        int dx = x - MAP_X, dy = y - MAP_Y;
        if (dx * dx + dy * dy <= MAP_RADIUS * MAP_RADIUS)
        {
            aim_dx = dx;
            aim_dy = dy;
            aimed = true;
            *index = aiming;
            aiming = -1;
            return PANEL_SKILL;
        }
    }
    bool left = x < 3 + BUTTON_W;
    if (!left && x < 199)
    {
        if(y>=132 && near_gate(hero->x>>12,hero->z>>12)) return PANEL_PASSAGE;
        const Npc *npc=town_near(hero->x>>12,hero->z>>12);
        if(y>=132 && npc) { town_open(npc); changed=true; return PANEL_NONE; }
        if(y>=132) touch_tab(TAB_QUESTS);
        else { atlas_open=true; changed=true; }
        return PANEL_NONE;
    }
    if (y >= QUICK_Y)
    {
        if (left)
        {
            quick_hold = 1; // Elengedéskor dől el, panel_quick()
            return PANEL_NONE;
        }
        return PANEL_PET;
    }
    *index = (y >= 56 ? 2 : 0) + !left;
    const SkillDef *skill = content_skill(hero->skills.id[*index]);
    if (!skill)
        return touch_tab(TAB_SKILLS);
    if (skill->target != TARGET_GROUND)
    {
        aiming = -1;
        return PANEL_SKILL;
    }
    if (aiming == *index)
        aiming = -1; // Még egyszer megnyomva: mégse
    else if (hero->skills.cooldown[*index] || hero->fighter.mana < skill_mana_cost(skill, &hero->fighter))
        panel_notice("Még nem áll készen");
    else
        aiming = *index;
    return PANEL_NONE;
}

static void draw_tabs(void)
{
    static const char *names[]={"Táska","Tudás","Napló","Csapat","Menü"};
    wood(156,36);
    ui_fill(0,156,256,1,UI_INK);
    for(int i=0;i<TAB_COUNT;i++)
    {
        int x=4+i*50;
        card(x,157,48,35,i==active_tab?DEEP:INK);
        ui_sprite(i*24,SHEET_TABS,22,22,x+13,157,RAMP_GOLD);
        ui_text_center(x+24,178,names[i],i==active_tab?MINT:PAPER,false);
    }
}

// Van-e hatótávon belül olyan célpont, amire most rá tud épülni.
static bool combo_ready(const Hero *hero, int slot)
{
    const SkillDef *s = content_skill(hero->skills.id[slot]);
    if (!s || s->combo == STATUS_NONE || hero->skills.cooldown[slot]
        || hero->fighter.mana < skill_mana_cost(s, &hero->fighter))
        return false;
    const HostPacket *v = net_party();
    int lock = v->players[net_local_slot()].lock;
    bool single = s->target == TARGET_ENEMY || s->target == TARGET_ENEMY_AREA;
    int best = s->range + s->radius, near = -1;
    for (int i = 0; i < MOB_COUNT; i++)
    {
        const ArenaMob *m = &v->mobs[i];
        if (!m->hp || (single && lock && i != lock - 1))
            continue;
        int d = fx_length(m->x - (hero->x >> 8), m->y - (hero->z >> 8));
        if (d > best)
            continue;
        if (!single && mob_has(m, s->combo))
            return true;
        near = i;
        best = single ? d : best;
    }
    return single && near >= 0 && mob_has(&v->mobs[near], s->combo);
}

static void draw_skill(const Hero *hero, int slot)
{
    const SkillDef *skill = content_skill(hero->skills.id[slot]);
    int x = skill_pos[slot][0], y = skill_pos[slot][1];
    ui_background(SHEET_PLAY,x,y,BUTTON_W,SKILL_H);
    if (!skill)
    {
        ui_text_center(x + BUTTON_W / 2, y + 19, "+", UI_TAN, true);
        return;
    }

    int wait = hero->skills.cooldown[slot];
    int cost = skill_mana_cost(skill, &hero->fighter);
    bool affordable = hero->fighter.mana >= cost;
    char text[16];

    ui_skill(skill->id, x + 11, y + 4);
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
    // Arany, lüktető keret: most érdemes. Fehér: helyet vár a térképen.
    if (slot == aiming || combo_ready(hero, slot))
    {
        int color = slot == aiming ? UI_WHITE : clock_frames & 16 ? UI_CREAM : GOLD;
        for (int i = 0; i < 3; i++)
            ui_outline(x + i, y + i, BUTTON_W - 2 * i, SKILL_H - 2 * i, color);
    }
}

// Amitől a gomb képe függ, egy számban.
static int skill_state(const Hero *hero, int slot)
{
    const SkillDef *skill = content_skill(hero->skills.id[slot]);
    if (!skill)
        return 0;
    int light = slot == aiming ? 3 : combo_ready(hero, slot) ? 1 + !!(clock_frames & 16) : 0;
    int cost = skill_mana_cost(skill, &hero->fighter);
    // Elég másodpercenként néhányszor lépni.
    return (hero->skills.cooldown[slot] + 9) / 10 * 2 + (hero->fighter.mana >= cost)
           + light * 1024 + skill->id * 4096;
}

static void draw_quick(const Hero *hero)
{
    char text[8];
    ui_background(SHEET_PLAY,3,QUICK_Y,BUTTON_W,QUICK_H);
    int good = craft_mine.quick, have = good ? craft_have(&craft_mine, GOOD_BASE + good) : hero->potions;
    if (good)
        craft_icon(GOOD_BASE + good, 3 + 6, QUICK_Y + 3, true);
    else
        ui_sprite(0, SHEET_QUICK, 32, 32, 3 + 6, QUICK_Y + 3, RAMP_GOLD);
    if (!have || hero->potion_wait)
        ui_darken(3 + 4, QUICK_Y + 4, BUTTON_W - 8, QUICK_H - 8);
    if (hero->potion_wait && have)
        snprintf(text, sizeof(text), "%d", (hero->potion_wait + COMBAT_FPS - 1) / COMBAT_FPS);
    else
        snprintf(text, sizeof(text), "x%d", have);
    ui_text(3 + 39, QUICK_Y + 22, text, UI_CREAM, true);
}

// Ami éppen hat: ital, étel, mellékhatás és fegyverolaj a térkép négy sarkánál.
static void draw_boosts(int local)
{
    static const uint8_t at[4][2] = { { 60, 16 }, { 180, 16 }, { 60, 114 }, { 180, 114 } };
    const CraftSeat *s = &net_party()->craft.seats[local];
    const uint8_t goods[4] = { s->brew, s->meal, s->trip, s->oil };
    const uint8_t left[4] = { s->brew_left, s->meal_left, s->trip_left, s->oil_left };
    for (int i = 0; i < 4; i++)
    {
        int x = at[i][0], y = at[i][1];
        ui_background(SHEET_PLAY, x, y, 16, 19);
        const GoodDef *g = craft_good(goods[i]);
        if (!g)
            continue;
        craft_icon(GOOD_BASE + goods[i], x, y, false);
        int length = left[i] * 4 * 14 / g->seconds;
        ui_fill(x, y + 16, 16, 3, UI_INK);
        ui_fill(x + 1, y + 17, length > 14 ? 14 : length, 1, left[i] < 4 ? ROSE : MINT);
    }
}

// A gyűjtés sávja a szalag helyén: a zöld részen kell megállítani.
static void draw_gather(void)
{
    int from, to;
    gather_window(&from, &to);
    ui_background(SHEET_PLAY, 57, 134, 142, 22);
    ui_fill(64, 140, 128, 11, UI_INK);
    ui_fill(65, 141, 126, 9, UI_EMPTY);
    ui_fill(65 + 126 * from / 1000, 141, 126 * (to - from) / 1000, 9, gather_now() ? UI_SMOKE : UI_SMOKE_DARK);
    ui_fill(64 + 126 * craft_gather.frame / craft_gather.length, 138, 3, 15, UI_WHITE);
    for (int i = 0; i < GATHER_ROUNDS; i++)
        ui_fill(66 + i * 8, 136, 6, 3, i < craft_gather.hits ? GOLD : i < craft_gather.round ? ROSE : UI_INK);
}

static void draw_pet(void)
{
    ui_background(SHEET_PLAY,199,QUICK_Y,BUTTON_W,QUICK_H);
    ui_sprite(32, SHEET_QUICK, 32, 32, 199 + 11, QUICK_Y + 3, RAMP_GOLD);
    if (!net_party()->players[net_local_slot()].pet) ui_darken(199 + 4, QUICK_Y + 4, BUTTON_W - 8, QUICK_H - 8);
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
        case PROP_HALL: case PROP_BOAT: case PROP_TOWER: return 4;
        case PROP_STALL:        return 5;
        case PROP_PILLAR:       return 6;
        case PROP_WALL: case PROP_GRAVE: case PROP_CRYSTAL: return 3;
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
        if (i == local || !net_party()->players[i].id)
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
    const HostPacket *v=net_party();
    for(int i=0;i<MOB_COUNT;i++)
    {
        int x=v->mobs[i].x/4-px,z=v->mobs[i].y/4-pz;
        if(!v->mobs[i].hp || x*x+z*z>=46*46) continue;
        if(i==v->players[local].lock-1)
            for(int a=-5;a<=5;a++)
                for(int b=-5;b<=5;b++)
                    if(a*a+b*b<=29 && a*a+b*b>10 && on_map(x+a,z+b)) ui_row(MAP_Y+z+b)[MAP_X+x+a]=UI_WHITE;
        draw_dot(x,z,v->mobs[i].state&MOB_ANGRY || i==BOSS?ROSE:UI_GOLD);
    }
    // A saját mesterségem lelőhelyei a térképen.
    for(int i=0;i<node_count();i++)
    {
        const Node *n=node_at(i);
        int x=n->x*4+2-px,z=n->z*4+2-pz;
        if(x*x+z*z>=47*47 || !craft_master_of(craft_mine.prof,n->group) || craft_node_taken(&v->craft,i)) continue;
        for(int k=-2;k<=2;k++)
            for(int j=-2+(k<0?-k:k);j<=2-(k<0?-k:k);j++)
                ui_row(MAP_Y+z+k)[MAP_X+x+j]=k || j?BLUE:UI_WHITE;
    }
    const Journal *journal=&v->rewards[local].journal;
    for(int i=0;i<town_count;i++)
    {
        int x=npcs[i].x*4+2-px,z=npcs[i].z*4+2-pz;
        if(npcs[i].shape!=LOOK_NONE && x*x+z*z<47*47 && town_here(&npcs[i]))
            draw_dot(x,z,npcs[i].line>=0 && !journal_taken(journal,npcs[i].line)?GOLD:MINT);
    }
    const Quest *q=journal_current(journal,tracked);
    int tx,tz;
    if(town_goal(journal,tracked,&tx,&tz))
    {
        waypoint(px/4,pz/4,&tx,&tz);
        for(int i=0;i<MOB_COUNT;i++) {
            const ArenaMob *m=&v->mobs[i];
            if(m->hp && m->kind==q->mob && journal_taken(journal,tracked) && fx_length(m->x/4-px,m->y/4-pz)<64) {
                tx=m->x/16;
                tz=m->y/16;
                break;
            }
        }
        int x=tx*4-px,z=tz*4-pz;
        int d=fx_length(x,z);
        if(d>47) { x=x*47/d; z=z*47/d; }
        if(d>0) {
            int length=fx_length(x,z);
            for(int step=10;step<length-3;step+=5)
                draw_dot(x*step/length,z*step/length,GOLD);
        }
        draw_dot(x,z,GOLD);
    }
    draw_arrow(heroes[local].yaw);
    const SkillDef *s = aiming >= 0 ? content_skill(heroes[local].skills.id[aiming]) : NULL;
    if (!s)
        return;
    // A hatótáv köre, azon kívül sötétebb.
    int range = s->range / 4;
    for (int y = -MAP_RADIUS; y <= MAP_RADIUS; y++)
        for (int x = -MAP_RADIUS; x <= MAP_RADIUS; x++)
        {
            int d = x * x + y * y;
            if (on_map(x, y) && d > (range - 1) * (range - 1)
                && (d <= (range + 1) * (range + 1) || (x + y) & 1))
                ui_row(MAP_Y + y)[MAP_X + x] = d <= (range + 1) * (range + 1) ? UI_WHITE : UI_INK;
        }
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
        ui_background(SHEET_PLAY,0,0,UI_WIDTH,156);
        draw_pet();
    }
    for (int i = 0; i < SKILL_SLOTS; i++)
    {
        int state = skill_state(hero, i);
        if (all || state != drawn_skill[i])
            draw_skill(hero, i);
        drawn_skill[i] = state;
    }

    int potion = (craft_mine.quick ? craft_have(&craft_mine, GOOD_BASE + craft_mine.quick) : hero->potions)
                 + craft_mine.quick * 128 + (hero->potion_wait + COMBAT_FPS - 1) / COMBAT_FPS * 65536;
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
        ui_background(SHEET_PLAY,121,2,15,15);
        ui_sprite((8 + sky) * 8, SHEET_MARKS, 8, 8, 124, 5, RAMP_GOLD);
    }
    drawn_sky = sky;

    if(all || clock_frames%10==0)
    {
        draw_boosts(local);
        char status[16];
        ui_background(SHEET_PLAY,58,0,56,13);
        ui_background(SHEET_PLAY,143,0,56,13);
        snprintf(status,sizeof(status),"%d HP",hero->fighter.hp);
        ui_text(67,1,status,ROSE,true);
        snprintf(status,sizeof(status),"%d MP",hero->fighter.mana);
        ui_text(189-ui_text_width(status),1,status,MINT,true);
    }
    const char *text = notice_left ? notice : world_place_name(hero->x >> 12, hero->z >> 12);
    const Journal *journal=&net_party()->rewards[local].journal;
    bool ready=journal_ready(journal,tracked);
    if(!notice_left && ready) text="Napló: jutalom vár";
    const Passage *gate=near_gate(hero->x>>12,hero->z>>12);
    const Npc *npc=town_near(hero->x>>12,hero->z>>12);
    const char *hint;
    static char line[64];
    const HostPacket *party=net_party();
    bool inside=dungeon(habitat(hero->x>>12,hero->z>>12));
    const char *task=inside?hall_goal_text(&party->hall):NULL;
    if(!notice_left) {
        int best=150*150;
        const ArenaMob *near=NULL;
        for(int i=0;i<MOB_COUNT;i++) {
            const ArenaMob *m=&party->mobs[i];
            int x=m->x-(hero->x>>8),z=m->y-(hero->z>>8);
            if(m->hp && x*x+z*z<best) { best=x*x+z*z; near=m; }
        }
        if(inside && party->mobs[0].warning && party->hall.blow) text=hall_blow_text(party->hall.blow);
        else if(inside && party->hall.shield) text="Védik! Előbb a segítőit";
        else if(task && party->hall.done<party->hall.need) text=task;
        else if(inside && party->hall.goal==GOAL_WAIT) text=task;
        else if(near && !ready) {
            snprintf(line,sizeof(line),"%s%s %d",inside?(party->wave==0?"1/3 ":party->wave==1?"2/3 ":"3/3 "):"",
                     content_mob(near->kind)->name,near->level);
            text=line;
        }
        else if(inside && party->wave==3) text="Megtisztítva";
    }
    if(aiming>=0) text="Hova? Bökj a térképre";
    else if(signal_text) text=signal_text;
    else if(gate) text=gate->label;
    else if(npc)
    {
        snprintf(line,sizeof(line),"A: %s",npc->name);
        text=line;
    }
    else if((hint=craft_work_hint(hero)) && !notice_left) text=hint;
    else if(net_state()==NET_LOST) text="Megszakadt a kapcsolat";
    if (craft_gather.node>=0)
    {
        draw_gather();
        text = "";
    }
    else if (all || strcmp(text,drawn_text))
        draw_ribbon(text, notice_left || aiming>=0 || text==signal_text);
    snprintf(drawn_text,sizeof(drawn_text),"%s",text);

    if (all || clock_frames % MAP_FRAMES == 0)
        draw_map(heroes, count, local);
}

static const char *status_text(const SkillDef *s, char *out, int size)
{
    int whole = s->status_time / 10, tenth = s->status_time % 10;
    static const char *formats[STATUS_COUNT] = {
        [STATUS_STUN] = "Kábít", [STATUS_SLOW] = "Lassít", [STATUS_POISON] = "Mérgez",
        [STATUS_REGEN] = "Gyógyít", [STATUS_ATTACK_UP] = "Erősít", [STATUS_GUARD] = "Véd",
        [STATUS_MARK] = "Megjelöl",
    };
    if (s->status == STATUS_NONE)
        return "";
    if (s->status == STATUS_STUN)
        snprintf(out, size, "%s: %d,%d mp", formats[s->status], whole, tenth);
    else
        snprintf(out, size, "%s: %d%%, %d mp", formats[s->status], s->status_value, whole);
    return out;
}

static void draw_tree(const NetReward *r)
{
    static const char *targets[] = { "Egy célpont", "Célpont körül", "Körülötted", "Térképen célzod",
                                     "Magadra", "Egy társra", "A csapatra" };
    static const char *needs[STATUS_COUNT] = { [STATUS_STUN] = "kábult", [STATUS_SLOW] = "lassított",
                                               [STATUS_POISON] = "mérgezett", [STATUS_MARK] = "megjelölt" };
    SkillBook book;
    memcpy(book.rank, r->rank, sizeof(book.rank));
    int cls = r->progress.class_id, points = skill_points_left(&r->progress, &book);
    char buf[64];

    snprintf(buf, sizeof(buf), "%d pont", points);
    label(134, 8, points ? MINT : MUTE, buf);
    card(170, 4, 82, 17, sure ? GOLD : SLATE);
    ui_text_center(211, 8, sure ? "Biztos?" : "Újraosztás", sure ? NIGHT : PAPER, false);

    for (int b = 0; b < SKILL_BRANCHES; b++)
    {
        int x = TREE_X + b * TREE_W;
        ui_text_center(x + TREE_W / 2 - 1, 26, skill_branch(cls, b), GOLD, true);
        for (int t = 0; t < SKILL_TIERS; t++)
        {
            int node = b * SKILL_TIERS + t, y = TREE_Y + t * TREE_H;
            const SkillDef *s = skill_at(cls, node);
            if (!s)
                continue;
            if (t)
                ui_fill(x + TREE_W / 2 - 2, y - 4, 3, 5, book.rank[node] ? GOLD : UI_INK);
            card(x + 1, y, TREE_W - 3, TREE_H - 3, node == chosen ? DEEP : INK);
            ui_skill(s->id, x + 6, y);
            if (!book.rank[node])
                ui_darken(x + 3, y + 2, TREE_W - 7, TREE_H - 7);
            for (int k = 0; k < SKILL_RANK_MAX; k++) // Rang
                ui_fill(x + 7 + k * 6, y + 31, 4, 2, k < book.rank[node] ? GOLD : UI_EMPTY);
            if (skill_can_learn(&book, &r->progress, node))
                ui_outline(x + 1, y, TREE_W - 3, TREE_H - 3, MINT);
            else if (node == chosen)
                ui_outline(x + 1, y, TREE_W - 3, TREE_H - 3, PAPER);
        }
    }

    const SkillDef *s = skill_at(cls, chosen);
    card(PANE_X - 3, 24, 110, 130, INK);
    if (!s)
        return;
    int rank = book.rank[chosen], y = 28;
    label(PANE_X, y, GOLD, ui_name(s->name));
    label(PANE_X, y += 11, MUTE, targets[s->target]);
    if (s->damage_pct)
        snprintf(buf, sizeof(buf), "Sebzés: %d%%", s->damage_pct);
    else if (s->heal_pct)
        snprintf(buf, sizeof(buf), "Gyógyítás: %d%%", s->heal_pct);
    if (s->damage_pct || s->heal_pct)
        label(PANE_X, y += 11, PAPER, buf);
    if (s->status)
        label(PANE_X, y += 11, PAPER, status_text(s, buf, sizeof(buf)));
    if (s->combo)
    {
        snprintf(buf, sizeof(buf), "%s: +%d%%", needs[s->combo], s->combo_pct);
        label(PANE_X, y += 11, MINT, buf);
    }
    snprintf(buf, sizeof(buf), "%d füst, %d mp", s->mana_pct * r->max_mana / 100, s->cooldown / 10);
    label(PANE_X, 81, BLUE, buf);

    bool can = skill_can_learn(&book, &r->progress, chosen);
    card(PANE_X, 92, 104, 18, can ? GOLD : SLATE);
    if (can)
        snprintf(buf, sizeof(buf), rank ? "Fejlesztés" : "Megtanulás");
    else if (rank >= SKILL_RANK_MAX)
        snprintf(buf, sizeof(buf), "Teljes rang");
    else if (r->progress.level < s->level)
        snprintf(buf, sizeof(buf), "%d. szinttől", s->level);
    else if (chosen % SKILL_TIERS && !book.rank[chosen - 1])
        snprintf(buf, sizeof(buf), "Előbb a fölötte lévő");
    else
        snprintf(buf, sizeof(buf), "Nincs pont");
    ui_text_center(PANE_X + 52, 97, buf, can ? NIGHT : MUTE, false);

    label(PANE_X, 112, rank ? PAPER : MUTE, "Melyik gombra?");
    for (int k = 0; k < SKILL_SLOTS; k++)
    {
        int x = PANE_X + k * 26;
        bool here = r->bar[k] == s->id;
        card(x, 124, 25, 28, here ? DEEP : SLATE);
        if (r->bar[k])
            ui_skill_small(r->bar[k], x + 1, 125);
        else
            ui_text_center(x + 13, 131, "+", MUTE, false);
        // Melyik sarokban van a harci képernyőn.
        ui_fill(x + 3 + (k & 1) * 15, 148, 4, 2, k < 2 ? GOLD : ROSE);
        if (here)
            ui_outline(x, 124, 25, 28, GOLD);
    }
}

static void book(const Hero *hero,int local)
{
    const HostPacket *v=net_party();
    const NetReward *r=&v->rewards[local];
    const Journal *j=&r->journal;
    static const char *lines[]={"Főszál","Utak","Vadászat","Csapat","Bársony","Gá"};
    static const char *heads[]={"Táska","Képességek","Küldetésnapló","Csapat","Irányítás"};
    char buf[64];
    wood(0,156);
    if(active_tab==TAB_SKILLS || gifting)
    {
        // Két gomb vált a képességfa és a mesterség közt.
        if(craft_panel_whole()) { craft_panel_draw(hero); return; }
        if(notice_left) label(10,10,ROSE,notice);
        else if(gifting)
        {
            snprintf(buf,sizeof(buf),"Ajándék: %s",class_name(v->rewards[craft_panel_friend()].progress.class_id));
            label(10,10,GOLD,buf);
        }
        else
            for(int i=0;i<2;i++)
            {
                card(4+i*62,3,60,19,i==crafting?DEEP:SLATE);
                ui_text_center(34+i*62,8,i?"Mesterség":"Harc",i==crafting?MINT:PAPER,false);
            }
    }
    else label(10,10,GOLD,heads[active_tab]);
    if(active_tab!=TAB_SKILLS) label(175,10,MUTE,"START  vissza");
    if(active_tab==TAB_QUESTS)
    {
        if(detail<0)
        {
            for(int i=0;i<LINES;i++)
            {
                const Quest *q=journal_current(j,i);
                bool taken=journal_taken(j,i);
                int y=26+21*i;
                card(5,y,246,20,tracked==i?DEEP:INK);
                label(12,y+5,tracked==i?MINT:MUTE,lines[i]);
                label(68,y+5,taken?PAPER:MUTE,q?q->title:"Teljesítve");
                if(!q) continue;
                snprintf(buf,sizeof(buf),"%d/%d",j->count[i],q->count);
                label(226,y+5,journal_ready(j,i)?GOLD:taken?MINT:MUTE,taken?buf:"új");
            }
        }
        else
        {
            card(4,25,248,91,INK);
            const Quest *q=journal_current(j,detail);
            if(q)
            {
                label(12,33,PAPER,q->title);
                label(12,50,MUTE,q->story);
                label(12,67,MINT,q->goal);
                snprintf(buf,sizeof(buf),"%d / %d   +%d XP   +%d garas%s",j->count[detail],q->count,q->xp,q->garas,
                    q->gift==GIFT_UNIQUE?"   egyedi":q->gift?"   tárgy":"");
                label(12,84,GOLD,buf);
                int a,b;
                if(town_goal(j,detail,&a,&b)) {
                    int x=v->players[local].x/16,z=v->players[local].y/16;
                    const char *step=waypoint(x,z,&a,&b);
                    int dx=a-x,dz=b-z;
                    int d=fx_sqrt_int(dx*dx+dz*dz);
                    if(d<=2) snprintf(buf,sizeof(buf),"%s  -  Itt vagy",step);
                    else snprintf(buf,sizeof(buf),"%s   %s%s   %d mező",step,
                        dz<-1?"É":dz>1?"D":"",dx<-1?"Ny":dx>1?"K":"",d);
                    label(12,101,MINT,buf);
                    if(!journal_taken(j,detail))
                    {
                        snprintf(buf,sizeof(buf),"Nála: %s",town_giver(detail)->name);
                        label(244-ui_text_width(buf),33,GOLD,buf);
                    }
                }
            }
            else label(12,43,MINT,"A szál lezárult.");
            card(7,119,72,31,SLATE);
            label(21,131,PAPER,"Vissza");
            card(85,119,164,31,GOLD);
            ui_text_center(167,129,!q?"Bezárás":journal_ready(j,detail)?"Jutalom átvétele":"Követés",NIGHT,false);
        }
    }
    if(gifting)
    {
        craft_panel_draw(hero);
        return;
    }
    if(active_tab==TAB_SKILLS && !crafting)
        draw_tree(r);
    else if(active_tab==TAB_SKILLS)
    {
        if(craft_mine.prof)
        {
            const char *name=craft_prof_name(craft_mine.prof);
            label(248-ui_text_width(name),4,GOLD,name);
            snprintf(buf,sizeof(buf),"%d / %d",craft_mine.skill,craft_skill_cap(&craft_mine));
            label(248-ui_text_width(buf),14,craft_rank_price(&craft_mine)?ROSE:MINT,buf);
        }
        craft_panel_draw(hero);
    }
    if(active_tab==TAB_PARTY)
    {
        for(int i=0;i<NET_MAX_PLAYERS;i++)
        {
            int y=26+i*31;
            const NetReward *other=&v->rewards[i];
            card(7,y,242,29,i==local?DEEP:INK);
            if(!v->players[i].id) { label(15,y+9,MUTE,"Szabad hely"); continue; }
            snprintf(buf,sizeof(buf),"%s %d.",class_name(other->progress.class_id),other->progress.level);
            label(15,y+4,PAPER,buf);
            int craft=i==local?craft_mine.prof|craft_mine.rank<<4:v->players[i].craft;
            if(craft&15) label(21+ui_text_width(buf),y+4,GOLD,craft_title(craft&15,craft>>4));
            if(!other->hp) snprintf(buf,sizeof(buf),"Elterült! Felsegítés: %d%%",other->lift*100/LIFT_FRAMES);
            else snprintf(buf,sizeof(buf),"HP %d/%d    MP %d/%d",other->hp,other->max_hp,other->mana,other->max_mana);
            label(15,y+16,other->hp?MINT:ROSE,buf);
            if(i==local) { label(228,y+9,MUTE,"Te"); continue; }
            card(160,y+15,42,13,GOLD);
            ui_text_center(181,y+16,"Adok",NIGHT,false);
            card(205,y+15,41,13,SLATE);
            ui_text_center(225,y+16,"Oda",PAPER,false);
        }
        card(7,121,117,31,INK);
        snprintf(buf,sizeof(buf),"Kötelék %d / %d",bond_level(v->bond),BOND_LEVELS);
        label(13,125,GOLD,buf);
        snprintf(buf,sizeof(buf),"Titkok %d / %d",town_secrets(),town_secret_count());
        label(13,138,MUTE,buf);
        card(128,121,121,31,GOLD);
        ui_text_center(188,131,"Haza Alsókortyba",NIGHT,false);
    }
    if(active_tab==TAB_MENU)
    {
        card(4,25,248,126,INK);
        label(12,31,PAPER,"A   Ütés, beszéd. Tartsd, villanáskor engedd el!");
        label(12,45,PAPER,"Y   Gurulás       B   Ugrás");
        label(12,59,PAPER,"X   Röviden: célváltás. Hosszan: elenged");
        label(12,73,PAPER,"L / R   Kamera       SELECT   Napszak");
        label(12,87,MINT,"Nagy varázslat: ikon, aztán a térkép");
        label(12,101,MINT,"Lelőhely: A, majd a zöldben újra A");
        label(12,118,GOLD,"START a harctéren kilép.");
        label(12,135,MUTE,"A próba nem ment az SD-kártyára.");
    }
}

// Az egész felszín, mezőnként 5/8 képpont.
#define CHART_W (REGION_WIDTH * 5 / 8)
#define CHART_H (OUTDOOR_DEPTH * 5 / 8)
#define CHART_X 8
#define CHART_Y 20

static uint8_t chart[CHART_H][CHART_W];
static bool chart_ready;

static int chart_x(int x) { return CHART_X+x*5/8; }
static int chart_y(int z) { return CHART_Y+z*5/8; }

// Bent a bejárat helyét adja, mert a szobák nincsenek a térképen.
static void surface(int *x,int *z)
{
    if(!indoor(*z)) return;
    const Passage *gate=&gates[inner_gate(*x,*z)];
    *x=gate->x;
    *z=gate->z;
}

static void draw_atlas(const Hero *h,int local)
{
    if(!chart_ready)
    {
        for(int y=0;y<CHART_H;y++)
            for(int x=0;x<CHART_W;x++)
            {
                int a=x*8/5,b=y*8/5;
                GroundId g=world_ground(a,b);
                // Ugyanazok a színek, mint a kerek térképen.
                int c=UI_GROUND+2*(g==GROUND_BRIDGE?GROUND_PATH:g)+((x*13+y*3)%11==0);
                PropId p=world_prop(a,b);
                if(p==PROP_TREE) c=UI_SMOKE_DARK;
                else if(p==PROP_WALL || p==PROP_HOUSE || p==PROP_HALL) c=NIGHT;
                chart[y][x]=c;
            }
        chart_ready=true;
    }
    wood(0,156);
    label(10,6,MINT,"Zöldhon");
    label(92,6,GOLD,"Hamuföld");
    label(146,6,BLUE,"Fagyperem");
    ui_outline(CHART_X-1,CHART_Y-1,CHART_W+2,CHART_H+2,NIGHT);
    for(int y=0;y<CHART_H;y++) memcpy(ui_row(y+CHART_Y)+CHART_X,chart[y],CHART_W);
    for(int i=8;i<12;i+=2)
        for(int a=gates[i].x+3;a<gates[i+1].x;a+=4)
            ui_fill(chart_x(a),chart_y(gates[i].z),1,1,BLUE);
    for(int i=0;i<gate_count;i++)
    {
        const Passage *g=&gates[i];
        if(indoor(g->z)) continue;
        int x=chart_x(g->x),y=chart_y(g->z);
        bool hall=i>=HALL_GATE && i<HALL_GATE+2*HALL_COUNT;
        ui_fill(x-2,y-2,5,5,NIGHT);
        ui_fill(x-1,y-1,3,3,hall?PLUM:i>=8 && i<12?BLUE:GOLD);
    }
    int x=h->x>>12,z=h->z>>12,a,b;
    surface(&x,&z);
    if(town_goal(&net_party()->rewards[local].journal,tracked,&a,&b))
    {
        surface(&a,&b);
        ui_outline(chart_x(a)-3,chart_y(b)-3,7,7,ROSE);
    }
    ui_fill(chart_x(x)-1,chart_y(z)-1,3,3,PAPER);
    static const struct { const char *name; uint8_t color; } key[]={
        {"Te",PAPER},{"Küldetés",ROSE},{"Bejárat",GOLD},{"Dungeon",PLUM},{"Rév",BLUE}};
    for(int i=0;i<5;i++) label(195,24+i*18,key[i].color,key[i].name);
    label(8,143,MINT,world_place_name(h->x>>12,h->z>>12));
    label(195,143,MUTE,"Vissza");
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
    if(town_talking())
    {
        if(all || clock_frames%10==0) town_panel(local);
    }
    else if(atlas_open)
    {
        if(all || clock_frames%10==0) draw_atlas(&heroes[local],local);
    }
    else if (bag_shown)
        bag_draw(&heroes[local]);
    else if(active_tab>=0)
    {
        if(all || clock_frames%10==0 || (craft_panel_busy() && clock_frames&1)) book(&heroes[local],local);
    }
    else draw_play(heroes, count, local, all);
    ui_flush();
}
