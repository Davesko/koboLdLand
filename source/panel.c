#include "panel.h"
#include "baked.h"
#include "land.h"
#include "regions.h"
#include "menu_style.h"

#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bag.h"
#include "calling.h"
#include "ink.h"
#include "lug.h"
#include "maps.h"
#include "sing.h"
#include "chest.h"
#include "names.h"
#include "packs.h"
#include "craft_panel.h"
#include "craft_work.h"
#include "drops.h"
#include "choice.h"
#include "den_ui.h"
#include "flock.h"
#include "doors.h"
#include "happen_ui.h"
#include "guide.h"
#include "hall_gate.h"
#include "market.h"
#include "minimap.h"
#include "pets.h"
#include "quest_work.h"
#include "route.h"
#include "stable.h"
#include "tavern_ui.h"
#include "wayhouse.h"
#include "story.h"
#include "town.h"
#include "tree_panel.h"
#include "sky.h"
#include "ui.h"
#include "world.h"

#define MAP_FRAMES    3   // Ennyi képkockánként rajzolódik újra
#define RING_INNER    57
#define RING_OUTER    62
#define RING_MAX      2400
#define RING_LEVELS   128
#define BUTTON_W      54
#define SKILL_H       51
#define QUICK_Y       113
#define QUICK_H       39
#define PAL_Y         (QUICK_Y + 18) // Akinek van állata, annak a nyereg gombja kettéosztva
#define TAB_Y         157
#define XP_Y          152 // Az XP-csík a fülek fölött, teljes szélességben
#define XP_SHOWN      110 // Ennyi képkockáig villog a friss XP
#define NOTICE_FRAMES 100

// A Mentés gomb a Menü fül alján
#define SAVE_BTN_X 178
#define SAVE_BTN_Y 128
#define SAVE_BTN_W 70
#define SAVE_BTN_H 20

enum { TAB_BAG, TAB_SKILLS, TAB_QUESTS, TAB_PARTY, TAB_MENU, TAB_COUNT };

// A Napló sorai: a szálak, a kasztküldetés és a mester küldetése.
#define BOOK_ROW 16
enum { ROW_CALLING = LINES, ROW_DUTY, BOOK_ROWS };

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
static int16_t view_yaw;          // Merre néz a kamera: arra néz a kerek térkép is
static int zoom=1;
static bool dragging;
static void set_zoom(int x)
{
    int next=1+fx_clamp(x-156+6,0,91)/13;
    if(next!=zoom) { zoom=next; changed=true; }
}

static bool pen, inking;  // Toll van a kezemben, és épp húzom
static int pen_color;
static void ink_drag(int x,int y);

void panel_zoom_drag(const Input *input)
{
    if(!atlas_open) pen=false;
    if(!(input->held&KEY_TOUCH) || !pen) inking=false;
    if(inking && !(input->pressed&KEY_TOUCH)) ink_drag(input->touch_x,input->touch_y);
    if(!(input->held&KEY_TOUCH) || !atlas_open || (input->pressed&KEY_TOUCH))
        dragging=false;
    if(dragging) set_zoom(input->touch_x);
}

static int atlas_realm=-1;       // A világtérképen másik világ, -1: ahol vagyok
static struct { int x, z; bool set; } pin; // A térképen megjelölt saját cél
static int aiming=-1;            // Erre a gombra várja a helyet a térképen
static bool aimed;               // Most érintette meg
static int aim_dx, aim_dy;       // Térképi képpont
static bool crafting;           // A Tudás fülön a mesterség látszik
static bool gifting;            // A Csapat fülön az ajándék
static int saddle_hold;         // Mióta nyomja a nyereg gombját
static int pal_hold;            // Mióta nyomja a Társ gombot
static int quick_hold;          // Mióta nyomja az italgombot
static bool sure;                // Az újraosztás első nyomása megvolt
static const char *notice, *signal_text;
static int notice_left;
static int clock_frames;

// A legutóbb kirajzolt állapot: csak a változás rajzolódik újra.
static int drawn_skill[SKILL_SLOTS], drawn_life, drawn_smoke, drawn_potion, drawn_sky, drawn_pal;
static int drawn_xp, drawn_level; // Csíkhossz képpontban
static uint32_t seen_xp, gained;  // A legutóbb látott XP, és amennyi most jött
static int seen_level, gain_left;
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
    if (sing_close()) { changed=true; return true; }
    if (tavern_close() || choice_close() || hall_gate_close() || guide_close() || market_close()) { changed=true; return true; }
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

// Röviden elrak vagy elővesz, hosszan a választó nyílik.
bool panel_pal(bool touching)
{
    if(!pal_hold) return false;
    if(!touching)
    {
        pal_hold=0;
        return true;
    }
    if(++pal_hold>QUICK_FRAMES)
    {
        pal_hold=0;
        if(!flock_mine.last || flock_mine.last>FLOCK_PET) market_pets();
        else flock_open();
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
        // A térkép forog: vissza kell számolni, hova bökött a világban.
        int32_t at_x, at_z;
        aimed = false;
        minimap_world(aim_dx, aim_dy, &at_x, &at_z);
        *x = at_x >> 8;
        *y = at_z >> 8;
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
    int action = tree_panel_touch(&net_party()->rewards[net_local_slot()], x, y);
    return action < 0 ? PANEL_NONE : study(action, index);
}

static struct { const char *name; int16_t x,z; } lands[]={
        {"Zöldhon",68,48},{"Hamuföld",148,48},{"Fagyperem",244,48},
        {"Éjerdő",51,236},{"Lángtorok",168,240},{"Feketejég",240,226},
        {"Aranyerdő",52,372},{"Szomjas-sivatag",172,372},{"Pöfetegdzsungel",268,452},
        {"Szarvasliget",104,176},{"Borostyánlépcső",108,240},{"Vihartű",108,280}};
static int atlas_page;

// A nevek helye a rajzon van megadva, a világbelit egyszer kell kiszámolni.
static void lands_place(void)
{
    static bool ready;
    for(unsigned i=0;i<sizeof(lands)/sizeof(lands[0]) && !ready;i++) LAND_FIX(lands[i]);
    ready=true;
}

static void atlas_jump(int y)
{
    if(y<36) { atlas_page^=1; return; }
    lands_place();
    int i=atlas_page*6+(y-36)/13;
    pin.set=true;
    pin.x=lands[i].x;
    pin.z=lands[i].z;
    zoom=4;
}

static int atlas_shown(const Hero *hero);
static void atlas_pin(const Hero *hero,int x,int y);

// A toll sávja a rajz fölött: Kész, három szín, Töröl. Toll nélkül csak a Toll gomb.
static void pen_bar(int x)
{
    if(!pen) { if(x>=108) pen=true; }
    else if(x<40) pen=false;
    else if(x<100) pen_color=fx_clamp((x-40)/20,0,INK_COLORS-1);
    else ink_undo();
    changed=true;
}
static void ink_start(int x,int y);

// Jelet tesz a térképre a küldetést adó mesterhez.
static void show_master(int trade)
{
    for(int i=0;i<town_count;i++)
        if(npcs[i].trade==trade)
        {
            pin.x=npcs[i].x;
            pin.z=npcs[i].z;
            pin.set=true;
        }
}

// A térképtok a Menüben. Aki rábök egyre, annak a világtérkép mutatja a kapuját.
static void find_map(Hero *hero, int k)
{
    (void)hero;
    const Passage *gate=&gates[HALL_GATE+2*map_hall(maps_mine.list[k].seed)];
    pin.x=gate->x;
    pin.z=gate->z;
    pin.set=true;
    choice_close();
    panel_close();
    panel_notice("Jelet tettem a térképre");
}

static void open_maps(void)
{
    int n=maps_count(),level=net_party()->rewards[net_local_slot()].progress.level;
    choice_open("Kincses térképek",find_map);
    for(int k=0;k<n;k++)
    {
        const TreasureMap *m=&maps_mine.list[k];
        char name[40],side[20],hint[64];
        map_name(m->seed,name,sizeof(name));
        snprintf(side,sizeof(side),"%d. szint",m->level);
        snprintf(hint,sizeof(hint),"%s, %s",gates[HALL_GATE+2*map_hall(m->seed)].label,ui_name(content_mob(map_boss(m->seed))->name));
        choice_row(k,name,side,hint,true);
    }
    if(!n) choice_row(0,"Üres a tok","",level<MAP_FIRST?"A 35. szinttől a csarnokok urai ejtik.":"Csarnok ura, kincsvakond, nevesített ejti.",false);
}

PanelAction panel_touch(Hero *hero, int x, int y, int *index)
{
    if (craft_panel_busy())
        return PANEL_NONE;
    if (y >= TAB_Y)
    {
        sing_close();
        tavern_close();
        choice_close();
        market_close();
        hall_gate_close();
        guide_close();
        town_close();
        chest_shown = false;
        return touch_tab(fx_clamp((x - 3) / 50, 0, TAB_COUNT - 1));
    }
    if (sing_shown())
    {
        sing_tap();
        return PANEL_NONE;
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
    if (hall_gate_shown())
        return hall_gate_touch(x, y) ? PANEL_PASSAGE : PANEL_NONE;
    if (guide_shown())
    {
        guide_touch(x, y);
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
        else if(y<19) pen_bar(x);
        else if(x<142 && pen) ink_start(x,y);
        else if(x<142) atlas_pin(hero,x,y);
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
            if(detail<0 && y>=26 && y<26+BOOK_ROW*(ROW_DUTY+(craft_mine.prof>0)))
                detail=(y-26)/BOOK_ROW;
            else if(detail>=ROW_CALLING && y>=115)
            {
                if(x<85) detail=-1;
                else
                {
                    show_master(detail==ROW_DUTY?TRADE_MASTER+craft_mine.prof:TRADE_CALLING);
                    panel_close();
                }
            }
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
            if(active_tab==TAB_MENU && y<23 && x>=74 && x<170) { guide_open(hero); return PANEL_NONE; }
            if(active_tab==TAB_MENU && y<23 && x>=174) { open_maps(); changed=true; return PANEL_NONE; }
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
        if(y>=132 && lug_hint(net_party(),net_local_slot())) { lug_toggle(net_party(),net_local_slot()); changed=true; return PANEL_NONE; }
        if(y>=132 && sing_offered()) { sing_start(); changed=true; return PANEL_NONE; }
        if(y>=132 && !hero->aloft && doors_here(hero->x,hero->z)) return PANEL_PASSAGE;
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
        if(flock_any() && y >= PAL_Y) pal_hold = 1;
        else saddle_hold = 1;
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
        if(i==TAB_SKILLS && tree_panel_points(&net_party()->rewards[net_local_slot()])>0) ui_fill(x+40,160,5,5,MINT); // Van elkölthető pont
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
    ui_background(SHEET_PLAY, 57, 134, 142, XP_Y - 134);
    ui_fill(64, 140, 128, 11, UI_INK);
    ui_fill(65, 141, 126, 9, UI_EMPTY);
    ui_fill(65 + 126 * from / 1000, 141, 126 * (to - from) / 1000, 9, gather_now() ? UI_SMOKE : UI_SMOKE_DARK);
    ui_fill(64 + 126 * craft_gather.frame / craft_gather.length, 138, 3, 15, UI_WHITE);
    for (int i = 0; i < craft_gather.rounds; i++)
        ui_fill(66 + i * 8, 136, 6, 3, i < craft_gather.hits ? GOLD : i < craft_gather.round ? ROSE : UI_INK);
}

// A társ élete, vagy hogy elő lehet venni.
static void draw_pal(int state, int level)
{
    int x = 199 + 27;
    char text[16];
    ui_fill(199 + 5, PAL_Y - 1, BUTTON_W - 10, 1, GOLD);
    if (!state)
    {
        ui_text_center(x, PAL_Y + 5, "Társ elő", PAPER, true);
        return;
    }
    if (pal_rest(state))
        snprintf(text, sizeof(text), "Pihen %d", pal_rest(state));
    else
        snprintf(text, sizeof(text), "%d HP", pal_life(state, level));
    ui_text_center(x, PAL_Y + 1, text, pal_rest(state) || state < 30 ? ROSE : MINT, true);
    int wide = BUTTON_W - 14, full = pal_rest(state) ? 0 : (state * (wide - 2) + PAL_FULL - 1) / PAL_FULL;
    ui_fill(199 + 7, PAL_Y + 12, wide, 5, UI_INK);
    ui_fill(199 + 8, PAL_Y + 13, wide - 2, 3, UI_EMPTY);
    ui_fill(199 + 8, PAL_Y + 13, full, 3, state < 30 ? ROSE : UI_LIFE);
}

static void draw_pet(const Hero *hero, int state)
{
    ui_background(SHEET_PLAY,199,QUICK_Y,BUTTON_W,QUICK_H);
    if (flock_any())
    {
        ui_text_center(199 + 27, QUICK_Y + 5, hero->mount ? "Leszáll" : "Nyereg", hero->mount ? MINT : PAPER, true);
        draw_pal(state, flock_level(hero));
        return;
    }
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
    ui_background(SHEET_PLAY, 57, 134, 142, XP_Y - 134);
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

#define PLAN_CELLS 132 // A főváros kétszeres méretben 128 széles
static uint8_t plan[PLAN_CELLS][PLAN_CELLS];
static Area plan_of;       // Erről a helyről készült
static int plan_x, plan_z; // A bal felső mezője

static void survey(Area area)
{
    if(plan_of.x==area.x && plan_of.z==area.z && plan_of.w==area.w && plan_of.h==area.h) return;
    plan_of=area;
    plan_x=area.x+area.w/2-PLAN_CELLS/2;
    plan_z=area.z+area.h/2-PLAN_CELLS/2;
    // Csak a hely saját mezői: a környező vadon kiszámolása sokáig tartana.
    int left=fx_clamp(area.x-plan_x,0,PLAN_CELLS),right=fx_clamp(left+area.w,0,PLAN_CELLS);
    int top=fx_clamp(area.z-plan_z,0,PLAN_CELLS),low=fx_clamp(top+area.h,0,PLAN_CELLS);
    memset(plan,NIGHT,sizeof(plan));
    for(int j=top;j<low;j++)
        for(int i=left;i<right;i++) plan[j][i]=minimap_ground_color(world_ground(plan_x+i,plan_z+j));
    for(int j=top;j<low;j++)
        for(int i=left;i<right;i++)
        {
            PropId prop=world_prop(plan_x+i,plan_z+j);
            int color=minimap_prop_color(prop),half=world_prop_reach(prop,plan_z+j);
            if(color<0) continue;
            for(int b=j-half;b<=j+half;b++)
                for(int a=i-half;a<=i+half;a++)
                    if(a>=left && a<right && b>=top && b<low) plan[b][a]=color;
        }
}

// Merre vezessen a térkép: a saját jelhez, vagy a követett küldetéshez.
static bool guide_goal(int local,int *x,int *z)
{
    if(pin.set) { *x=pin.x; *z=pin.z; return true; }
    return town_goal(&net_party()->rewards[local].journal,tracked,x,z);
}

#define TRAIL 1800
static RoutePoint trail[TRAIL];

void panel_guide(const Hero *hero,int local)
{
    int x=hero->x>>12,z=hero->z>>12,tx,tz;
    if(pin.set && !indoor(z) && abs(x-pin.x)<5 && abs(z-pin.z)<5) { pin.set=false; panel_notice("Megérkeztél a jelhez"); changed=true; }
    if(guide_goal(local,&tx,&tz)) route_update(x,z,tx,tz);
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

static void cell_point(int x,int z,int *dx,int *dy)
{
    minimap_point(x*FX_ONE+FX_ONE/2,z*FX_ONE+FX_ONE/2,dx,dy);
}

// Az alapra a pontok, az út és a nyíl. A minimap_step már elkészítette az alapot.
static void draw_map(const Hero heroes[], int count, int local)
{
    int at_x=heroes[local].x>>12,at_z=heroes[local].z>>12;
    int x,z;
    minimap_show();
    for(int i=0;i<gate_count;i++)
    {
        if(abs(gates[i].x-at_x)>13 || abs(gates[i].z-at_z)>13) continue;
        cell_point(gates[i].x,gates[i].z,&x,&z);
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
        int dx,dy;
        minimap_point(heroes[i].x,heroes[i].z,&dx,&dy);
        int distance=fx_length(dx,dy);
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
        minimap_point(v->mobs[i].x*256,v->mobs[i].y*256,&x,&z);
        bool rare=mob_rare(v->mobs[i].kind);
        int far=fx_length(x,z);
        if(rare && far>MAP_RADIUS-5) {
            // A ritka szörny ezüst pontja a korong széléről is hívogat.
            x=x*(MAP_RADIUS-5)/far;
            z=z*(MAP_RADIUS-5)/far;
        }
        else if(x<=-46 || x>=46 || z<=-46 || z>=46 || x*x+z*z>=46*46) continue;
        if(i==v->players[local].lock-1)
            for(int a=-5;a<=5;a++)
                for(int b=-5;b<=5;b++)
                    if(a*a+b*b<=29 && a*a+b*b>10 && on_map(x+a,z+b)) ui_row(MAP_Y+z+b)[MAP_X+x+a]=UI_WHITE;
        if(rare) draw_spot(x,z,UI_WHITE);
        else draw_dot(x,z,v->mobs[i].state&MOB_ANGRY || i==BOSS?ROSE:UI_GOLD);
    }
    // Az élő világ eseménye. Ha kilóg, a korong szélén mutatja az irányt.
    const HappenView *happen=&v->live.happen;
    if(happen->kind && happen->state<HAPPEN_WON)
    {
        Area here=area_at(at_x,at_z),there=area_at(happen->x/16,happen->y/16);
        minimap_point(happen->x*256,happen->y*256,&x,&z);
        int d=fx_length(x,z);
        if(d>MAP_RADIUS-4) { x=x*(MAP_RADIUS-4)/d; z=z*(MAP_RADIUS-4)/d; }
        if(here.x==there.x && here.z==there.z) draw_dot(x,z,PLUM);
    }
    // A saját mesterségem lelőhelyei a térképen.
    BAKED_NEAR(i,baked()->node_first,at_x,at_z,13)
    {
        const Node *n=node_at(i);
        if(abs(n->x-at_x)>13 || abs(n->z-at_z)>13) continue;
        cell_point(n->x,n->z,&x,&z);
        if(x<-47 || x>47 || z<-47 || z>47 || x*x+z*z>=47*47 || craft_node_taken(&v->craft,i)) continue;
        bool chest=n->group==GROUP_CHEST && stable_mine.pet==PET_MOLE && !pal_rest(net_party()->live.pals[net_local_slot()]); // A vakond kiszagolja
        if(!chest && !craft_master_of(craft_mine.prof,n->group)) continue;
        for(int k=-2;k<=2;k++)
            for(int j=-2+(k<0?-k:k);j<=2-(k<0?-k:k);j++)
                ui_row(MAP_Y+z+k)[MAP_X+x+j]=k || j?chest?UI_RED:BLUE:UI_WHITE;
    }
    const Journal *journal=&v->rewards[local].journal;
    for(int i=0;i<town_count;i++)
    {
        if(npcs[i].shape==LOOK_NONE) continue;
        cell_point(npcs[i].x,npcs[i].z,&x,&z);
        if(x>-47 && x<47 && z>-47 && z<47 && x*x+z*z<47*47 && town_here(&npcs[i]))
            draw_spot(x,z,npcs[i].line>=0 && !journal_taken(journal,npcs[i].line)?GOLD:MINT);
    }
    const Quest *q=journal_current(journal,tracked);
    int tx,tz;
    int length=0;
    if(guide_goal(local,&tx,&tz))
    {
        bool hunting=false;
        waypoint(at_x,at_z,&tx,&tz);
        // Ha már csak a tetemet kell átkutatni, oda vezet, nem egy újabb élőhöz.
        const CraftSeat *mine=&v->craft.seats[local];
        for(int i=0;i<MOB_COUNT && q && q->mob && mine->body!=q->mob && !pin.set;i++) {
            const ArenaMob *m=&v->mobs[i];
            if(m->hp && mob_base(m->kind)==q->mob && journal_taken(journal,tracked)
               && fx_length(m->x-(heroes[local].x>>8),m->y-(heroes[local].z>>8))<256) {
                tx=m->x/16;
                tz=m->y/16;
                hunting=true;
                break;
            }
        }
        cell_point(tx,tz,&x,&z);
        // A járható út pöttyei a korong széléig. Szörny felé és út híján egyenesen.
        int count=hunting?0:route_trace(at_x,at_z,trail,200);
        int last_x=0,last_z=0,skip=8; // A pontok ritkák: köztük is pöttyök kellenek
        for(int i=0;i<count;i++)
        {
            int a,b;
            cell_point(trail[i].x,trail[i].z,&a,&b);
            if(!i && fx_length(a,b)<20) continue; // A saját mezőm közepe, akár mögöttem
            if(trail[i].jump) { x=last_x; z=last_z; break; }
            int from_x=last_x,from_z=last_z,far=fx_length(a-last_x,b-last_z);
            bool over=false;
            while(skip<=far && !over)
            {
                int c=from_x+(a-from_x)*skip/far,e=from_z+(b-from_z)*skip/far;
                over=c*c+e*e>45*45;
                if(over) break;
                draw_step(c,e);
                last_x=c;
                last_z=e;
                skip+=5;
            }
            if(over) { x=last_x; z=last_z; break; }
            skip-=far;
            last_x=a;
            last_z=b;
        }
        int d=fx_length(x,z);
        if(d>47) { x=x*47/d; z=z*47/d; }
        length=count?0:fx_length(x,z);
        for(int step=10;step<length-3;step+=5)
            draw_dot(x*step/length,z*step/length,GOLD);
        draw_dot(x,z,GOLD);
    }
    // Észak a korong szélén vándorol.
    minimap_point(heroes[local].x,heroes[local].z-FX(10.5),&x,&z);
    ui_text_center(MAP_X+x+1,MAP_Y+z-5,"É",ROSE,true);
    draw_arrow(MAP_X,MAP_Y,16384+heroes[local].yaw-minimap_yaw());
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

// Az aranycsík a következő szintig telik, a friss rész egy ideig fehér. A szint
// a gyűrű alján, a két ív közötti résben áll.
static void draw_xp(const Progress *p, bool all)
{
    uint32_t next = xp_to_next(p->level);
    if (p->level != seen_level || p->xp != seen_xp)
    {
        // Belépéskor és karakterváltáskor ne villanjon.
        if (seen_level && (p->level > seen_level || (p->level == seen_level && p->xp > seen_xp)))
        {
            gained = p->level > seen_level ? p->xp : p->xp - seen_xp + (gain_left ? gained : 0);
            gain_left = XP_SHOWN;
        }
        else
            gain_left = 0;
        seen_level = p->level;
        seen_xp = p->xp;
    }
    else if (gain_left)
        gain_left--;
    int full = next ? (int)((uint64_t)p->xp * UI_WIDTH / next) : UI_WIDTH;
    int fresh = gain_left && next ? (int)((uint64_t)gained * UI_WIDTH / next) + 1 : 0;
    if (fresh > full)
        fresh = full;
    int state = full * 512 + fresh;
    if (all || state != drawn_xp)
    {
        ui_fill(0, XP_Y, UI_WIDTH, 5, UI_INK);
        ui_fill(0, XP_Y + 1, UI_WIDTH, 3, UI_EMPTY);
        ui_fill(0, XP_Y + 1, full - fresh, 3, UI_GOLD);
        ui_fill(full - fresh, XP_Y + 1, fresh, 3, UI_WHITE);
        for (int i = 1; i < 10; i++) // Tizedek, hogy ránézésre leolvasható legyen
            ui_fill(i * UI_WIDTH / 10, XP_Y + 1, 1, 3, UI_INK);
    }
    drawn_xp = state;
    if (all || p->level != drawn_level)
    {
        char text[8];
        ui_background(SHEET_PLAY, MAP_X - 7, 126, 14, 9);
        snprintf(text, sizeof(text), "%d", p->level);
        ui_text_center(MAP_X, 126, text, GOLD, true);
    }
    drawn_level = p->level;
}

static void draw_play(const Hero heroes[], int count, int local, bool all)
{
    const Hero *hero = &heroes[local];
    const Stats *stats = &hero->fighter.stats;

    if (all)
    {
        ui_background(SHEET_PLAY,0,0,UI_WIDTH,156);
    }
    int pal = flock_state(net_party(), local);
    if (all || pal != drawn_pal)
        draw_pet(hero, pal);
    drawn_pal = pal;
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

    draw_xp(&hero->progress, all);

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
    const Passage *gate=hero->aloft?NULL:doors_here(hero->x,hero->z);
    bool danger=false; // Ilyenkor az A üt, belépni érintéssel lehet
    for(int i=0;i<MOB_COUNT && gate;i++)
    {
        const ArenaMob *m=&net_party()->mobs[i];
        danger|=m->hp && fx_length(m->x*256-hero->x,m->y*256-hero->z)<FX(6);
    }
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
        const char *trial=inside?trial_text(&party->trial,local):NULL;
        const char *trick=inside?trick_text(&party->live.trick,local):NULL;
        bool urgent=party->trial.captive || party->trial.cast;
        if(trial && (urgent || (!party->mobs[0].warning && !trick))) text=trial;
        else if(inside && party->mobs[0].warning && party->hall.blow) text=hall_blow_text(party->hall.blow);
        else if(trick) text=trick;
        else if(inside && party->hall.shield) text="Védik! Előbb a segítőit";
        else if(task && party->hall.done<party->hall.need) text=task;
        else if(tavern_hint(hero)) text=tavern_hint(hero);
        else if(wayhouse_hint(hero)) text=wayhouse_hint(hero);
        else if(den_hint(hero)) text=den_hint(hero);
        else if(flock_hint(hero,party)) text=flock_hint(hero,party);
        else if(happen_hint(hero,party)) text=happen_hint(hero,party);
        else if(near && !ready) {
            snprintf(line,sizeof(line),"%s%s%s %d",inside?(party->wave==0?"1/3 ":party->wave==1?"2/3 ":"3/3 "):"",mob_elite(near)?"Vén ":"",
                     ui_name(content_mob(near->kind)->name),mob_level(near));
            text=line;
        }
        else if(inside && party->wave==3) text="Megtisztítva";
    }
    static char xp_line[48];
    if(gain_left && !notice_left && !inside && !ready)
    {
        uint32_t next=xp_to_next(hero->progress.level);
        if(next) snprintf(xp_line,sizeof(xp_line),"+%u XP, még %u",(unsigned)gained,(unsigned)(next-hero->progress.xp));
        if(next) text=xp_line;
    }
    if(aiming>=0) text="Hova? Bökj a térképre";
    else if(signal_text) text=signal_text; // A főellenség jelzése a legfontosabb
    else if(lug_hint(net_party(),local)) text=lug_hint(net_party(),local);
    else if(sing_offered()) text="Bökj ide: énekelj neki!";
    else if(gate && !story_open(gate))
    {
        snprintf(line,sizeof(line),"Zárva: %s",gate->label);
        text=line;
    }
    else if(gate)
    {
        snprintf(line,sizeof(line),"%s: %s",danger?"Bökj ide":"A",indoor(gate->z)?"Kilépés":gate->label);
        text=line;
    }
    else if(npc)
    {
        snprintf(line,sizeof(line),"A: %s  %s",npc->name,town_role(npc,&net_party()->rewards[local].journal));
        if(ui_text_width(line)>140) snprintf(line,sizeof(line),"A: %s",npc->name);
        text=line;
    }
    else if((hint=quest_work_hint(hero)) && !notice_left) text=hint;
    else if(((hint=drops_hint()) || (hint=craft_work_hint(hero))) && !notice_left) text=hint;
    else if(net_state()==NET_LOST) text="Megszakadt a kapcsolat";
    if (craft_gather.node>=0)
    {
        draw_gather();
        text = "";
    }
    else if (all || strcmp(text,drawn_text))
    {
        draw_ribbon(text, notice_left || aiming>=0 || text==signal_text);
        if(sing_offered() || lug_hint(net_party(),local)) ui_outline(58,135,140,20,GOLD);
        // Átjárónál a szalag gomb: aranykeret jelzi, hogy meg lehet érinteni.
        if(gate && text==line && story_open(gate)) ui_outline(58,135,140,20,GOLD);
    }
    snprintf(drawn_text,sizeof(drawn_text),"%s",text);

    int phase = clock_frames % MAP_FRAMES;
    if (all || phase == 0)
        minimap_look(hero->x, hero->z, view_yaw, plan_here(hero->x >> 12, hero->z >> 12));
    if (!all)
        minimap_step();
    else
        while (minimap_step()) {}
    if (all || phase == MAP_FRAMES - 1)
        draw_map(heroes, count, local);
}

static void draw_tree(const NetReward *r)
{
    tree_panel_draw(r, sure);
}

static int my_class(void) { return net_party()->rewards[net_local_slot()].progress.class_id; }
static int my_level(void) { return net_party()->rewards[net_local_slot()].progress.level; }

// A kasztküldetés sora és lapja a Naplóban.
static void draw_calling_row(int y)
{
    const Calling *c=&calling_mine;
    int cls=my_class();
    const CallingDef *d=calling_def(cls,c->step);
    bool offered=calling_offered(c,cls,my_level());
    char buf[32];
    card(5,y,246,BOOK_ROW-1,INK);
    label(12,y+3,MUTE,"Kaszt");
    label(68,y+3,c->taken?PAPER:MUTE,d?d->title:"Teljesítve");
    if(!d) return;
    if(c->taken) snprintf(buf,sizeof(buf),"%d/%d",c->count,d->count);
    else if(offered) snprintf(buf,sizeof(buf),"új");
    else snprintf(buf,sizeof(buf),"%d. szint",calling_level(c->step));
    label(247-ui_text_width(buf),y+3,calling_ready(c,cls)?GOLD:c->taken?MINT:MUTE,buf);
}

static void draw_calling(void)
{
    const Calling *c=&calling_mine;
    int cls=my_class();
    const CallingDef *d=calling_def(cls,c->step);
    char buf[96],goal[48];
    card(4,25,248,91,INK);
    if(d)
    {
        label(12,31,GOLD,d->title);
        snprintf(buf,sizeof(buf),"%d / %d",c->step+1,CALLING_STEPS);
        label(244-ui_text_width(buf),31,MUTE,buf);
        label(12,45,PAPER,d->story[0]);
        label(12,57,PAPER,d->story[1]);
        calling_goal(d,goal,sizeof(goal));
        snprintf(buf,sizeof(buf),"%s %s",goal,ui_name(calling_target(d)));
        label(12,72,MINT,buf);
        calling_reward(cls,c->step,buf,sizeof(buf));
        label(12,86,GOLD,buf);
        if(calling_ready(c,cls)) snprintf(buf,sizeof(buf),"Kész! Vissza Hugóhoz, a Céhházba.");
        else if(c->taken) snprintf(buf,sizeof(buf),"%d / %d",c->count,d->count);
        else if(calling_offered(c,cls,my_level())) snprintf(buf,sizeof(buf),"Hugónál veheted fel, a Céhházban.");
        else snprintf(buf,sizeof(buf),"%d. szinttől.",calling_level(c->step));
        label(12,101,PAPER,buf);
    }
    else label(12,43,MINT,"Hugó már nem tud mit kérni tőled.");
    card(7,119,72,31,SLATE);
    label(21,131,PAPER,"Vissza");
    card(85,119,164,31,GOLD);
    ui_text_center(167,129,"Út Hugóhoz",NIGHT,false);
}

// A mesterség küldetése a Naplóban: az utolsó sor és a lapja.
static void draw_duty_row(int y)
{
    const DutyDef *d=duty_def(craft_mine.prof,duty_mine.step);
    char buf[32];
    card(5,y,246,BOOK_ROW-1,INK);
    label(12,y+3,MUTE,"Mester");
    label(68,y+3,duty_mine.taken?PAPER:MUTE,d?d->title:"Teljesítve");
    if(!d) return;
    if(duty_mine.taken) snprintf(buf,sizeof(buf),"%d/%d",duty_progress(&duty_mine,&craft_mine),d->count);
    else if(duty_offered(&duty_mine,&craft_mine)) snprintf(buf,sizeof(buf),"új");
    else snprintf(buf,sizeof(buf),"%d. szint",duty_skill(duty_mine.step));
    label(duty_mine.taken || duty_offered(&duty_mine,&craft_mine)?226:247-ui_text_width(buf),y+3,duty_ready(&duty_mine,&craft_mine)?GOLD:duty_mine.taken?MINT:MUTE,buf);
}

static void draw_duty(void)
{
    const DutyDef *d=duty_def(craft_mine.prof,duty_mine.step);
    char buf[96];
    card(4,25,248,91,INK);
    if(d)
    {
        label(12,31,GOLD,d->title);
        snprintf(buf,sizeof(buf),"%d / %d",duty_mine.step+1,DUTY_STEPS);
        label(244-ui_text_width(buf),31,MUTE,buf);
        label(12,45,PAPER,d->story[0]);
        label(12,57,PAPER,d->story[1]);
        snprintf(buf,sizeof(buf),"%s: %d %s",duty_verb(d),d->count,ui_name(duty_target(d)));
        label(12,72,MINT,buf);
        duty_reward(craft_mine.prof,duty_mine.step,buf,sizeof(buf));
        label(12,86,GOLD,buf);
        if(duty_ready(&duty_mine,&craft_mine)) snprintf(buf,sizeof(buf),"Kész! Vidd el a mesterednek.");
        else if(duty_mine.taken) snprintf(buf,sizeof(buf),"%d / %d",duty_progress(&duty_mine,&craft_mine),d->count);
        else if(duty_offered(&duty_mine,&craft_mine)) snprintf(buf,sizeof(buf),"A mesterednél veheted fel.");
        else snprintf(buf,sizeof(buf),"%d. mesterségszinttől.",duty_skill(duty_mine.step));
        label(12,101,PAPER,buf);
    }
    else label(12,43,MINT,"A mestered már nem tud mit kérni tőled.");
    card(7,119,72,31,SLATE);
    label(21,131,PAPER,"Vissza");
    card(85,119,164,31,GOLD);
    ui_text_center(167,129,"Út a mesterhez",NIGHT,false);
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
    if(active_tab!=TAB_SKILLS && active_tab!=TAB_MENU) label(175,10,MUTE,"START  vissza");
    if(active_tab==TAB_QUESTS)
    {
        if(detail<0)
        {
            for(int i=0;i<LINES;i++)
            {
                const Quest *q=journal_current(j,i);
                bool taken=journal_taken(j,i);
                int y=26+BOOK_ROW*i;
                card(5,y,246,BOOK_ROW-1,tracked==i?DEEP:INK);
                label(12,y+3,tracked==i?MINT:MUTE,lines[i]);
                label(68,y+3,taken?PAPER:MUTE,q?q->title:"Teljesítve");
                if(!q) continue;
                snprintf(buf,sizeof(buf),"%d/%d",j->count[i],q->count);
                label(226,y+3,journal_ready(j,i)?GOLD:taken?MINT:MUTE,taken?buf:"új");
            }
            draw_calling_row(26+BOOK_ROW*ROW_CALLING);
            if(craft_mine.prof) draw_duty_row(26+BOOK_ROW*ROW_DUTY);
        }
        else if(detail==ROW_CALLING) draw_calling();
        else if(detail==ROW_DUTY) draw_duty();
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
        card(74,4,96,18,GOLD);
        ui_text_center(122,8,"Guide, Szörnykönyv",NIGHT,false);
        card(174,4,78,18,GOLD);
        ui_text_center(213,8,"Térképek",NIGHT,false);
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
    // Hogy hova enged be a történet, azt négy képpontonként elég tudni.
    enum { OPEN=4 };
    static bool open[CHART/OPEN+1][CHART/OPEN+1];
    int wide=fx_clamp((256/chart_scale*2+8)/9,1,6);
    for(int y=0;y<CHART && !local;y+=OPEN)
        for(int x=0;x<CHART;x+=OPEN)
        {
            int a=area.x+(x+OPEN/2-chart_dx)*256/chart_scale,b=area.z+(y+OPEN/2-chart_dy)*256/chart_scale;
            open[y/OPEN][x/OPEN]=(globe_at(a,b)&GLOBE_GROUND)==GROUND_WATER || story_may_enter(a,b);
        }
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
            int cell=globe_at(a,b),ground=cell&GLOBE_GROUND;
            // Az út vékonyabb egy képpontnál: a képpont alatti összes minta közt keresi.
            bool road=false;
            for(int j=0;j<wide && !road;j++)
                for(int i=0;i<wide && !road;i++) road=(globe_at(a+i*9/2,b+j*9/2)&GLOBE_GROUND)==GROUND_PATH;
            if(ground==GROUND_WATER && !road) continue;
            int color=minimap_ground_color(ground)+(cell&GLOBE_DARK?1:cell&GLOBE_LIT?0:grain<24);
            if(road || ground==GROUND_BRIDGE) color=GOLD;
            else if(cell&GLOBE_BLOCKED) color=cell&GLOBE_LIT?CLIFF:SHALE;
            else if(cell&GLOBE_WOOD) color=grain<30?LEAF:FIR;
            if(!open[y/OPEN][x/OPEN]) color=road?EDGE:grain<20?INK:SLATE;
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
            else if((c==minimap_ground_color(GROUND_ROCK) || c==minimap_ground_color(GROUND_SNOW)) &&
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

// A rajz egy képpontja mezőben. Hamis: a rajzon kívül van.
static bool chart_cell(int x,int y,int *a,int *b)
{
    if(!chart_scale || (unsigned)(x-CHART_X)>=CHART || (unsigned)(y-CHART_Y)>=CHART) return false;
    if(x<CHART_X+chart_dx || y<CHART_Y+chart_dy) return false;
    *a=chart_of.x+((x-CHART_X-chart_dx)<<8)/chart_scale;
    *b=chart_of.z+((y-CHART_Y-chart_dy)<<8)/chart_scale;
    return *a<chart_of.x+chart_of.w && *b<chart_of.z+chart_of.h;
}

static void ink_dot(int x,int y,int color)
{
    static const uint8_t colors[INK_COLORS]={UI_RED,UI_WHITE,BLUE};
    for(int k=0;k<4;k++)
    {
        int a=x+(k&1),b=y+(k>>1);
        if((unsigned)(a-CHART_X)<CHART && (unsigned)(b-CHART_Y)<CHART) ui_row(b)[a]=colors[color];
    }
}

// Az i. szakasz. Ami kilóg a rajzból, azt a pontonkénti vágás hagyja el.
static void ink_draw(int i)
{
    int from[2],to[2],color;
    ink_line(i,from,to,&color);
    if((from[0]<chart_of.x && to[0]<chart_of.x) || (from[1]<chart_of.z && to[1]<chart_of.z) ||
       (from[0]>=chart_of.x+chart_of.w && to[0]>=chart_of.x+chart_of.w) ||
       (from[1]>=chart_of.z+chart_of.h && to[1]>=chart_of.z+chart_of.h)) return;
    int x=chart_x(from[0]),y=chart_y(from[1]),dx=chart_x(to[0])-x,dy=chart_y(to[1])-y;
    int steps=abs(dx)>abs(dy)?abs(dx):abs(dy);
    for(int k=0;k<=steps;k++) ink_dot(x+(steps?dx*k/steps:0),y+(steps?dy*k/steps:0),color);
}

static void ink_start(int x,int y)
{
    int a,b;
    if(!chart_cell(x,y,&a,&b)) return;
    ink_begin(pen_color,a,b);
    inking=true;
}

// Húzás közben csak az új szakasz készül el, a teljes térkép ritkábban.
static void ink_drag(int x,int y)
{
    int a,b;
    if(chart_cell(x,y,&a,&b) && ink_to(a,b,1+2*256/chart_scale)) ink_draw(ink_mine.count-1);
}

static void atlas_pin(const Hero *hero,int x,int y)
{
    int a,b;
    (void)hero;
    if(!chart_cell(x,y,&a,&b)) return;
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
    lands_place();
    if(away) land_from_plan(spots[shown_realm][0],spots[shown_realm][1],&x,&z);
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
    if(pen)
    {
        static const uint8_t inks[INK_COLORS]={UI_RED,UI_WHITE,BLUE};
        card(4,2,34,14,GOLD);
        ui_text_center(21,3,"Kész",NIGHT,false);
        for(int i=0;i<INK_COLORS;i++)
        {
            card(41+i*20,2,17,14,i==pen_color?DEEP:SLATE);
            ui_fill(46+i*20,6,7,6,inks[i]);
        }
        card(103,2,39,14,SLATE);
        ui_text_center(122,3,"Töröl",ink_mine.count?PAPER:MUTE,false);
    }
    else
    {
        label(10,5,MINT,near && town?town->name:near?world_place_name(x,z):
          realm(x,z)==REALM_SMOKE?"Túlfüst":realm(x,z)==REALM_EMBER?"Hamutál":realm(x,z)==REALM_DEEP?"Alvilág":
          realm(x,z)==REALM_ABYSS?"Tengerfenék":"A világ");
        card(110,2,32,14,SLATE);
        ui_text_center(126,3,"Toll",PAPER,false);
    }
    for(int i=0;i<8;i++) ui_color(UI_FREE+i,sea_palette[i]);
    ui_outline(CHART_X-4,CHART_Y-4,CHART+8,CHART+8,EDGE);
    ui_outline(CHART_X-3,CHART_Y-3,CHART+6,CHART+6,GOLD);
    ui_outline(CHART_X-2,CHART_Y-2,CHART+4,CHART+4,MUTE);
    ui_outline(CHART_X-1,CHART_Y-1,CHART+2,CHART+2,NIGHT);
    for(int y=0;y<CHART;y++) memcpy(ui_row(y+CHART_Y)+CHART_X,chart[y],CHART);
    for(int i=0;i<ink_mine.count;i++) ink_draw(i);
    for(int i=8;i<12 && !near && !realm(x,z);i+=2) // A révek útja
    {
        int from_x=chart_x(gates[i].x),from_y=chart_y(gates[i].z),dx=chart_x(gates[i].tx)-from_x,dy=chart_y(gates[i].tz)-from_y;
        int steps=fx_length(dx,dy)/3;
        for(int k=1;k<steps;k++)
        {
            int px=from_x+dx*k/steps,py=from_y+dy*k/steps;
            if((unsigned)(px-CHART_X)<CHART && (unsigned)(py-CHART_Y)<CHART) ui_fill(px,py,1,1,BLUE);
        }
    }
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

void panel_draw(const Hero heroes[], int count, int local, int16_t camera_yaw)
{
    view_yaw = camera_yaw;
    bool all = changed;
    changed = false;
    clock_frames++;
    if (notice_left)
        notice_left--;

    if (all)
        draw_tabs();
    static bool sang; // Magától is vége szakadhat
    if(sang!=sing_shown())
    {
        sang=sing_shown();
        all=true;
    }
    if(sing_shown())
    {
        if(all || clock_frames&1) sing_draw();
    }
    else if(tavern_shown())
    {
        if(all || clock_frames&1) tavern_draw();
    }
    else if(choice_shown())
    {
        if(all || clock_frames%10==0) choice_draw();
    }
    else if(hall_gate_shown())
    {
        if(all || clock_frames%10==0) hall_gate_draw();
    }
    else if(guide_shown())
    {
        if(all) guide_draw(&heroes[local]);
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
