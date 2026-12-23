#include "panel.h"
#include "regions.h"
#include "menu_style.h"

#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bag.h"
#include "chest.h"
#include "names.h"
#include "craft_panel.h"
#include "craft_work.h"
#include "drops.h"
#include "choice.h"
#include "den_ui.h"
#include "flock.h"
#include "happen_ui.h"
#include "market.h"
#include "pets.h"
#include "route.h"
#include "stable.h"
#include "tavern_ui.h"
#include "story.h"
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

// A Mentés gomb a Menü fül alján
#define SAVE_BTN_X 178
#define SAVE_BTN_Y 128
#define SAVE_BTN_W 70
#define SAVE_BTN_H 20

enum { TAB_BAG, TAB_SKILLS, TAB_QUESTS, TAB_PARTY, TAB_MENU, TAB_COUNT };

#define MATE_ROW 23 // Egy társ sora a Csapat fülön, négy fér el

static const uint8_t skill_pos[SKILL_SLOTS][2] = { { 3, 3 }, { 199, 3 }, { 3, 57 }, { 199, 57 } };

// Az élet és a füst íve: a gyűrű képpontjai és a magasságuk az íven.
static struct
{
    uint8_t x, y;
    uint8_t level; // 0 lent, RING_LEVELS - 1 fent
    bool right;
} ring[RING_MAX];
static int ring_count;

static bool bag_shown, chest_shown;
static enum { ATLAS_CLOSED, ATLAS_LOCAL, ATLAS_WORLD } atlas_open; // Nagy térkép
static int active_tab=-1, tracked, detail=-1;
static bool changed;
static int zoom=1;
static bool dragging;
static void set_zoom(int x)
{
    int next=1+fx_clamp(x-156+6,0,91)/13;
    if(next!=zoom) { zoom=next; changed=true; }
}

void panel_zoom_drag(const Input *input)
{
    if(!(input->held&KEY_TOUCH) || !atlas_open || (input->pressed&KEY_TOUCH))
        dragging=false;
    if(dragging) set_zoom(input->touch_x);
}

static int atlas_realm=-1;       // A világtérképen másik világ, -1: ahol vagyok
static struct { int x, z; bool set; } pin; // A térképen megjelölt saját cél
static int aiming=-1;            // Erre a gombra várja a helyet a térképen
static bool aimed;               // Most érintette meg
static int aim_dx, aim_dy;       // Térképi képpont
static int chosen;               // Kijelölt hely a képességfán
static bool crafting;           // A Tudás fülön a mesterség látszik
static bool gifting;            // A Csapat fülön az ajándék
static int saddle_hold;         // Mióta nyomja a nyereg gombját
static int quick_hold;          // Mióta nyomja az italgombot
static bool sure;                // Az újraosztás első nyomása megvolt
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
    chest_changed();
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

void panel_locked(int x,int z,int need)
{
    static char text[48];
    int at=story_need(x,z);
    if(at>need) need=at;
    snprintf(text,sizeof(text),"Zárva: még %d főküldetés",need-story_stage());
    panel_notice(text);
}

static bool plan_here(int x,int z);

void panel_world(void)
{
    if(atlas_open==ATLAS_WORLD) { panel_close(); return; }
    if(craft_panel_busy() || town_talking() || market_shown() || choice_shown() || tavern_shown() || chest_shown) return;
    if(active_tab>=0) panel_close();
    atlas_open=ATLAS_WORLD;
    atlas_realm=-1;
    changed=true;
}

int panel_tracked(void) { return tracked; }
void panel_track(int line) { tracked = line; }
bool panel_chest(void) { return chest_shown; }

bool panel_talk(const Npc *npc)
{
    panel_close();
    if (npc->trade != TRADE_CHEST)
        town_open(npc);
    else if (chest_open())
        chest_shown = true;
    else
        panel_notice("A ládát újabb játék mentette");
    panel_changed();
    return true;
}

bool panel_close(void)
{
    if (tavern_close()) { changed=true; return true; }
    if (choice_close()) { changed=true; return true; }
    if (market_close()) { changed=true; return true; }
    if (chest_shown) { chest_shown=false; changed=true; return true; }
    if (town_close()) { changed=true; return true; }
    if (atlas_open) { atlas_open=ATLAS_CLOSED; changed=true; return true; }
    if (active_tab<0) return false;
    craft_panel_leave();
    active_tab=detail=-1;
    bag_shown = gifting = false;
    changed = true;
    return true;
}

static PanelAction touch_tab(int tab)
{
    atlas_open=ATLAS_CLOSED;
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

bool panel_mount(bool touching)
{
    if(!saddle_hold) return false;
    if(!touching)
    {
        saddle_hold=0;
        return true;
    }
    if(++saddle_hold>QUICK_FRAMES)
    {
        saddle_hold=0;
        market_open(MARKET_STABLE);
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
bool panel_fighting(void)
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
    if (panel_fighting())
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

static const struct { const char *name; int16_t x,z; } lands[]={
        {"Zöldhon",68,48},{"Hamuföld",148,48},{"Fagyperem",244,48},
        {"Éjerdő",51,236},{"Lángtorok",168,240},{"Feketejég",240,226},
        {"Aranyerdő",52,372},{"Szomjas-sivatag",172,372},{"Pöfetegdzsungel",268,452},
        {"Szarvasliget",104,176},{"Borostyánlépcső",108,240},{"Vihartű",108,280}};
static int atlas_page;
static void atlas_jump(int y)
{
    if(y<36) { atlas_page^=1; return; }
    int i=atlas_page*6+(y-36)/13;
    pin.set=true;
    pin.x=lands[i].x;
    pin.z=lands[i].z;
    zoom=4;
}

static int atlas_shown(const Hero *hero);
static void atlas_pin(const Hero *hero,int x,int y);

PanelAction panel_touch(Hero *hero, int x, int y, int *index)
{
    if (craft_panel_busy())
        return PANEL_NONE;
    if (y >= TAB_Y)
    {
        tavern_close();
        choice_close();
        market_close();
        town_close();
        chest_shown = false;
        return touch_tab(fx_clamp((x - 3) / 50, 0, TAB_COUNT - 1));
    }
    if (tavern_shown())
    {
        tavern_touch(x, y);
        return PANEL_NONE;
    }
    if (choice_shown())
    {
        choice_touch(hero, x, y);
        return PANEL_NONE;
    }
    if (market_shown())
    {
        market_touch(hero, x, y);
        return PANEL_NONE;
    }
    if (chest_shown)
    {
        chest_touch(hero, x, y);
        return PANEL_NONE;
    }
    if (town_talking())
    {
        *index = town_touch(x, y);
        changed = true;
        return *index < 0 ? PANEL_NONE : PANEL_ACTION;
    }
    if(atlas_open)
    {
        changed=true;
        if(y>=131 && x>=145)
        {
            dragging=true;
            set_zoom(x);
        }
        else if(y<19 && x>=146)
        {
            // Itt | Világ. A Világ még egyszer: a következő világ térképe.
            if(x<196 && plan_here(hero->x>>12,hero->z>>12)) atlas_open=ATLAS_LOCAL;
            else if(x>=196 && atlas_open==ATLAS_WORLD) atlas_realm=(atlas_shown(hero)+1)%5;
            else if(x>=196) { atlas_open=ATLAS_WORLD; atlas_realm=-1; }
        }
        else if(atlas_open==ATLAS_WORLD && !atlas_shown(hero) && x>=146 && y>=21 && y<114)
            atlas_jump(y);
        else if(x<142 && y>=19) atlas_pin(hero,x,y);
        else panel_close();
        return PANEL_NONE;
    }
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
            int row=(y-26)/MATE_ROW;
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
        else
        {
            bool save=active_tab==TAB_MENU && save_ready() && x>=SAVE_BTN_X && x<SAVE_BTN_X+SAVE_BTN_W && y>=SAVE_BTN_Y && y<SAVE_BTN_Y+SAVE_BTN_H;
            panel_close();
            if(save) return PANEL_SAVE;
        }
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
        if(y>=132 && npc) { panel_talk(npc); return PANEL_NONE; }
        if(y>=132) touch_tab(TAB_QUESTS);
        else
        {
            atlas_realm=-1;
            atlas_open=plan_here(hero->x>>12,hero->z>>12)?ATLAS_LOCAL:ATLAS_WORLD;
            changed=true;
        }
        return PANEL_NONE;
    }
    if (y >= QUICK_Y)
    {
        if (left)
        {
            quick_hold = 1; // Elengedéskor dől el, panel_quick()
            return PANEL_NONE;
        }
        saddle_hold = 1;
        return PANEL_NONE;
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

static void draw_pet(const Hero *hero)
{
    ui_background(SHEET_PLAY,199,QUICK_Y,BUTTON_W,QUICK_H);
    ui_sprite(32, SHEET_QUICK, 32, 32, 199 + 11, QUICK_Y + 3, RAMP_GOLD);
    if (!hero->mount) ui_darken(199 + 4, QUICK_Y + 4, BUTTON_W - 8, QUICK_H - 8);
    ui_text_center(199 + 27, QUICK_Y + 23, hero->mount ? "Leszáll" : "Nyereg", hero->mount ? MINT : PAPER, true);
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

// --- Hely alaprajza: egész település, szoba vagy csarnok --------------------

// Alaprajzzal bíró hely-e. A vadonban a kerek térkép a játékost követi.
static bool plan_here(int x,int z)
{
    return indoor(z) || settlement_at(x,z);
}

static Area plan_area(int x,int z)
{
    const Settlement *s=settlement_at(x,z);
    return s?(Area){s->x,s->z,s->w,s->h}:area_at(x,z);
}

// Egy tárgy színe felülről. Negatív: nem látszik a térképen.
static int plan_color(PropId prop)
{
    switch(prop)
    {
        case PROP_TREE: case PROP_PLANT: case PROP_CROP: return UI_SMOKE_DARK;
        case PROP_BIG_MUSHROOM: return UI_RED;
        case PROP_DEAD_TREE: case PROP_ROCK: case PROP_SPIRE: case PROP_RIBS: case PROP_GRAVE: return SLATE;
        case PROP_WALL: case PROP_TOWER: case PROP_COLUMN: case PROP_MINE: return NIGHT;
        case PROP_ARCH: case PROP_AQUEDUCT: return MUTE;
        case PROP_HOUSE: case PROP_TALL_HOUSE: case PROP_WINDMILL: return UI_LIFE_DARK;
        case PROP_BARREL_HOUSE: case PROP_BOOT_HOUSE: return UI_RAMP(RAMP_LEATHER,1);
        case PROP_HALL: case PROP_BOAT: return UI_RAMP(RAMP_WOOD,0);
        case PROP_CATHEDRAL: case PROP_SOLID: case PROP_ALTAR: return PLUM;
        case PROP_FOUNTAIN: case PROP_WELL: case PROP_TUB: return BLUE;
        case PROP_STATUE: case PROP_PILLAR: case PROP_CAMPFIRE: case PROP_HEARTH: case PROP_CHANDELIER:
        case PROP_BEACON: case PROP_LAVAFALL: return UI_GOLD;
        case PROP_STALL: case PROP_TENT: case PROP_CURTAIN: case PROP_BED: return ROSE;
        case PROP_SHIP: case PROP_CRANE: case PROP_BAR: case PROP_BOOKS: case PROP_TABLE: case PROP_SHELF:
        case PROP_PEW: case PROP_PIANO: case PROP_CART: case PROP_FENCE: return UI_RAMP(RAMP_WOOD,1);
        case PROP_ROULETTE: case PROP_SLOTS: return UI_RED;
        case PROP_ANVIL: case PROP_TELESCOPE: return PAPER;
        case PROP_SMOKE_GATE: return MINT;
        case PROP_EMBER_GATE: return UI_RED;
        case PROP_CRYSTAL: return MINT;
        case PROP_BUTT: return PAPER;
        case PROP_DRIFT: return UI_SMOKE;
        case PROP_RUG: return UI_LIFE_DARK;
        case PROP_PALM: case PROP_CACTUS: case PROP_KELP: case PROP_TRAP_FLOWER: return UI_SMOKE_DARK;
        case PROP_GOLD_TREE: case PROP_GIANT_TREE: case PROP_PYRAMID: return UI_GOLD;
        case PROP_CAVE_WALL: return NIGHT;
        case PROP_STALAGMITE: case PROP_MENHIR: case PROP_CAVE_MOUTH: return SLATE;
        case PROP_GLOW_SHROOM: return MINT;
        case PROP_TEMPLE: case PROP_PALACE: return PLUM;
        case PROP_MUD_HOUSE: return UI_LIFE_DARK;
        case PROP_COLOSSUS: return PAPER;
        case PROP_CORAL: return ROSE;
        default: return -1;
    }
}

static int ground_color(GroundId ground)
{
    return UI_GROUND+2*(ground==GROUND_BRIDGE?GROUND_PATH:ground);
}

#define PLAN_CELLS 88
static uint8_t plan[PLAN_CELLS][PLAN_CELLS];
static Area plan_of;       // Erről a helyről készült
static int plan_x, plan_z; // A bal felső mezője

static void survey(Area area)
{
    if(plan_of.x==area.x && plan_of.z==area.z && plan_of.w==area.w && plan_of.h==area.h) return;
    plan_of=area;
    plan_x=area.x+area.w/2-PLAN_CELLS/2;
    plan_z=area.z+area.h/2-PLAN_CELLS/2;
    bool inside=indoor(area.z);
    #define OUTSIDE(a,b) (inside && ((unsigned)((a)-area.x)>=(unsigned)area.w || (unsigned)((b)-area.z)>=(unsigned)area.h))
    int reach=inside?14:PLAN_CELLS/2; // Szobánál a többi úgyis fekete
    memset(plan,NIGHT,sizeof(plan));
    for(int j=PLAN_CELLS/2-reach;j<PLAN_CELLS/2+reach;j++)
        for(int i=PLAN_CELLS/2-reach;i<PLAN_CELLS/2+reach;i++)
            if(!OUTSIDE(plan_x+i,plan_z+j)) plan[j][i]=ground_color(world_ground(plan_x+i,plan_z+j));
    for(int j=PLAN_CELLS/2-reach;j<PLAN_CELLS/2+reach;j++)
        for(int i=PLAN_CELLS/2-reach;i<PLAN_CELLS/2+reach;i++)
        {
            if(OUTSIDE(plan_x+i,plan_z+j)) continue;
            PropId prop=world_prop(plan_x+i,plan_z+j);
            int color=plan_color(prop),half=world_prop_half(prop);
            if(color<0) continue;
            for(int b=j-half;b<=j+half;b++)
                for(int a=i-half;a<=i+half;a++)
                    if(a>=0 && a<PLAN_CELLS && b>=0 && b<PLAN_CELLS) plan[b][a]=color;
        }
    #undef OUTSIDE
}

// A kerek térkép nézete: a közepe 20.12-ben, és egy mező hány tizenhatod képpont.
static struct { int32_t x, z; int scale; bool whole; } view;

// A korong alapja (talaj és tárgyak) külön készül, és csak akkor újra, ha a nézet
// elmozdult. Két képkockára elosztva, hogy egyikben se legyen sok munka.
#define DISC (MAP_RADIUS * 2 + 1)
static uint8_t disc[DISC][DISC];
static enum { DISC_EMPTY, DISC_GROUND, DISC_DONE } disc_state;

static int view_x(int32_t x) { return fx_mul(x-view.x,view.scale)>>4; }
static int view_z(int32_t z) { return fx_mul(z-view.z,view.scale)>>4; }

// Merre vezessen a térkép: a saját jelhez, vagy a követett küldetéshez.
static bool guide_goal(int local,int *x,int *z)
{
    if(pin.set) { *x=pin.x; *z=pin.z; return true; }
    return town_goal(&net_party()->rewards[local].journal,tracked,x,z);
}

#define TRAIL 1400
static RoutePoint trail[TRAIL];

void panel_guide(const Hero *hero,int local)
{
    int x=hero->x>>12,z=hero->z>>12,tx,tz;
    if(pin.set && !indoor(z) && abs(x-pin.x)<3 && abs(z-pin.z)<3) { pin.set=false; panel_notice("Megérkeztél a jelhez"); changed=true; }
    if(guide_goal(local,&tx,&tz)) route_update(x,z,tx,tz);
}

static int map_mark(PropId prop, GroundId ground)
{
    switch (prop)
    {
        case PROP_TREE:         return ground == GROUND_SNOW ? 1 : 0;
        case PROP_GOLD_TREE: case PROP_PALM: case PROP_GIANT_TREE: case PROP_KELP: return 0;
        case PROP_GLOW_SHROOM: case PROP_CORAL: return 2;
        case PROP_CACTUS: case PROP_STALAGMITE: case PROP_MENHIR: case PROP_COLOSSUS: return 3;
        case PROP_MUD_HOUSE: case PROP_TEMPLE: case PROP_PALACE: case PROP_PYRAMID: return 4;
        case PROP_CAVE_MOUTH: return 7;
        case PROP_BIG_MUSHROOM: return 2;
        case PROP_ROCK:         return 3;
        case PROP_HOUSE: case PROP_TALL_HOUSE: case PROP_BARREL_HOUSE: case PROP_BOOT_HOUSE:
        case PROP_HALL: case PROP_BOAT: case PROP_TOWER: case PROP_CATHEDRAL: case PROP_WINDMILL:
            return 4;
        case PROP_TENT: case PROP_STALL: return 5;
        case PROP_CAMPFIRE: case PROP_PILLAR: case PROP_VENT: case PROP_LAVAFALL: return 6;
        case PROP_MINE: case PROP_SMOKE_GATE: case PROP_EMBER_GATE: return 7;
        case PROP_WALL: case PROP_GRAVE: case PROP_CRYSTAL: case PROP_SPIRE: case PROP_DEAD_TREE:
        case PROP_RIBS: case PROP_BUTT: return 3;
        default:                return -1;
    }
}

static bool on_map(int dx, int dy)
{
    return dx * dx + dy * dy <= MAP_RADIUS * MAP_RADIUS;
}

// A hely egésze a korongban. A nagy városnak csak a sarkai lógnak ki.
static void draw_plan(void)
{
    // Oszloponként egyszer oszt, nem képpontonként.
    uint8_t column[DISC];
    for(int dx=-MAP_RADIUS;dx<=MAP_RADIUS;dx++)
        column[dx+MAP_RADIUS]=fx_clamp((((view.x>>8)+dx*256/view.scale)>>4)-plan_x,0,PLAN_CELLS-1);
    for(int dy=-MAP_RADIUS;dy<=MAP_RADIUS;dy++)
    {
        uint8_t *row=disc[dy+MAP_RADIUS]+MAP_RADIUS;
        int half=MAP_RADIUS;
        while(!on_map(half,dy)) half--;
        int z=(view.z>>8)+dy*256/view.scale; // Tizenhatod mező
        const uint8_t *from=plan[fx_clamp((z>>4)-plan_z,0,PLAN_CELLS-1)];
        for(int dx=-half;dx<=half;dx++)
            row[dx]=from[column[dx+MAP_RADIUS]];
    }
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
                if (world_prop(first + i, cell_z) == PROP_CAVE_WALL) { ground[i] = NIGHT; continue; }
                int id = world_ground(first + i, cell_z);
                ground[i] = UI_GROUND + 2 * (id == GROUND_BRIDGE ? GROUND_PATH : id);
            }
        }
        uint8_t *row = disc[dy + MAP_RADIUS] + MAP_RADIUS;
        int half = MAP_RADIUS;
        while (!on_map(half, dy))
            half--;
        for (int dx = -half; dx <= half; dx++)
        {
            int x = px + dx, z = pz + dy;
            // Ritkás pöttyök, hogy ne legyen egyszínű.
            int spot = ((x * 7 + z * 13) & 15) < 3 && ((x ^ z) & 3) == 1;
            int color = ground[(x >> 2) - first];
            row[dx] = color == NIGHT ? color : color + spot;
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
                        disc[top + v + MAP_RADIUS][left + u + MAP_RADIUS] = color;
                }
        }
    }
}

static void draw_spot(int dx,int dy,int color) // Kisebb pont az alaprajzra
{
    if(!on_map(dx,dy)) return;
    for(int y=-2;y<=2;y++)
        for(int x=-2;x<=2;x++)
            if(x*x+y*y<=5) ui_row(MAP_Y+dy+y)[MAP_X+dx+x]=x*x+y*y<=2?color:UI_INK;
}

// Az út egy pöttye: fehér, hogy a lakók sárga jeleitől elüssön.
static void draw_step(int dx,int dy)
{
    for(int y=-1;y<=2;y++)
        for(int x=-1;x<=2;x++)
            if(on_map(dx+x,dy+y)) ui_row(MAP_Y+dy+y)[MAP_X+dx+x]=(x|y)>=0 && x<2 && y<2?UI_WHITE:UI_INK;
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

// Háromszög, amerre a kobold néz.
static void draw_arrow(int at_x,int at_y,int16_t yaw)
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
                ui_row(at_y + y)[at_x + x] = edge > -36 || ahead < -40 + side / 2 ? UI_INK : UI_WHITE;
        }
}

// Célzáskor mindig a követő nézet kell, ahhoz van mérve a hatótáv.
static bool whole_here(const Hero *hero)
{
    return aiming<0 && plan_here(hero->x>>12,hero->z>>12);
}

// Merre és mekkorában nézzen a térkép. Ha változott, az alapja újra készül.
static void map_look(const Hero *hero)
{
    int32_t x,z;
    int scale;
    bool whole=whole_here(hero);
    if(whole)
    {
        Area area=plan_area(hero->x>>12,hero->z>>12);
        survey(area);
        x=area.x*FX_ONE+area.w*FX_ONE/2;
        z=area.z*FX_ONE+area.h*FX_ONE/2;
        scale=fx_clamp((MAP_RADIUS*2-4)*16*FX_ONE/fx_length(area.w*FX_ONE,area.h*FX_ONE),24,80);
    }
    else
    {
        // Negyed mező = képpont, a talaj rácsára igazítva
        x=hero->x&~1023;
        z=hero->z&~1023;
        scale=CELL_PIXELS*16;
    }
    if(x==view.x && z==view.z && scale==view.scale && whole==view.whole) return;
    view.x=x;
    view.z=z;
    view.scale=scale;
    view.whole=whole;
    disc_state=DISC_EMPTY;
}

// Az alap következő része.
static void map_step(void)
{
    if(disc_state==DISC_EMPTY)
    {
        if(view.whole) draw_plan();
        else draw_ground(view.x>>10,view.z>>10);
        disc_state=view.whole?DISC_DONE:DISC_GROUND;
    }
    else if(disc_state==DISC_GROUND)
    {
        draw_marks(view.x>>10,view.z>>10);
        disc_state=DISC_DONE;
    }
}

static void show_disc(void)
{
    for(int dy=-MAP_RADIUS,half=0;dy<=MAP_RADIUS;dy++)
    {
        while(half<MAP_RADIUS && on_map(half+1,dy)) half++;
        while(!on_map(half,dy)) half--;
        memcpy(ui_row(MAP_Y+dy)+MAP_X-half,&disc[dy+MAP_RADIUS][MAP_RADIUS-half],half*2+1);
    }
}

// Az alapra a pontok, az út és a nyíl. A map_step már elkészítette az alapot.
static void draw_map(const Hero heroes[], int count, int local)
{
    int at_x=heroes[local].x>>12,at_z=heroes[local].z>>12;
    bool whole=view.whole;
    show_disc();
    void (*dot)(int,int,int)=whole?draw_spot:draw_dot;
    for(int i=0;whole && i<gate_count;i++)
    {
        int x=view_x(gates[i].x*FX_ONE+FX_ONE/2),z=view_z(gates[i].z*FX_ONE+FX_ONE/2);
        if(on_map(x,z)) draw_spot(x,z,!story_open(&gates[i])?MUTE:gates[i].kind==PASS_HALL?PLUM:
                                  gates[i].kind==PASS_DOOR?GOLD:BLUE);
    }
    for (int i = 0; i < count; i++)
    {
        if (i == local || !net_party()->players[i].id)
            continue;
        // Másik szobában vagy világban álló társ iránya nem mondana semmit.
        Area here=area_at(at_x,at_z),there=area_at(heroes[i].x>>12,heroes[i].z>>12);
        if(here.x!=there.x || here.z!=there.z) continue;
        int32_t dx=view_x(heroes[i].x),dy=view_z(heroes[i].z),distance=fx_length(dx,dy);
        if (distance > MAP_RADIUS - 4)
        {
            // Messzi társ: a korong szélén mutatja az irányt.
            dx = dx * (MAP_RADIUS - 4) / distance;
            dy = dy * (MAP_RADIUS - 4) / distance;
        }
        ui_color(UI_FREE + i, look_color(&heroes[i].look, LOOK_SKIN));
        draw_dot(dx, dy, UI_FREE + i);
    }
    const HostPacket *v=net_party();
    for(int i=0;i<MOB_COUNT;i++)
    {
        if(!v->mobs[i].hp) continue;
        int x=view_x(v->mobs[i].x*256),z=view_z(v->mobs[i].y*256);
        if(x<=-46 || x>=46 || z<=-46 || z>=46 || x*x+z*z>=46*46) continue;
        if(i==v->players[local].lock-1)
            for(int a=-5;a<=5;a++)
                for(int b=-5;b<=5;b++)
                    if(a*a+b*b<=29 && a*a+b*b>10 && on_map(x+a,z+b)) ui_row(MAP_Y+z+b)[MAP_X+x+a]=UI_WHITE;
        draw_dot(x,z,v->mobs[i].state&MOB_ANGRY || i==BOSS?ROSE:UI_GOLD);
    }
    // Az élő világ eseménye. Ha kilóg, a korong szélén mutatja az irányt.
    const HappenView *happen=&v->live.happen;
    if(happen->kind && happen->state<HAPPEN_WON)
    {
        Area here=area_at(at_x,at_z),there=area_at(happen->x/16,happen->y/16);
        int x=view_x(happen->x*256),z=view_z(happen->y*256),d=fx_length(x,z);
        if(d>MAP_RADIUS-4) { x=x*(MAP_RADIUS-4)/d; z=z*(MAP_RADIUS-4)/d; }
        if(here.x==there.x && here.z==there.z) draw_dot(x,z,PLUM);
    }
    // A saját mesterségem lelőhelyei a térképen.
    for(int i=0;i<node_count();i++)
    {
        const Node *n=node_at(i);
        int x=view_x(n->x*FX_ONE+FX_ONE/2),z=view_z(n->z*FX_ONE+FX_ONE/2);
        if(x<-47 || x>47 || z<-47 || z>47 || x*x+z*z>=47*47 || craft_node_taken(&v->craft,i)) continue;
        bool chest=n->group==GROUP_CHEST && stable_mine.pet==PET_MOLE; // A vakond kiszagolja
        if(!chest && !craft_master_of(craft_mine.prof,n->group)) continue;
        for(int k=-2;k<=2;k++)
            for(int j=-2+(k<0?-k:k);j<=2-(k<0?-k:k);j++)
                ui_row(MAP_Y+z+k)[MAP_X+x+j]=k || j?chest?UI_RED:BLUE:UI_WHITE;
    }
    const Journal *journal=&v->rewards[local].journal;
    for(int i=0;i<town_count;i++)
    {
        if(npcs[i].shape==LOOK_NONE) continue;
        int x=view_x(npcs[i].x*FX_ONE+FX_ONE/2),z=view_z(npcs[i].z*FX_ONE+FX_ONE/2);
        if(x>-47 && x<47 && z>-47 && z<47 && x*x+z*z<47*47 && town_here(&npcs[i]))
            dot(x,z,npcs[i].line>=0 && !journal_taken(journal,npcs[i].line)?GOLD:MINT);
    }
    // A követő nézetnek mindig én vagyok a közepe.
    int me_x=whole?view_x(heroes[local].x):0,me_z=whole?view_z(heroes[local].z):0;
    int me_far=fx_length(me_x,me_z);
    if(me_far>45) { me_x=me_x*45/me_far; me_z=me_z*45/me_far; } // A város kilógó sarkában
    const Quest *q=journal_current(journal,tracked);
    int tx,tz;
    int length=0;
    if(guide_goal(local,&tx,&tz))
    {
        bool hunting=false;
        waypoint(at_x,at_z,&tx,&tz);
        for(int i=0;i<MOB_COUNT && q && !pin.set;i++) {
            const ArenaMob *m=&v->mobs[i];
            if(m->hp && m->kind==q->mob && journal_taken(journal,tracked)
               && fx_length(m->x-(heroes[local].x>>8),m->y-(heroes[local].z>>8))<256) {
                tx=m->x/16;
                tz=m->y/16;
                hunting=true;
                break;
            }
        }
        int x=view_x(tx*FX_ONE+FX_ONE/2),z=view_z(tz*FX_ONE+FX_ONE/2);
        // A járható út pöttyei a korong széléig. Szörny felé és út híján egyenesen.
        int count=hunting?0:route_trace(at_x,at_z,trail,200);
        int last_x=me_x,last_z=me_z,skip=7;
        for(int i=0;i<count;i++)
        {
            int a=view_x(trail[i].x*FX_ONE+FX_ONE/2),b=view_z(trail[i].z*FX_ONE+FX_ONE/2);
            if(trail[i].jump || a*a+b*b>45*45) { x=last_x; z=last_z; break; }
            if(fx_length(a-last_x,b-last_z)<skip) continue;
            draw_step(a,b);
            last_x=a;
            last_z=b;
            skip=4;
        }
        int d=fx_length(x,z);
        if(d>47) { x=x*47/d; z=z*47/d; }
        length=count?0:fx_length(x-me_x,z-me_z);
        for(int step=10;step<length-3;step+=5)
            dot(me_x+(x-me_x)*step/length,me_z+(z-me_z)*step/length,GOLD);
        draw_dot(x,z,GOLD);
    }
    draw_arrow(MAP_X+me_x,MAP_Y+me_z,heroes[local].yaw);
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
        draw_pet(hero);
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
        else if(inside && trick_text(&party->live.trick,local)) text=trick_text(&party->live.trick,local);
        else if(inside && party->hall.shield) text="Védik! Előbb a segítőit";
        else if(task && party->hall.done<party->hall.need) text=task;
        else if(tavern_hint(hero)) text=tavern_hint(hero);
        else if(den_hint(hero)) text=den_hint(hero);
        else if(flock_hint(hero,party)) text=flock_hint(hero,party);
        else if(happen_hint(hero,party)) text=happen_hint(hero,party);
        else if(near && !ready) {
            snprintf(line,sizeof(line),"%s%s %d",inside?(party->wave==0?"1/3 ":party->wave==1?"2/3 ":"3/3 "):"",
                     ui_name(content_mob(near->kind)->name),near->level);
            text=line;
        }
        else if(inside && party->wave==3) text="Megtisztítva";
    }
    if(aiming>=0) text="Hova? Bökj a térképre";
    else if(signal_text) text=signal_text;
    else if(gate && !story_open(gate))
    {
        snprintf(line,sizeof(line),"Zárva: %s",gate->label);
        text=line;
    }
    else if(gate)
    {
        snprintf(line,sizeof(line),"A: %s",indoor(gate->z)?"Kilépés":gate->label);
        text=line;
    }
    else if(npc)
    {
        snprintf(line,sizeof(line),"A: %s  %s",npc->name,town_role(npc,&net_party()->rewards[local].journal));
        if(ui_text_width(line)>140) snprintf(line,sizeof(line),"A: %s",npc->name);
        text=line;
    }
    else if(((hint=drops_hint()) || (hint=craft_work_hint(hero))) && !notice_left) text=hint;
    else if(net_state()==NET_LOST) text="Megszakadt a kapcsolat";
    if (craft_gather.node>=0)
    {
        draw_gather();
        text = "";
    }
    else if (all || strcmp(text,drawn_text))
        draw_ribbon(text, notice_left || aiming>=0 || text==signal_text);
    snprintf(drawn_text,sizeof(drawn_text),"%s",text);

    int phase = clock_frames % MAP_FRAMES;
    if (all || whole_here(hero) != view.whole)
    {
        map_look(hero);
        while (disc_state != DISC_DONE)
            map_step();
        draw_map(heroes, count, local);
    }
    else if (phase == 0)
    {
        map_look(hero);
        map_step();
    }
    else if (phase < MAP_FRAMES - 1)
        map_step();
    else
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
            int y=26+i*MATE_ROW;
            const NetReward *other=&v->rewards[i];
            card(7,y,242,MATE_ROW-1,i==local?DEEP:INK);
            if(!v->players[i].id) { label(15,y+6,MUTE,"Szabad hely"); continue; }
            char name[NAME_TEXT];
            name_text(v->players[i].name,name);
            label(15,y+1,PAPER,name);
            int after=21+ui_text_width(name);
            snprintf(buf,sizeof(buf),"%s %d.",class_name(other->progress.class_id),other->progress.level);
            label(after,y+1,MINT,buf);
            after+=6+ui_text_width(buf);
            int craft=i==local?craft_mine.prof|craft_mine.rank<<4:v->players[i].craft;
            if(craft&15) {
                // A hosszú név mellé csak a mesterség fér ki.
                const char *title=craft_title(craft&15,craft>>4);
                if(after+ui_text_width(title)>246) title=craft_prof_name(craft&15);
                if(after+ui_text_width(title)<=246) label(after,y+1,GOLD,title);
            }
            if(!other->hp) snprintf(buf,sizeof(buf),"Elterült! Felsegítés: %d%%",other->lift*100/LIFT_FRAMES);
            else snprintf(buf,sizeof(buf),"HP %d/%d    MP %d/%d",other->hp,other->max_hp,other->mana,other->max_mana);
            label(15,y+11,other->hp?MINT:ROSE,buf);
            if(i==local) { label(228,y+6,MUTE,"Te"); continue; }
            card(160,y+11,42,11,GOLD);
            ui_text_center(181,y+11,"Adok",NIGHT,false);
            card(205,y+11,41,11,SLATE);
            ui_text_center(225,y+11,"Oda",PAPER,false);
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
        label(12,29,PAPER,"A   Ütés, beszéd. Tartsd, villanáskor engedd el!");
        label(12,41,PAPER,"Y   Gurulás   B   Ugrás   L / R   Kamera");
        label(12,53,PAPER,"X   Röviden: célváltás. Hosszan: elenged");
        label(12,65,PAPER,"SELECT   Világtérkép     L + SELECT   Napszak");
        label(12,79,BLUE,"Nyereg: röviden fel és le, hosszan a hátasok");
        label(12,91,BLUE,"Repülő hátas: B emelkedik, Y ereszkedik");
        label(12,105,MINT,"Nagy varázslat: ikon, aztán a térkép");
        label(12,117,MINT,"Lelőhely, láda: A, majd a zöldben újra A");
        label(12,129,GOLD,"START: mentés és kilépés");
        label(12,139,save_ready()?MUTE:ROSE,save_ready()?"5 percenként magától is ment":"Nincs SD-kártya: semmi nem marad meg!");
        if(save_ready())
        {
            card(SAVE_BTN_X,SAVE_BTN_Y,SAVE_BTN_W,SAVE_BTN_H,GOLD);
            ui_text_center(SAVE_BTN_X+SAVE_BTN_W/2,SAVE_BTN_Y+5,"Mentés",NIGHT,false);
        }
    }
}

// --- Nagy térkép: a hely alaprajza vagy a teljes világ ----------------------

#define CHART 128 // A rajz legfeljebb ekkora négyzet
#define CHART_X 8
#define CHART_Y 20

static uint8_t chart[CHART][CHART];
static Area chart_of; // w == 0: még nincs kész
static int chart_scale; // Egy mező, 256-od képpontban

static int chart_dx,chart_dy;
enum { OCEAN=UI_FREE, WAVE, SHOAL, FOAM, FIR, LEAF, SHALE, CLIFF };
static const uint16_t sea_palette[]={
    RGB15(5,12,15), RGB15(6,15,17), RGB15(11,21,21), RGB15(30,27,19),
    RGB15(4,10,7), RGB15(11,18,8), RGB15(11,8,7), RGB15(23,18,13)
};

static void stamp(int x,int y,int w,const char *pattern)
{
    static const uint8_t colors[]={NIGHT,FOAM,FIR,LEAF,SHALE,CLIFF,GOLD,ROSE,PAPER};
    for(int i=0;pattern[i];i++)
    {
        int a=x+i%w,b=y+i/w;
        if(pattern[i]!='.' && (unsigned)a<CHART && (unsigned)b<CHART)
            chart[b][a]=colors[pattern[i]-'0'];
    }
}

static int chart_x(int x) { return CHART_X+chart_dx+(((x-chart_of.x)*2+1)*chart_scale>>9); }
static int chart_y(int z) { return CHART_Y+chart_dy+(((z-chart_of.z)*2+1)*chart_scale>>9); }

// Bent a bejárat helyét adja, mert a szobák nincsenek a térképen.
static void surface(int *x,int *z)
{
    if(!indoor(*z)) return;
    const Passage *gate=&gates[inner_gate(*x,*z)];
    *x=gate->x;
    *z=gate->z;
}

static void chart_make(Area area,bool local)
{
    static bool was_local;
    if(chart_of.x==area.x && chart_of.z==area.z && chart_of.w==area.w &&
       chart_of.h==area.h && local==was_local) return;
    was_local=local;
    chart_of=area;
    chart_scale=CHART*256/(area.w>area.h?area.w:area.h);

    chart_dx=(CHART-((area.w*chart_scale+255)>>8))/2;
    chart_dy=(CHART-((area.h*chart_scale+255)>>8))/2;
    for(int y=0;y<CHART;y++)
        for(int x=0;x<CHART;x++)
        {
            int a=(x-chart_dx)*256/chart_scale,b=(y-chart_dy)*256/chart_scale;
            int grain=(x*31+y*73+x*y*7)%101;
            if(!local) chart[y][x]=grain<8?WAVE:OCEAN;
            if(x<chart_dx || y<chart_dy || a>=area.w || b>=area.h)
            {
                if(local) chart[y][x]=NIGHT;
                continue;
            }
            a+=area.x;
            b+=area.z;
            if(local)
            {
                chart[y][x]=(unsigned)(b-plan_z)<PLAN_CELLS && (unsigned)(a-plan_x)<PLAN_CELLS
                             ?plan[b-plan_z][a-plan_x]:NIGHT;
                continue;
            }
            GroundId ground=world_ground(a,b);
            if(ground==GROUND_WATER) continue;
            int color=ground_color(ground)+(grain<24);
            PropId prop=world_prop(a,b);
            if(ground==GROUND_PATH || ground==GROUND_BRIDGE) color=GOLD;
            else if(prop==PROP_TREE || prop==PROP_DEAD_TREE) color=FIR;
            else if(world_prop_half(prop) || prop==PROP_WALL) color=SHALE;
            if(!story_may_enter(a,b)) color=ground==GROUND_PATH?EDGE:grain<20?INK:SLATE;
            chart[y][x]=color;
        }
    if(local) return;
    // A víz négy árnyalata egymás mellett marad a palettán.
    for(int y=1;y<CHART-1;y++)
        for(int x=1;x<CHART-1;x++)
            if(chart[y][x]>=OCEAN && chart[y][x]<=WAVE)
            {
                if(chart[y-1][x]<OCEAN) chart[y][x]=CLIFF;
                else if(chart[y+1][x]<OCEAN || chart[y][x-1]<OCEAN || chart[y][x+1]<OCEAN)
                    chart[y][x]=FOAM;
                else if((x+17*y)%47<3) chart[y][x]=WAVE;
            }
    for(int y=1;y<CHART-1;y++)
        for(int x=1;x<CHART-1;x++)
        {
            int c=chart[y][x];
            if(c==OCEAN || c==WAVE)
            {
                if(chart[y-1][x]>=FOAM || chart[y+1][x]>=FOAM ||
                   chart[y][x-1]>=FOAM || chart[y][x+1]>=FOAM) chart[y][x]=SHOAL;
            }
            else if(c==FIR && (x*7+y*13)%5==0)
                stamp(x-1,y-2,3,".2." "232" "222" ".4.");
            else if((c==ground_color(GROUND_ROCK) || c==ground_color(GROUND_SNOW)) &&
                    (x*3+y*17)%37==0)
                stamp(x-3,y-4,7,"...4..." "..484.." ".48814." ".45444." "4554440");
        }
    for(int i=0;i<settlement_count;i++)
    {
        const Settlement *t=&settlements[i];
        int x=t->x+t->w/2,z=t->z+t->h/2;
        if((unsigned)(x-area.x)<(unsigned)area.w && (unsigned)(z-area.z)<(unsigned)area.h)
            stamp(chart_x(x)-CHART_X-3,chart_y(z)-CHART_Y-5,7,
                  "...7..." ".0.6.0." "0701070" "0108010" "0188810" "0100010" "0000000");
    }
    if(chart_dx>=20)
    {
        stamp(6,6,13,"......6......" "......8......" ".....68......" "...4.68..4..."
                     "....46884...." "..666608888.." "6688800066688" "..888806666.."
                     "....48664...." "...4.86..4..." ".....86......" "......6......" "......4......");
        stamp(109,99,10,"....0....." "...80.8..." "..880.88.." ".8880.888." "....0....." "0444444440" "..000000..");
    }
}

static void chart_dot(int x,int z,int half,int color)
{
    int a=chart_x(x),b=chart_y(z);
    if(a-half<CHART_X || b-half<CHART_Y || a+half>=CHART_X+CHART || b+half>=CHART_Y+CHART) return;
    ui_fill(a-half,b-half,2*half+1,2*half+1,NIGHT);
    ui_fill(a-half+1,b-half+1,2*half-1,2*half-1,color);
}

// Melyik világ látszik a világtérképen.
static int atlas_shown(const Hero *hero)
{
    if(atlas_realm>=0) return atlas_realm;
    int x=hero->x>>12,z=hero->z>>12;
    surface(&x,&z);
    return realm(x,z);
}

static void atlas_pin(const Hero *hero,int x,int y)
{
    if(!chart_scale || (unsigned)(x-CHART_X)>=CHART || (unsigned)(y-CHART_Y)>=CHART) return;
    if(x<CHART_X+chart_dx || y<CHART_Y+chart_dy) return;
    int a=chart_of.x+((x-CHART_X-chart_dx)<<8)/chart_scale;
    int b=chart_of.z+((y-CHART_Y-chart_dy)<<8)/chart_scale;
    (void)hero;
    if(x<CHART_X || y<CHART_Y || a>=chart_of.x+chart_of.w || b>=chart_of.z+chart_of.h) return;
    if(indoor(b)) return;
    // A helyi térképen a bejárat jelére bökve az ajtóhoz igazítjuk a célt.
    if(atlas_open==ATLAS_LOCAL)
    {
        int best=26;
        for(int i=0;i<gate_count;i+=2)
        {
            const Passage *g=&gates[i];
            if((unsigned)(g->x-chart_of.x)>=(unsigned)chart_of.w ||
               (unsigned)(g->z-chart_of.z)>=(unsigned)chart_of.h) continue;
            int dx=x-chart_x(g->x),dy=y-chart_y(g->z);
            int d=dx*dx+dy*dy;
            if(d<best) { best=d; a=g->x; b=g->z; }
        }
    }
    // A jelre bökve leveszi, máshova bökve átteszi.
    int near=(atlas_open==ATLAS_LOCAL?2:6)*256/chart_scale+1;
    if(pin.set && abs(a-pin.x)<near && abs(b-pin.z)<near) pin.set=false;
    else { pin.x=a; pin.z=b; pin.set=true; }
}

static void draw_atlas(const Hero *h,int local)
{
    static int drawn_stage=-1;
    int x=h->x>>12,z=h->z>>12,a,b;
    bool near=atlas_open==ATLAS_LOCAL && plan_here(x,z);
    int shown_realm=atlas_shown(h),mine;
    static const int16_t spots[5][2]={{68,48},{REALM_X+20,20},{REALM_X+20,REALM_TWO+20},{REALM_X+20,REALM_THREE+20},{ABYSS_X+20,20}};
    if(!near) surface(&x,&z);
    mine=realm(x,z);
    bool away=!near && shown_realm!=mine; // Másik világ térképe: ott nem vagyok
    if(away) { x=spots[shown_realm][0]; z=spots[shown_realm][1]; }
    if(drawn_stage!=story_stage()) { drawn_stage=story_stage(); chart_of.w=0; }
    Area full=near?plan_area(x,z):area_at(x,z),crop=full;
    if(near) survey(full);
    if(zoom>1)
    {
        int side=(full.w>full.h?full.w:full.h)/zoom;
        if(side<8) side=8;
        if(crop.w>side) crop.w=side;
        if(crop.h>side) crop.h=side;
        bool focus=pin.set && (unsigned)(pin.x-full.x)<(unsigned)full.w &&
                   (unsigned)(pin.z-full.z)<(unsigned)full.h;
        int cx=focus?pin.x:away?full.x+full.w/2:x;
        int cz=focus?pin.z:away?full.z+full.h/2:z;
        crop.x=fx_clamp(cx-crop.w/2,full.x,full.x+full.w-crop.w);
        crop.z=fx_clamp(cz-crop.h/2,full.z,full.z+full.h-crop.h);
    }
    chart_make(crop,near);

    wood(0,156);
    const Settlement *town=settlement_at(x,z);
    label(10,5,MINT,near && town?town->name:near?world_place_name(x,z):
          realm(x,z)==REALM_SMOKE?"Túlfüst":realm(x,z)==REALM_EMBER?"Hamutál":realm(x,z)==REALM_DEEP?"Alvilág":
          realm(x,z)==REALM_ABYSS?"Tengerfenék":"A világ");
    for(int i=0;i<8;i++) ui_color(UI_FREE+i,sea_palette[i]);
    ui_outline(CHART_X-4,CHART_Y-4,CHART+8,CHART+8,EDGE);
    ui_outline(CHART_X-3,CHART_Y-3,CHART+6,CHART+6,GOLD);
    ui_outline(CHART_X-2,CHART_Y-2,CHART+4,CHART+4,MUTE);
    ui_outline(CHART_X-1,CHART_Y-1,CHART+2,CHART+2,NIGHT);
    for(int y=0;y<CHART;y++) memcpy(ui_row(y+CHART_Y)+CHART_X,chart[y],CHART);
    for(int i=8;i<12 && !near && !realm(x,z);i+=2)
        for(a=gates[i].x+3;a<gates[i+1].x;a+=6)
            if((unsigned)(a-crop.x)<(unsigned)crop.w &&
               (unsigned)(gates[i].z-crop.z)<(unsigned)crop.h)
                ui_fill(chart_x(a),chart_y(gates[i].z),1,1,BLUE);
    if(!near && !shown_realm)
        for(int i=0;i<SKY_COUNT;i++)
            chart_dot(sky_isles[i].x,sky_isles[i].z,2,MINT);
    #define SHOWN(px,pz) ((unsigned)((px)-chart_of.x)<(unsigned)chart_of.w && (unsigned)((pz)-chart_of.z)<(unsigned)chart_of.h)
    for(int i=0;i<gate_count;i++)
    {
        const Passage *g=&gates[i];
        if(!SHOWN(g->x,g->z)) continue;
        // A világtérképen a városi ajtók egymásra érnének.
        if(!near && g->kind==PASS_DOOR && settlement_at(g->x,g->z)) continue;
        chart_dot(g->x,g->z,near?3:2,!story_open(g)?MUTE:g->kind==PASS_HALL?PLUM:g->kind==PASS_FERRY?BLUE:
                  g->kind==PASS_SMOKE?MINT:g->kind==PASS_EMBER?UI_RED:g->kind==PASS_CAVE?PAPER:GOLD);
    }
    const Journal *journal=&net_party()->rewards[local].journal;
    if(near)
        for(int i=0;i<town_count;i++)
            if(npcs[i].shape!=LOOK_NONE && town_here(&npcs[i]) && SHOWN(npcs[i].x,npcs[i].z))
            {
                char role=town_role(&npcs[i],journal)[0];
                chart_dot(npcs[i].x,npcs[i].z,2,role=='!'?GOLD:role=='?'?MINT:npcs[i].trade?BLUE:PAPER);
            }
    // Az út a játékostól a célig. Másik világban onnantól látszik, ahol a kapu kitesz.
    int hx=h->x>>12,hz=h->z>>12,count=0;
    if(guide_goal(local,&a,&b))
    {
        int start_x=hx,start_z=hz;
        if(!near) surface(&start_x,&start_z);
        count=route_trace(start_x,start_z,trail,TRAIL);
    }
    for(int i=0,last_x=-9,last_y=-9;i<count;i++)
    {
        if(!SHOWN(trail[i].x,trail[i].z)) continue;
        int px=chart_x(trail[i].x),py=chart_y(trail[i].z);
        if(abs(px-last_x)<4 && abs(py-last_y)<4) continue;
        if(px>CHART_X+1 && py>CHART_Y+1 && px<CHART_X+CHART-2 && py<CHART_Y+CHART-2)
        {
            ui_fill(px-1,py-1,3,3,NIGHT);
            ui_fill(px,py,2,2,UI_WHITE);
        }
        last_x=px;
        last_y=py;
    }
    if(guide_goal(local,&a,&b) && !(away && realm(a,b)!=shown_realm))
    {
        if(near) waypoint(x,z,&a,&b);
        else { surface(&a,&b); if(realm(a,b)!=realm(x,z)) waypoint(x,z,&a,&b); }
        // Ami kívül esik, annak az iránya látszik a rajz szélén.
        int px=fx_clamp(chart_x(a),CHART_X+4,CHART_X+CHART-5),py=fx_clamp(chart_y(b),CHART_Y+4,CHART_Y+CHART-5);
        ui_outline(px-4,py-4,9,9,NIGHT);
        ui_outline(px-3,py-3,7,7,ROSE);
    }
    bool player_visible=SHOWN(x,z);
    #undef SHOWN
    int px=fx_clamp(chart_x(x),CHART_X+8,CHART_X+CHART-9),py=fx_clamp(chart_y(z),CHART_Y+8,CHART_Y+CHART-9);
    if(!away && player_visible) draw_arrow(px,py,h->yaw);

    for(int i=0;i<2;i++)
    {
        bool can=i || plan_here(hx,hz),on=i!=near;
        card(146+i*50,2,i?58:48,17,on?DEEP:SLATE);
        ui_text_center(i?225:170,5,i?"Világ":"Itt",on?MINT:can?PAPER:MUTE,false);
    }

    static const struct { const char *name; uint8_t color; } key[]={
        {"Küldetés",ROSE},{"Bejárat",GOLD},{"Dungeon",PLUM},{"Rév",BLUE},{"Zárva",MUTE}};
    int y=24;
    if(!near && !realm(x,z))
    {
        y=118; // A kétlapos névjegyzék kitölti a jelmagyarázat helyét.
        card(146,21,108,14,SLATE);
        label(151,23,GOLD,atlas_page?"Dél, szigetek  >":"Észak, közép  >");
        for(int i=atlas_page*6;i<atlas_page*6+6;i++)
        {
            bool open=story_may_enter(lands[i].x,lands[i].z);
            bool target=pin.set && pin.x==lands[i].x && pin.z==lands[i].z;
            int row=37+(i%6)*13;
            if(target) ui_fill(146,row-1,108,12,DEEP);
            label(149,row,target?GOLD:open?MINT:MUTE,lands[i].name);
        }
    }
    else
    {
        const Passage *selected=near && pin.set && !indoor(hz) &&
            (unsigned)(pin.x-full.x)<(unsigned)full.w &&
            (unsigned)(pin.z-full.z)<(unsigned)full.h ? near_gate(pin.x,pin.z):NULL;
        bool directory=selected && selected->kind==PASS_DOOR && indoor(selected->tz);
        if(directory)
            label(150,y,GOLD,ui_text_width(selected->label)<=102?selected->label:"Kijelölt ház");
        else label(150,y,MUTE,near?"A közelben:":"Települések:");
        y+=12;
        int shown=0;
        if(near)
        {
            // A négy legközelebbi, közelségi sorrendben
            for(int last=-1;shown<4;shown++)
            {
                int best=1<<30,found=-1;
                for(int i=0;i<town_count;i++)
                {
                    int dx=npcs[i].x-(h->x>>12),dz=npcs[i].z-(h->z>>12),far=(dx*dx+dz*dz)*64+i;
                    bool match=directory ? room_index(npcs[i].x,npcs[i].z)==room_index(selected->tx,selected->tz)
                        : (unsigned)(npcs[i].x-chart_of.x)<(unsigned)chart_of.w &&
                          (unsigned)(npcs[i].z-chart_of.z)<(unsigned)chart_of.h;
                    if(match && npcs[i].shape!=LOOK_NONE && npcs[i].name[0] &&
                       town_here(&npcs[i]) && far>last && far<best) { best=far; found=i; }
                }
                if(found<0) break;
                const char *role=town_role(&npcs[found],journal);
                label(150,y,PAPER,npcs[found].name);
                label(150,y+10,*role=='!'?GOLD:*role=='?'?MINT:npcs[found].trade?BLUE:MUTE,role);
                y+=21;
                last=best;
            }
            if(directory && !shown) label(150,y,MUTE,"Üres épület");
        }
        else
            for(int i=0;i<settlement_count;i++)
                if(realm(settlements[i].x,settlements[i].z)==realm(x,z)) { label(150,y,PAPER,settlements[i].name); y+=11; }
    }
    for(int i=0;i<5 && y+3+i*11<118;i++)
    {
        ui_fill(150,y+6+i*11,5,5,NIGHT);
        ui_fill(151,y+7+i*11,3,3,key[i].color);
        label(160,y+3+i*11,key[i].color,key[i].name);
    }
    label(149,120,GOLD,"Zoom");
    char factor[]="1x";
    factor[0]+=zoom-1;
    label(228,120,MINT,factor);
    ui_fill(156,142,92,3,NIGHT);
    ui_fill(156,142,1+13*(zoom-1),3,GOLD);
    ui_fill(153+13*(zoom-1),137,7,13,MINT);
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
    if(tavern_shown())
    {
        if(all || clock_frames&1) tavern_draw();
    }
    else if(choice_shown())
    {
        if(all || clock_frames%10==0) choice_draw();
    }
    else if(market_shown())
    {
        if(all || clock_frames%10==0) market_draw(&heroes[local]);
    }
    else if (chest_shown)
        chest_draw(&heroes[local]);
    else if(town_talking())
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
