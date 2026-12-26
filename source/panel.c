#include "panel.h"
#include "baked.h"
#include "parts.h"
#include "breeds.h"
#include "emote.h"
#include "land.h"
#include "load.h"
#include "regions.h"
#include "menu_style.h"

#include <nds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chart.h"
#include "bag.h"
#include "lug.h"
#include "map_pins.h"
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
#include "fates_ui.h"
#include "jobs_ui.h"
#include "errands.h"
#include "mafia_ui.h"
#include "rovers_door.h"
#include "guide.h"
#include "delve_ui.h"
#include "hall_gate.h"
#include "ink.h"
#include "market.h"
#include "minimap.h"
#include "pets.h"
#include "prefs.h"
#include "prizes.h"
#include "quest_guide.h"
#include "quest_work.h"
#include "quests.h"
#include "renown.h"
#include "rests.h"
#include "route.h"
#include "stable.h"
#include "casino_ui.h"
#include "tavern_ui.h"
#include "wayhouse.h"
#include "town.h"
#include "trail.h"
#include "tree_panel.h"
#include "sky.h"
#include "ui.h"
#include "voice.h"
#include "agenda.h"
#include "world.h"
#include "trades.h"

#define MAP_NEWS      10  // Ennyi képkockánként nézi meg, milyen jelek vannak a közelben
#define MAP_GOAL      3   // És ennyinként, merre van a cél
#define RING_INNER    57
#define RING_OUTER    62
#define RING_MAX      2400
#define RING_LEVELS   128
#define BUTTON_W      54
#define SKILL_H       51
#define QUICK_Y       113
#define QUICK_H       39
#define TAB_Y         157
#define XP_Y          152 // Az XP-csík a fülek fölött, teljes szélességben
#define XP_SHOWN      110 // Ennyi képkockáig villog a friss XP
#define NOTICE_FRAMES 100
#define RIBBON_W      136 // Ennyi szöveg fér a szalagra
#define RIBBON_REST   50  // Csúszás előtt és után ennyit áll

// A Mentés gomb a Menü fül alján
#define SAVE_BTN_X 178
#define SAVE_BTN_Y 128
#define SAVE_BTN_W 70
#define SAVE_BTN_H 20

enum { TAB_BAG, TAB_SKILLS, TAB_QUESTS, TAB_PARTY, TAB_MENU, TAB_COUNT };

// A Napló sorai: a vállalt küldetések, a kasztküldetés, a munkák és a mester küldetése.
#define BOOK_ROW   14
#define WAY_X      209 // A Napló sorainak végén a távolság gombja
#define BOOK_LINES 8 // Ennyi sor egy lapon, alatta a lapozó
enum { ROW_CALLING = LOG_ROOM, ROW_LANDS, ROW_JOBS, ROW_FATES, ROW_DUTY, BOOK_ROWS };
static int book_page, land_page;
#define LAND_LINES 6
#define LAND_PAGES ((REALMS + LAND_LINES - 1) / LAND_LINES)

#define MATE_ROW 23 // Egy társ sora a Csapat fülön, négy fér el

static const uint8_t skill_pos[PREF_PLACES][2] = { { 3, 3 }, { 199, 3 }, { 3, 57 }, { 199, 57 }, { 3, QUICK_Y }, { 199, QUICK_Y } };

// Az élet és a füst íve: a gyűrű képpontjai és a magasságuk az íven.
static struct
{
    uint8_t x, y;
    uint8_t level; // 0 lent, RING_LEVELS - 1 fent
    bool right;
} ring[RING_MAX];
static int ring_count;

static bool bag_shown, chest_shown;
static int active_tab=-1, tracked, detail=-1;
static bool changed;
static int16_t view_yaw;          // Merre néz a kamera: arra néz a kerek térkép is

void panel_drag(const Input *input) { chart_drag(input); }

static int aiming=-1;            // Erre a gombra várja a helyet a térképen
static bool aimed;               // Most érintette meg
static int aim_dx, aim_dy;       // Térképi képpont
static bool crafting;           // A Tudás fülön a mesterség látszik
static bool gifting;            // A Csapat fülön az ajándék
static int saddle_hold;         // Mióta nyomja a nyereg gombját
static int pal_hold;            // Mióta nyomja a Társ gombot
static int quick_good;
int panel_good(void) { return quick_good; }
static int quick_hold;          // Mióta nyomja az italgombot
static bool sure;                // Az újraosztás első nyomása megvolt
static const char *notice, *signal_text;
static int notice_left;
static int clock_frames;

// A legutóbb kirajzolt állapot: csak a változás rajzolódik újra.
static int drawn_state[PREF_PLACES], drawn_life, drawn_smoke, drawn_sky;
static int drawn_range;           // Célzáskor a hatótáv köre a térképen
static int drawn_xp, drawn_level; // Csíkhossz képpontban
static uint32_t seen_xp, gained;  // A legutóbb látott XP, és amennyi most jött
static int seen_level, gain_left;
static char drawn_text[96];
static int ribbon_clock; // Mióta látszik a szalag szövege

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
    minimap_init();
    map_pins_init();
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
    if (notice != text || notice_left < NOTICE_FRAMES - 10)
        ribbon_clock = 0;
    int extra = ui_text_width(text) - RIBBON_W;
    notice = text;
    notice_left = NOTICE_FRAMES + (extra > 0 ? extra : 0);
}

// Szabad-e a szalag annak, aki ezt írná ki.
bool panel_free(const char *text) { return !notice_left || notice==text; }

void panel_world(void)
{
    if(craft_panel_busy() || town_talking() || market_shown() || choice_shown() || tavern_shown() || casino_shown() || chest_shown) return;
    if(active_tab>=0) panel_close();
    if(!chart_world()) panel_close();
    changed=true;
}

int panel_tracked(void) { return tracked; }
void panel_track(int slot) { tracked = slot; }

// Mindig egy élő küldetést követünk, ha van.
static int followed(void)
{
    int busy = journal_busy(&journal_mine); // Kíséret közben az az út kell, a felső sor is arról szól
    if (busy >= 0)
        return busy;
    if (!journal_at(&journal_mine, tracked))
        tracked = agenda_first();
    return tracked;
}

// A Napló sorai felülről: melyik helyről szól a row. sor, vagy -1.
static int8_t book_order[LOG_ROOM]; // Ahogy a lapot kirajzoltuk: bökéskor is ez érvényes
static int book_count;
static int book_row(int row)
{
    if (row < book_count)
        return book_order[row];
    row -= book_count;
    for (int i = LOG_ROOM; i < BOOK_ROWS; i++)
        if ((i != ROW_DUTY || craft_mine.prof) && !row--)
            return i;
    return -1;
}

static int book_pages(void) { return (journal_used(&journal_mine) + 4 + (craft_mine.prof > 0) + BOOK_LINES - 1) / BOOK_LINES; }
bool panel_chest(void) { return chest_shown; }

bool panel_talk(const Npc *npc)
{
    panel_close();
    if (npc->trade != TRADE_CHEST)
        town_open(npc);
    else if (chest_open())
    {
        chest_shown = true;
        voice_say(npc->name, ""); // Nyikorog
    }
    else
        panel_notice("A ládát újabb játék mentette");
    panel_changed();
    return true;
}

bool panel_close(void)
{
    if (sing_close()) { changed=true; return true; }
    if (tavern_close() || casino_close() || choice_close() || hall_gate_close() || guide_close() || market_close()) { changed=true; return true; }
    if (chest_shown) { chest_shown=false; changed=true; return true; }
    if (town_close()) { changed=true; return true; }
    if (chart_close()) { changed=true; return true; }
    if (active_tab<0) return false;
    craft_panel_leave();
    active_tab=detail=-1;
    bag_shown = gifting = false;
    changed = true;
    return true;
}

static PanelAction touch_tab(int tab)
{
    chart_close();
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

bool panel_crafting(void) { return active_tab==TAB_SKILLS && crafting; }

void panel_craft(int page)
{
    if(active_tab!=TAB_SKILLS) touch_tab(TAB_SKILLS);
    crafting=true;
    craft_panel_open(page);
}

// Csarnokban és ellenfél közelében a harc gombjai nem nyithatnak menüt.
bool panel_danger(void)
{
    const HostPacket *v = net_party();
    const PlayerPacket *a = &v->players[net_local_slot()];
    if (in_hall(a->y / 16) || panel_fighting())
        return true;
    for (int i = 0; i < MOB_COUNT; i++)
        if (v->mobs[i].hp && !mob_peaceful(v->mobs[i].kind) && !mafia_peace(&v->live.mafia, i) && fx_length(v->mobs[i].x - a->x, v->mobs[i].y - a->y) < 10 * 16)
            return true;
    return false;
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
    if(quick_hold<=QUICK_FRAMES) quick_hold++; // Harcban a hosszú nyomás is iszik
    if(quick_hold>QUICK_FRAMES && !panel_danger())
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
        flock_open();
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

void panel_battle(bool struck)
{
    static bool fought;
    bool fight = panel_fighting(), first = fight && !fought;
    fought = fight;
    if (prefs_pick(PREF_HOME) || (!first && !(struck && panel_danger())))
        return;
    while (panel_close()) {} // Amit utána ütés nélkül maga nyit ki, az nyitva maradhat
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

// Jelet tesz a térképre a küldetést adó mesterhez.
static void show_master(int trade)
{
    for(int i=0;i<town_count;i++)
        if(npcs[i].trade==trade)
        {
            chart_mark(npcs[i].x,npcs[i].z);
        }
}

// A térképtok a Menüben. Aki rábök egyre, annak a világtérkép mutatja a kapuját.
static void find_map(Hero *hero, int k)
{
    (void)hero;
    const Passage *gate=&gates[HALL_GATE+2*map_hall(maps_mine.list[k].seed)];
    chart_mark(gate->x,gate->z);
    choice_close();
    panel_close();
    panel_notice("Jelet tettem a térképre");
}

static void show_calling(void);
static bool land_touch(int x,int y);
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

// A műhely a szalagról nyílik. Lelőhelynél és harcban a szalag mást jelent.
static bool bench_here(const Hero *hero)
{
    return craft_bench_near(hero) && !hero->mount && craft_gather.node<0 && !panel_danger();
}

// A Menü detail értékei: 0 és 1 a szabályok, 2 a hat térképgomb.
static void settings_touch(int x, int y)
{
    if (y < 24)
    {
        detail = x < 64 ? -1 : x / 64 - 1;
        return;
    }
    int row = (y - 24) / 22, step = x < 150 ? -1 : 1;
    if (detail < 2)
    {
        if (row < 5) prefs_next(detail * 5 + row, step);
        return;
    }
    if (row >= PREF_PLACES) return;
    int what = prefs_place(row);
    do
    {
        what += step;
        if (what == PUT_EMPTY + 1) what = PUT_GOOD + 1;
        if (what == PUT_GOOD) what = PUT_EMPTY;
        if (what == PUT_DEFAULT) what = PUT_GOOD + GOOD_END - 1;
        if (what == PUT_GOOD + GOOD_END) what = PUT_SKILL;
        if (what < PUT_GOOD) break;
        int id = what - PUT_GOOD;
        if (craft_good(id) && craft_good(id)->kind < GOOD_GEM && craft_have(&craft_mine, GOOD_BASE + id)) break;
    } while (true);
    prefs_put(row, what);
}

static void settings_draw(void)
{
    static const char *tabs[] = {"Vissza","Játék","Kijelző","Gombok"};
    static const char *places[] = {"Bal fent","Jobb fent","Bal közép","Jobb közép","Bal lent","Jobb lent"};
    static const char *buttons[] = {"","Képesség 1","Képesség 2","Képesség 3","Képesség 4",
                                    "Gyorsital","Nyereg","Társ","Nyereg + társ","Üres"};
    for (int i=0; i<4; i++)
    {
        card(2+i*64,2,60,20,i==detail+1?DEEP:INK);
        ui_text_center(32+i*64,7,tabs[i],i==detail+1?MINT:GOLD,true);
    }
    for (int i=0; i<(detail==2?PREF_PLACES:5); i++)
    {
        int y=24+i*22, id=detail*5+i;
        const char *value;
        if (detail==2)
        {
            int what=prefs_place(i);
            value=what>=PUT_GOOD?craft_good(what-PUT_GOOD)->name:buttons[what];
        }
        else value=prefs_value(id);
        card(4,y,248,20,INK);
        label(10,y+5,PAPER,detail==2?places[i]:prefs_name(id));
        label(112,y+5,GOLD,"-");
        ui_text_center(181,y+5,value,MINT,false);
        label(240,y+5,GOLD,"+");
    }
    if (detail<2) ui_text_center(128,140,detail?"A koboldoddal együtt mentődik":"Tempó és ellenfelek: a gazda dönt",MUTE,false);
}

PanelAction panel_touch(Hero *hero, int x, int y, int *index)
{
    if (craft_panel_busy())
        return PANEL_NONE;
    if (y >= TAB_Y)
    {
        sing_close();
        tavern_close();
        casino_close();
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
    if (casino_shown())
    {
        casino_touch(x, y);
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
    if(chart_open())
    {
        if(!chart_touch(hero,x,y)) panel_close();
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
            if(detail<0 && y>=26+BOOK_ROW*BOOK_LINES) book_page=(book_page+1)%book_pages();
            else if(detail<0 && y>=26)
            {
                detail=book_row(book_page*BOOK_LINES+(y-26)/BOOK_ROW);
                // A sor végén a távolság egy gomb: rögtön azt követi.
                if(detail>=0 && detail<LOG_ROOM && x>=WAY_X && journal_at(&journal_mine,detail))
                {
                    static char text[80];
                    tracked=detail;
                    chart_unmark();
                    snprintf(text,sizeof(text),"Követed: %s",journal_at(&journal_mine,detail)->title);
                    panel_close();
                    panel_notice(text);
                    changed=true;
                    return PANEL_NONE;
                }
                sure=false;
                if(detail==ROW_JOBS) { detail=-1; jobs_ui_open(); }
                if(detail==ROW_FATES) { detail=-1; fates_ui_open(); }
            }
            else if(detail==ROW_LANDS) { if(land_touch(x,y)) panel_close(); }
            else if(detail>=ROW_CALLING && y>=115)
            {
                if(x<85) detail=-1;
                else
                {
                    if(detail==ROW_DUTY) show_master(TRADE_MASTER+craft_mine.prof);
                    else show_calling();
                    panel_close();
                }
            }
            else if(detail>=0 && y>=115)
            {
                if(x<85) detail=-1;
                else if(x<168)
                {
                    // Elsőre csak rákérdez.
                    if(sure) { journal_drop(&journal_mine,detail); detail=-1; }
                    sure=!sure;
                }
                else { tracked=detail; chart_unmark(); panel_close(); }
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
            if(y>=121 && x>=184)
            {
                // A tánca a jel: a társak innen tudják, hogy gyülekező van.
                emote_dance();
                panel_close();
                if(emote_dancing()) panel_notice(emote_dance_name(net_party()->rewards[net_local_slot()].breed));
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
            if(crafting && y<22 && x>=128) { if(craft_mine.prof) craft_panel_open(PAGE_ARTS); changed=true; return PANEL_NONE; }
            if(!crafting || y<22) return touch_tree(x,y,index);
            craft_panel_touch(hero,x,y);
            return PANEL_NONE;
        }
        else
        {
            if (active_tab==TAB_MENU && detail>=0) { settings_touch(x,y); changed=true; return PANEL_NONE; }
            if (active_tab==TAB_MENU && y>=101 && y<126) { detail=0; changed=true; return PANEL_NONE; }
            if(active_tab==TAB_MENU && y<23 && x>=44 && x<140) { guide_open(hero); return PANEL_NONE; }
            if(active_tab==TAB_MENU && y<23 && x>=142 && x<198) { open_maps(); changed=true; return PANEL_NONE; }
            if(active_tab==TAB_MENU && y<23 && x>=200) { flock_open(); changed=true; return PANEL_NONE; }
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
        if(y>=132 && !hero->aloft && !quest_guide_first(hero) && doors_here(hero->x,hero->z)) return PANEL_PASSAGE;
        const Npc *npc=quest_guide_talk(hero);
        if(y>=132 && npc) { panel_talk(npc); return PANEL_NONE; }
        int shared=y>=132 && quests_shared()?quests_take(quests_shared()):-1;
        if(shared>=0) { tracked=shared; panel_notice("Közösen csináljátok"); return PANEL_NONE; }
        if(y>=132 && bench_here(hero)) { craft_bench_pick(hero); panel_craft(PAGE_RECIPES); return PANEL_NONE; }
        if(y>=132) touch_tab(TAB_QUESTS);
        else
        {
            chart_show(hero);
            changed=true;
        }
        return PANEL_NONE;
    }
    int place = (y >= QUICK_Y ? 4 : y >= 56 ? 2 : 0) + !left;
    int what = prefs_place(place);
    if (what >= PUT_POTION)
    {
        if (what == PUT_POTION || what >= PUT_GOOD)
        {
            quick_good = what == PUT_POTION ? craft_mine.quick : what - PUT_GOOD;
            quick_hold = 1;
        }
        else if (what == PUT_PAL || (what == PUT_BOTH && flock_any() && y >= skill_pos[place][1] + 18))
            pal_hold = 1;
        else if (what != PUT_EMPTY) saddle_hold = 1;
        return PANEL_NONE;
    }
    *index = what - PUT_SKILL;
    const SkillDef *skill = content_skill(hero->skills.id[*index]);
    if (!skill)
    {
        if (!panel_danger())
            return touch_tab(TAB_SKILLS);
        panel_notice("Üres gomb. Harc után a Tudásban töltheted.");
        return PANEL_NONE;
    }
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

// Ráépül a szörnyön lévő hatásra, vagy reagál az elemével.
static bool builds_on(const HostPacket *v, int mob, const SkillDef *s)
{
    return mob_has(&v->mobs[mob], s->combo) || element_pair(element_on(v, mob), skill_element(s->id));
}

// Van-e hatótávon belül olyan célpont, amire most rá tud épülni.
static bool combo_ready(const Hero *hero, int slot)
{
    const SkillDef *s = content_skill(hero->skills.id[slot]);
    if (!s || (s->combo == STATUS_NONE && !skill_element(s->id)) || hero->skills.cooldown[slot]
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
        if (!single && builds_on(v, i, s))
            return true;
        near = i;
        best = single ? d : best;
    }
    return single && near >= 0 && builds_on(v, near, s);
}

static void draw_skill(const Hero *hero, int slot, int x, int y, int height)
{
    const SkillDef *skill = content_skill(hero->skills.id[slot]);

    ui_background(SHEET_PLAY,x,y,BUTTON_W,height);
    if (!skill)
    {
        ui_text_center(x + BUTTON_W / 2, y + 19, "+", UI_TAN, true);
        return;
    }

    int wait = hero->skills.cooldown[slot];
    int cost = skill_mana_cost(skill, &hero->fighter);
    bool affordable = hero->fighter.mana >= cost;
    char text[16];

    ui_skill(skill->id, x + (height == QUICK_H ? 4 : 11), y + 4);
    if (!affordable)
        ui_darken(x + 4, y + 4, BUTTON_W - 8, height - 8);
    else if (wait)
    {
        // Fentről lefelé világosodik ki.
        int full = skill->cooldown * COMBAT_FPS / 10;
        int h = (wait * (height - 8) + full - 1) / full;
        ui_darken(x + 4, y + height - 4 - h, BUTTON_W - 8, h);
    }
    if (wait)
    {
        snprintf(text, sizeof(text), "%d", (wait + COMBAT_FPS - 1) / COMBAT_FPS);
        ui_text_center(x + BUTTON_W / 2, y + 15, text, UI_WHITE, true);
    }
    snprintf(text, sizeof(text), "%d", cost);
    ui_text_center(x + (height == QUICK_H ? 42 : BUTTON_W / 2), y + height - 14, text, affordable ? UI_GREEN : UI_RED, true);
    // Arany, lüktető keret: most érdemes. Fehér: helyet vár a térképen.
    if (slot == aiming || combo_ready(hero, slot))
    {
        int color = slot == aiming ? UI_WHITE : clock_frames & 16 ? UI_CREAM : GOLD;
        for (int i = 0; i < 3; i++)
            ui_outline(x + i, y + i, BUTTON_W - 2 * i, height - 2 * i, color);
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

static int quick_wait(const Hero *hero, int good)
{
    int magic = craft_magic_wait(good);
    return magic > hero->potion_wait ? magic : hero->potion_wait;
}

static void draw_quick(const Hero *hero, int good, int x, int y)
{
    char text[8];

    int have = good ? craft_have(&craft_mine, GOOD_BASE + good) : hero->potions;
    if (good)
        craft_icon(GOOD_BASE + good, x + 6, y + 3, true);
    else
        ui_sprite(0, SHEET_QUICK, 32, 32, x + 6, y + 3, RAMP_GOLD);
    if (!have || quick_wait(hero, good))
        ui_darken(x + 4, y + 4, BUTTON_W - 8, QUICK_H - 8);
    if (quick_wait(hero, good) && have)
        snprintf(text, sizeof(text), "%d", (quick_wait(hero, good) + COMBAT_FPS - 1) / COMBAT_FPS);
    else
        snprintf(text, sizeof(text), "x%d", have);
    ui_text_center(x + 39, y + 22, text, UI_CREAM, true);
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
static void draw_pal(int state, int level, int left, int top)
{
    int x = left + 27;
    char text[16];
    ui_fill(left + 5, top - 1, BUTTON_W - 10, 1, GOLD);
    if (!state)
    {
        ui_text_center(x, top + 5, "Társ elő", PAPER, true);
        return;
    }
    if (pal_rest(state))
        snprintf(text, sizeof(text), "Pihen %d", pal_rest(state));
    else
        snprintf(text, sizeof(text), "%d HP", pal_life(state, level));
    ui_text_center(x, top + 1, text, pal_rest(state) || state < 30 ? ROSE : MINT, true);
    int wide = BUTTON_W - 14, full = pal_rest(state) ? 0 : (state * (wide - 2) + PAL_FULL - 1) / PAL_FULL;
    ui_fill(left + 7, top + 12, wide, 5, UI_INK);
    ui_fill(left + 8, top + 13, wide - 2, 3, UI_EMPTY);
    ui_fill(left + 8, top + 13, full, 3, state < 30 ? ROSE : UI_LIFE);
}

static void draw_pet(const Hero *hero, int state, int left, int y, int what)
{
    if (what == PUT_PAL)
    {
        draw_pal(state, flock_level(hero), left, y + 10);
        return;
    }
    if (what == PUT_BOTH && flock_any())
    {
        ui_text_center(left + 27, y + 5, hero->mount ? "Leszáll" : "Nyereg", hero->mount ? MINT : PAPER, true);
        draw_pal(state, flock_level(hero), left, y + 18);
        return;
    }
    ui_sprite(32, SHEET_QUICK, 32, 32, left + 11, y + 3, RAMP_GOLD);
    if (!hero->mount) ui_darken(left + 4, y + 4, BUTTON_W - 8, QUICK_H - 8);
    ui_text_center(left + 27, y + 23, hero->mount ? "Leszáll" : "Nyereg", hero->mount ? MINT : PAPER, true);
}

static void draw_ring(int life, int smoke)
{
    for (int i = 0; i < ring_count; i++)
    {
        bool left = !ring[i].right != prefs_pick(PREF_RING); // Az élet oldala
        int value = left ? life : smoke;
        int bright = left ? UI_LIFE : UI_SMOKE;
        int color = ring[i].level >= value ? UI_EMPTY
                    : ring[i].level >= value - 2 ? UI_WHITE : bright;
        // Vékony sötét perem alul, hogy domborúnak hasson.
        int dx = ring[i].x - MAP_X, dy = ring[i].y - MAP_Y;
        if (color == bright && dx * dx + dy * dy < (RING_INNER + 2) * (RING_INNER + 2))
            color = bright + 1;
        ui_row(ring[i].y)[ring[i].x] = color;
    }
}

// Ami nem fér ki a szalagra, az lassan végigcsúszik rajta: semminek se vesszen el a vége.
static int ribbon_step(int extra)
{
    int t = ribbon_clock % (RIBBON_REST * 2 + extra) - RIBBON_REST;
    return fx_clamp(t, 0, extra) & ~1; // Minden második képkockában rajzol újra
}

static void draw_ribbon(const char *text, bool is_notice)
{
    int extra = ui_text_width(text) - RIBBON_W, color = is_notice ? UI_LIFE_DARK : UI_INK;
    ui_background(SHEET_PLAY, 57, 134, 142, XP_Y - 134);
    if (extra <= 0)
        ui_text_center(MAP_X, 139, text, color, false);
    else
        ui_text_clip(MAP_X - RIBBON_W / 2 - ribbon_step(extra), 139, text, color, MAP_X - RIBBON_W / 2, MAP_X + RIBBON_W / 2);
}

// Igaz, ha a szalagot újra kell rajzolni.
static bool ribbon_moves(const char *text)
{
    static int drawn;
    int extra = ui_text_width(text) - RIBBON_W;
    if (strncmp(text, drawn_text, 8)) // Egy visszaszámlálás a végén ne kezdje elölről
        ribbon_clock = 0;
    else
        ribbon_clock++;
    int now = extra > 0 ? ribbon_step(extra) : 0;
    bool moved = now != drawn;
    drawn = now;
    return moved || strcmp(text, drawn_text);
}

static RoutePoint trail[200];

void panel_guide(const Hero *hero,int local)
{
    int who=ink_news();
    if(who>=0 && who!=local && net_party()->players[who].id && !notice_left && !chart_open())
    {
        static char text[40];
        snprintf(text,sizeof(text),"%.8s rajzolt a térképre",net_party()->players[who].name);
        panel_notice(text);
    }
    if(chart_guide(hero,local,followed())) { panel_notice("Megérkeztél a jelhez"); changed=true; }
}

static void cell_point(int x,int z,int *dx,int *dy)
{
    minimap_point(x*FX_ONE+FX_ONE/2,z*FX_ONE+FX_ONE/2,dx,dy);
}

// Ami áll: az átjárók, a fogadók, a lelőhelyek és a lakók jele. Mezőben.
static struct { int16_t x,z; uint8_t shape,color; } signs[56];
static int sign_count,sign_gates; // Az elsők az átjárók

static void add_sign(int x,int z,int shape,int color)
{
    if(sign_count<(int)(sizeof(signs)/sizeof(signs[0]))) {
        signs[sign_count].x=x;
        signs[sign_count].z=z;
        signs[sign_count].shape=shape;
        signs[sign_count++].color=color;
    }
}

static void find_signs(int at_x,int at_z)
{
    enum { NEAR=16 }; // A korong 13 mező, a többi a következő nézésig kell
    const HostPacket *v=net_party();
    int color;
    See kind;
    sign_count=0;
    for(int i=0;i<gate_count;i++)
    {
        if(abs(gates[i].x-at_x)>NEAR || abs(gates[i].z-at_z)>NEAR) continue;
        int icon=chart_gate_icon(i,&color,&kind);
        if(chart_sees(kind)) add_sign(gates[i].x,gates[i].z,icon,color);
    }
    sign_gates=sign_count;
    // A dungeonben a bejárt termek bossai és ládái.
    int hall=delve_hall(at_x,at_z);
    const DelveRoom *room;
    for(int i=0;hall>=0 && v->live.delve.hall==hall+1 && (room=delve_room(hall,i));i++)
    {
        int x,z;
        if(!(v->live.delve.seen>>i&1)) continue;
        delve_center(hall,i,&x,&z);
        int fx,fz;
        if(room->kind==DELVE_MAIN && delve_fairy(hall,&fx,&fz)) add_sign(fx,fz,MARK_DOOR,MINT);
        if(room->kind==DELVE_MINI || room->kind==DELVE_MAIN) add_sign(x,z,MARK_SKULL,v->live.delve.done>>i&1?MUTE:ROSE);
        delve_chest(hall,i,&x,&z);
        if(delve_has_chest(room) && !(v->live.delve.looted>>i&1)) add_sign(x,z,MARK_CHEST,GOLD);
    }
    for(int i=0;i<rest_count() && chart_sees(SEE_GATE);i++)
    {
        const Rest *r=rest_at(i);
        if(r->town<0 || abs(r->x-at_x)>NEAR || abs(r->z-at_z)>NEAR) continue;
        add_sign(r->x,r->z,MARK_BIRD,MINT);
    }
    // A saját mesterségem lelőhelyei a térképen.
    BAKED_NEAR(i,baked()->node_first,at_x,at_z,NEAR)
    {
        const Node *n=node_at(i);
        if(!chart_sees(SEE_EVENT) || abs(n->x-at_x)>NEAR || abs(n->z-at_z)>NEAR || craft_node_taken(&v->craft,i)) continue;
        int kin=v->rewards[net_local_slot()].breed;
        // A vakond kiszagolja, a Nagyfülű hallja a zárját.
        bool chest=n->group==GROUP_CHEST && (kin==BREED_EARED || knack_mine&KNACK_BIT(KNACK_NOSE) || (stable_mine.pet==PET_MOLE && !pal_rest(v->live.pals[net_local_slot()])));
        if(!chest && !badge_master(trades_badge(&trades_mine, &craft_mine), n->group) && !(kin==BREED_HORNED && n->group==GROUP_HERB)) continue;
        add_sign(n->x,n->z,PIN_NODE,chest?UI_RED:BLUE);
    }
    for(int i=0;i<town_count;i++)
    {
        if(abs(npcs[i].x-at_x)>NEAR || abs(npcs[i].z-at_z)>NEAR) continue;
        int icon=chart_npc_icon(i,&color,&kind);
        if(icon>=0 && chart_sees(kind)) add_sign(npcs[i].x,npcs[i].z,icon,color);
    }
}

static void draw_signs(int from,int to)
{
    int x,z;
    for(int i=from;i<to;i++)
    {
        cell_point(signs[i].x,signs[i].z,&x,&z);
        map_pin(signs[i].shape,signs[i].color,x,z);
    }
}

// Közel ugyanazt a vonalat mutatja, amit a földön az arany nyom, onnantól a nagytérkép útját.
static int blend_trail(int traced)
{
    const TrailPoint *p;
    int near=trail_points(&p),from=0,best=INT32_MAX;
    if(!near || traced<2) return traced;
    int end_x=p[near-1].x>>12,end_z=p[near-1].z>>12;
    for(int i=0;i<traced && !trail[i].jump;i++)
    {
        int far=abs(trail[i].x-end_x)+abs(trail[i].z-end_z);
        if(far<=best) { best=far; from=i+1; }
    }
    int more=traced-from;
    if(near+more>200) more=200-near;
    memmove(trail+near,trail+from,more*sizeof(*trail));
    for(int i=0;i<near;i++) trail[i]=(RoutePoint){p[i].x>>12,p[i].z>>12,false};
    return near+more;
}

static void draw_route(const Hero heroes[],int local,bool fresh)
{
    static struct { bool on,hunting; int x,z,traced; } goal;
    int at_x=heroes[local].x>>12,at_z=heroes[local].z>>12,x,z;
    if(fresh)
    {
        const HostPacket *v=net_party();
        const Quest *q=journal_at(&journal_mine,followed());
        // Ha már csak a tetemet kell átkutatni, oda vezet, nem egy újabb élőhöz.
        QuestBody body;
        bool hunt=q && (q->kind==Q_KILL || q->kind==Q_DROP || q->kind==Q_SKIN) && !journal_ready(&journal_mine,tracked)
                  && !(quests_body(&body) && body.slot==tracked) && !chart_marked();
        goal.hunting=false;
        goal.on=chart_goal(local,followed(),&goal.x,&goal.z);
        if(goal.on)
        {
            bool led=!indoor(at_z) && trail_leads(goal.x,goal.z);
            waypoint(at_x,at_z,&goal.x,&goal.z);
            for(int i=0;i<MOB_COUNT && hunt;i++) {
                const ArenaMob *m=&v->mobs[i];
                if(m->hp && quest_wants(q,m->kind,quests_hall(at_x,at_z))
                   && fx_length(m->x-(heroes[local].x>>8),m->y-(heroes[local].z>>8))<256) {
                    goal.x=m->x/16;
                    goal.z=m->y/16;
                    goal.hunting=true;
                    break;
                }
            }
            // A járható út pöttyei a korong széléig. Szörny felé és út híján egyenesen.
            // Az út mezőnként változik, nem képkockánként: addig a régi pontok is jók.
            static int from[4],age;
            static const Passage *gate;
            if(goal.hunting) goal.traced=0;
            else if(!goal.traced || from[0]!=at_x || from[1]!=at_z || from[2]!=goal.x || from[3]!=goal.z || ++age>=10)
            {
                goal.traced=route_trace(at_x,at_z,trail,200);
                from[0]=at_x; from[1]=at_z; from[2]=goal.x; from[3]=goal.z;
                age=0;
                gate=goal.traced?route_gate():NULL;
                if(led) goal.traced=blend_trail(goal.traced);
            }
            if(!goal.hunting && gate) { goal.x=gate->x; goal.z=gate->z; } // Amerre a pöttyök visznek
        }
    }
    if(!goal.on) return;
    cell_point(goal.x,goal.z,&x,&z);
    int last_x=0,last_z=0,skip=8; // A pontok ritkák: köztük is pöttyök kellenek
    for(int i=0;i<goal.traced;i++)
    {
        int a,b;
        cell_point(trail[i].x,trail[i].z,&a,&b);
        if(!i && goal.traced>1 && fx_length(a,b)<20) continue; // A saját mezőm közepe, akár mögöttem
        if(trail[i].jump) { x=last_x; z=last_z; break; }
        int from_x=last_x,from_z=last_z,far=fx_length(a-last_x,b-last_z);
        bool over=false;
        while(skip<=far && !over)
        {
            int c=from_x+(a-from_x)*skip/far,e=from_z+(b-from_z)*skip/far;
            over=c*c+e*e>45*45;
            if(over) break;
            map_pin(PIN_STEP,UI_WHITE,c,e); // Fehér, hogy a lakók sárga jeleitől elüssön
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
    int length=goal.traced?0:fx_length(x,z);
    for(int step=10;step<length-3;step+=5)
        map_pin(PIN_DOT,GOLD,x*step/length,z*step/length);
    map_pin(PIN_DOT,GOLD,x,z);
}

// A korongon átlátszik a térkép rétege. Célzáskor a hatótáv köre, azon kívül sötétebb.
static void draw_lens(int range)
{
    for (int y = -MAP_RADIUS; y <= MAP_RADIUS; y++)
    {
        int half = fx_sqrt_int(MAP_RADIUS * MAP_RADIUS - y * y);
        uint8_t *to = ui_row(MAP_Y + y) + MAP_X;
        memset(to - half, 0, half * 2 + 1);
        for (int x = -half; x <= half && range; x++)
        {
            int d = x * x + y * y;
            if (d > (range - 1) * (range - 1) && (d <= (range + 1) * (range + 1) || (x + y) & 1))
                to[x] = d <= (range + 1) * (range + 1) ? UI_WHITE : UI_INK;
        }
    }
}

// A jelek minden képkockában a helyükre kerülnek, de hogy mi van a közelben, azt elég
// ritkábban megnézni.
static void draw_map(const Hero heroes[], int count, int local, bool all)
{
    static int news,goal;
    int at_x=heroes[local].x>>12,at_z=heroes[local].z>>12;
    int x,z;
    const SkillDef *s = aiming >= 0 ? content_skill(heroes[local].skills.id[aiming]) : NULL;
    int range = s ? s->range / 4 : 0;
    if (all || range != drawn_range) draw_lens(range);
    drawn_range = range;
    if(all || --news<=0) { find_signs(at_x,at_z); news=MAP_NEWS; }

    minimap_show();
    map_pins_begin();
    draw_signs(0,sign_gates); // Az átjárók alul, a többi a szörnyek fölött
    for (int i = 0; i < count; i++)
    {
        if (i == local || !net_party()->players[i].id || !chart_sees(SEE_MATE))
            continue;
        // Másik szobában vagy világban álló társ iránya nem mondana semmit. Kintről
        // nézve a bent lévő a háza ajtajánál látszik.
        int32_t mate_x=heroes[i].x,mate_z=heroes[i].z;
        if(indoor(mate_z>>12) && !indoor(at_z))
        {
            const Passage *door=&gates[inner_gate(mate_x>>12,mate_z>>12)];
            mate_x=door->x*FX_ONE+FX_ONE/2;
            mate_z=door->z*FX_ONE+FX_ONE/2;
        }
        Area here=area_at(at_x,at_z),there=area_at(mate_x>>12,mate_z>>12);
        if(here.x!=there.x || here.z!=there.z) continue;
        int dx,dy;
        minimap_point(mate_x,mate_z,&dx,&dy);
        int distance=fx_length(dx,dy);
        if (distance > MAP_RADIUS - 4)
        {
            // Messzi társ: a korong szélén mutatja az irányt.
            dx = dx * (MAP_RADIUS - 4) / distance;
            dy = dy * (MAP_RADIUS - 4) / distance;
        }
        ui_color(UI_FREE + i, look_color(&heroes[i].look, LOOK_SKIN));
        map_pin(PIN_DOT, UI_FREE + i, dx, dy);
    }
    const HostPacket *v=net_party();
    for(int i=0;i<MOB_COUNT;i++)
    {
        if(!v->mobs[i].hp) continue;
        minimap_point(v->mobs[i].x*256,v->mobs[i].y*256,&x,&z);
        bool rare=mob_rare(v->mobs[i].kind);
        if(rare)
        {
            // A ritka szörny ezüst pontja a korong széléről is hívogat.
            int far=fx_length(x,z);
            if(far>MAP_RADIUS-5) {
                x=x*(MAP_RADIUS-5)/far;
                z=z*(MAP_RADIUS-5)/far;
            }
        }
        if(i==v->players[local].lock-1) map_pin(PIN_LOCK,UI_WHITE,x,z);
        if(rare) map_pin(PIN_SPOT,UI_WHITE,x,z);
        else map_pin(PIN_DOT,mafia_peace(&v->live.mafia,i)?PLUM:v->mobs[i].state&MOB_ANGRY || i==BOSS?ROSE:UI_GOLD,x,z);
    }
    for(int i=0;i<ROVER_SLOTS;i++)
    {
        int32_t rx,rz;
        bool down;
        if(!rovers_door_spot(i,&rx,&rz,&down) || fx_beyond(rx-at_x*FX_ONE,rz-at_z*FX_ONE,FX(30))) continue;
        if(down && net_party()->sequence>>5&1) continue; // Aki elterült, annak villog a pontja
        minimap_point(rx,rz,&x,&z);
        map_pin(PIN_DOT,BLUE,x,z);
    }
    // Az élő világ eseménye. Ha kilóg, a korong szélén mutatja az irányt.
    const HappenView *happen=&v->live.happen;
    if(happen->kind && happen->state<HAPPEN_WON && chart_sees(SEE_EVENT))
    {
        Area here=area_at(at_x,at_z),there=area_at(happen->x/16,happen->y/16);
        minimap_point(happen->x*256,happen->y*256,&x,&z);
        int d=fx_length(x,z);
        if(d>MAP_RADIUS-4) { x=x*(MAP_RADIUS-4)/d; z=z*(MAP_RADIUS-4)/d; }
        if((here.x==there.x && here.z==there.z) || v->rewards[local].breed==BREED_EARED) map_pin(PIN_DOT,PLUM,x,z);
    }
    draw_signs(sign_gates,sign_count);
    if(all || --goal<0) goal=MAP_GOAL-1;
    draw_route(heroes,local,goal==MAP_GOAL-1);
    // Észak a korong szélén vándorol.
    minimap_point(heroes[local].x,heroes[local].z-FX(10.5),&x,&z);
    map_pin(PIN_NORTH,ROSE,x,z);
    map_pins_show(16384+heroes[local].yaw-minimap_yaw());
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
    for (int i = 0; i < PREF_PLACES; i++)
    {
        int what = prefs_place(i);
        if (what == PUT_EMPTY) continue;
        int x = skill_pos[i][0], y = skill_pos[i][1], height = i < 4 ? SKILL_H : QUICK_H;
        bool skill = what < PUT_POTION;
        bool quick = what == PUT_POTION || what >= PUT_GOOD;
        int good = what >= PUT_GOOD ? what - PUT_GOOD : craft_mine.quick;
        int state;
        if (skill) state = skill_state(hero, what - PUT_SKILL);
        else if (quick)
            state = (good ? craft_have(&craft_mine, GOOD_BASE + good) : hero->potions)
                    + good * 256 + (quick_wait(hero, good) + COMBAT_FPS - 1) / COMBAT_FPS * 65536;
        else state = pal * 4 + !!hero->mount + 2 * !!flock_any();
        if (!all && state == drawn_state[i]) continue;
        drawn_state[i] = state;
        if (skill) draw_skill(hero, what - PUT_SKILL, x, y, height);
        else
        {
            ui_background(SHEET_PLAY,x,y,BUTTON_W,height);
            if (quick) draw_quick(hero,good,x,y+(height-QUICK_H)/2);
            else draw_pet(hero,pal,x,y,what);
        }
    }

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
        int form=prefs_pick(PREF_NUMBERS);
        for(int i=0;i<2 && form<2;i++) // Élet, füst
        {
            int have=i?hero->fighter.mana:hero->fighter.hp,most=stats->value[i?STAT_MANA:STAT_HP];
            if(form) snprintf(status,sizeof(status),"%d%%",most>0?(have*100+most-1)/most:0);
            else snprintf(status,sizeof(status),"%d %s",have,i?"MP":"HP");
            ui_text(i!=prefs_pick(PREF_RING)?189-ui_text_width(status):67,1,status,i?MINT:ROSE,true);
        }
    }
    const char *text = notice_left ? notice : world_place_name(hero->x >> 12, hero->z >> 12);
    bool ready=journal_ready(&journal_mine,followed());
    static char home[64];
    if(!notice_left && ready)
    {
        snprintf(home,sizeof(home),"Leadás: %s",journal_host(&journal_mine,tracked));
        text=home;
    }
    const Passage *gate=hero->aloft || quest_guide_first(hero)?NULL:doors_here(hero->x,hero->z);
    bool danger=false; // Ilyenkor az A üt, belépni érintéssel lehet
    for(int i=0;i<MOB_COUNT && gate;i++)
    {
        const ArenaMob *m=&net_party()->mobs[i];
        danger|=m->hp && fx_length(m->x*256-hero->x,m->y*256-hero->z)<FX(6);
    }
    const Npc *npc=quest_guide_talk(hero);
    const char *hint,*shared=NULL; // Amit a társam már elvállalt, az egy érintés
    static char line[64];
    const HostPacket *party=net_party();
    const char *others=hall_elsewhere(party,hero->x>>12,hero->z>>12);
    bool inside=dungeon(habitat(hero->x>>12,hero->z>>12)) && !others;
    const char *task=inside?hall_goal_text(&party->hall):NULL;
    if(!notice_left) {
        int best=150*150;
        const ArenaMob *near=NULL;
        for(int i=0;i<MOB_COUNT;i++) {
            const ArenaMob *m=&party->mobs[i];
            int x=m->x-(hero->x>>8),z=m->y-(hero->z>>8);
            if(m->hp && x>-150 && x<150 && z>-150 && z<150 && x*x+z*z<best) { best=x*x+z*z; near=m; }
        }
        const char *trial=inside?trial_text(&party->trial,local):NULL;
        const char *trick=inside?trick_text(&party->live.trick,local):NULL;
        bool urgent=party->trial.captive || party->trial.cast;
        if(others) text=others;
        else if(trial && (urgent || (!party->mobs[0].warning && !trick))) text=trial;
        else if(inside && party->mobs[0].warning && party->hall.blow) text=hall_blow_text(party->hall.blow);
        else if(trick) text=trick;
        else if(inside && party->hall.shield) text="Védik! Előbb a segítőit";
        else if(task && party->hall.done<party->hall.need) text=task;
        else if(tavern_hint(hero)) text=tavern_hint(hero);
        else if(casino_hint(hero)) text=casino_hint(hero);
        else if(wayhouse_hint(hero)) text=wayhouse_hint(hero);
        else if(den_hint(hero)) text=den_hint(hero);
        else if(flock_hint(hero,party)) text=flock_hint(hero,party);
        else if(mafia_ui_hint(hero,party)) text=mafia_ui_hint(hero,party);
        else if(happen_hint(hero,party)) text=happen_hint(hero,party);
        else if(delve_hint(hero,party)) text=delve_hint(hero,party);
        else if(near && !ready) {
            snprintf(line,sizeof(line),"%s%s%s %d",lord_kind(near->kind)?"Boss: ":"",mob_elite(near)?"Vén ":"",
                     ui_name(content_mob(near->kind)->name),mob_level(near));
            text=line;
        }
        else if(rovers_door_hint(hero)) text=rovers_door_hint(hero);
        else if(inside && delve_ui_status(party)) text=delve_ui_status(party);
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
    else if(gate)
    {
        snprintf(line,sizeof(line),"%s: %s",danger?"Bökj ide":"A",indoor(gate->z)?"Kilépés":gate->label);
        text=line;
    }
    else if(npc)
    {
        snprintf(line,sizeof(line),"A: %s  %s",npc->name,town_role(npc));
        if(ui_text_width(line)>RIBBON_W) snprintf(line,sizeof(line),"A: %s",npc->name);
        text=line;
    }
    else if((hint=quest_work_hint(hero)) && !notice_left) text=hint;
    else if((hint=quests_hint(hero)) && !notice_left) text=hint;
    else if((hint=quests_share_hint()) && !notice_left) text=shared=hint;
    else if(((hint=drops_hint()) || (hint=craft_work_hint(hero))) && !notice_left) text=hint;
    if (craft_gather.node>=0)
    {
        draw_gather();
        text = "";
    }
    else if (ribbon_moves(text) || all)
    {
        draw_ribbon(text, (notice_left && text==notice) || aiming>=0 || text==signal_text);
        if(sing_offered() || shared || (!strcmp(text,CRAFT_BENCH_HINT) && bench_here(hero)) || lug_hint(net_party(),local)) ui_outline(58,135,140,20,GOLD);
        // Átjárónál a szalag gomb: aranykeret jelzi, hogy meg lehet érinteni.
        if(gate && text==line) ui_outline(58,135,140,20,GOLD);
    }
    snprintf(drawn_text,sizeof(drawn_text),"%s",text);

    // A forgatás a videochip dolga, ezért minden képkockában mehet.
    minimap_look(hero->x, hero->z, view_yaw, chart_plan_here(hero->x >> 12, hero->z >> 12));
    minimap_step();
    draw_map(heroes, count, local, all);
}

static void draw_tree(const NetReward *r)
{
    tree_panel_draw(r, sure);
}

static int my_class(void) { return net_party()->rewards[net_local_slot()].progress.class_id; }
static int my_level(void) { return net_party()->rewards[net_local_slot()].progress.level; }

// A kaszt történetének soron lévő része a Naplóban: így azt is tudni, hol folytatódik.
static void calling_state(const Quest *q,char *out,int size)
{
    if(journal_slot(&journal_mine,q->id)>=0) snprintf(out,size,"nálad");
    else if(my_level()>=q->level) snprintf(out,size,"új");
    else snprintf(out,size,"%d. szint",q->level);
}

static void draw_calling_row(int y)
{
    const Quest *q=quest_def(journal_calling(&journal_mine,my_class()));
    char buf[32];
    card(5,y,246,BOOK_ROW-1,INK);
    label(12,y+3,MUTE,"Kaszt");
    label(68,y+3,q?PAPER:MUTE,q?q->title:"Kitanultad");
    if(!q) return;
    calling_state(q,buf,sizeof(buf));
    label(247-ui_text_width(buf),y+3,MINT,buf);
}

static void draw_calling(void)
{
    const Quest *q=quest_def(journal_calling(&journal_mine,my_class()));
    char buf[96];
    card(4,25,248,91,INK);
    if(q)
    {
        int slot=journal_slot(&journal_mine,q->id);
        label(12,31,GOLD,q->title);
        snprintf(buf,sizeof(buf),"%d / %d",(q->id-QUEST_CLASSES)%CLASS_STEPS+1,CLASS_STEPS);
        label(244-ui_text_width(buf),31,MUTE,buf);
        label(12,46,MUTE,q->story);
        label(12,60,MINT,q->goal);
        if(my_level()<q->level) snprintf(buf,sizeof(buf),"%d. szinttől vehető fel",q->level);
        else snprintf(buf,sizeof(buf),slot<0?"Itt veheted fel: %s":"Ő vár vissza: %s",slot<0?q->giver:q->taker);
        label(12,80,PAPER,buf);
        label(12,95,GOLD,q->prize==PRIZE_GIFT?"A jutalma a kasztod saját tárgya":"Csak a te kasztodé");
    }
    else label(12,43,MINT,"Kitanultad a kasztodat. Senki nem hitte volna.");
    card(7,119,72,31,SLATE);
    label(21,131,PAPER,"Vissza");
    card(85,119,164,31,GOLD);
    ui_text_center(167,129,"Mutasd a térképen",NIGHT,false);
}

static void show_calling(void)
{
    const Quest *q=quest_def(journal_calling(&journal_mine,my_class()));
    const Npc *npc=q?town_find(journal_slot(&journal_mine,q->id)<0?q->giver:q->taker):NULL;
    if(npc) chart_mark(npc->x,npc->z);
}

// A vidékek lapja: hírnév, készültség, napi küldetés és a megszerzett címek.
static void draw_lands_row(int y)
{
    const char *title=renown_owned(renown_mine.title)?renown_title(renown_mine.title):NULL;
    char buf[32];
    card(5,y,246,BOOK_ROW-1,INK);
    label(12,y+3,MUTE,"Vidékek");
    label(68,y+3,title?GOLD:PAPER,title?title:"Hírnév, napi küldetések, címek");
    snprintf(buf,sizeof(buf),"%d/%d",renown_whole(),REALMS);
    label(247-ui_text_width(buf),y+3,MINT,buf);
}

static void draw_lands(void)
{
    char buf[48];
    for(int i=0;i<LAND_LINES;i++)
    {
        int land=land_page*LAND_LINES+i,y=24+i*15,rank=renown_rank(land);
        if(land>=REALMS) break;
        bool worn=renown_mine.title==land+1,whole=renown_percent(land)==100;
        card(5,y,246,14,worn && whole?DEEP:INK);
        label(11,y+3,whole?GOLD:PAPER,region_title(land));
        if(renown_next(land)) snprintf(buf,sizeof(buf),"%s %d/%d",renown_rank_name(rank),renown_points(land),renown_next(land));
        else snprintf(buf,sizeof(buf),"%s",renown_rank_name(rank));
        label(104,y+3,rank>=RANK_PAL?MINT:MUTE,buf);
        if(renown_today(land)) label(187,y+3,GOLD,"!");
        if(whole) snprintf(buf,sizeof(buf),worn?"viselem":"cím");
        else snprintf(buf,sizeof(buf),"%d%%",renown_percent(land));
        label(247-ui_text_width(buf),y+3,whole?GOLD:MUTE,buf);
    }
    card(7,119,72,31,SLATE);
    ui_text_center(43,129,"Vissza",PAPER,false);
    if(renown_owned(TITLE_WORLD))
    {
        card(85,119,78,31,renown_mine.title==TITLE_WORLD?DEEP:SLATE);
        ui_text_center(124,129,"Világcím",GOLD,false);
    }
    card(169,119,80,31,GOLD);
    snprintf(buf,sizeof(buf),"Tovább %d/%d",land_page+1,LAND_PAGES);
    ui_text_center(209,129,buf,NIGHT,false);
}

// Hol van a vidéken tennivaló: előbb a napi, aztán ami még hátravan.
static bool show_land(int land)
{
    const Quest *q=quest_def(renown_today(land));
    for(int i=0;i<quest_count && !q;i++)
        if(quest_region(quest_at(i)->id)==land && journal_offered(&journal_mine,quest_at(i)->id,LEVEL_MAX)) q=quest_at(i);
    const Npc *npc=q?town_find(q->giver):NULL;
    if(!npc) return false;
    chart_mark(npc->x,npc->z);
    static char text[64];
    snprintf(text,sizeof(text),"Bejelölve: %s",npc->name);
    panel_notice(text);
    return true;
}

// Igaz, ha megjelölt valamit a térképen, és a lap bezárható.
static bool land_touch(int x,int y)
{
    int land=land_page*LAND_LINES+(y-24)/15;
    if(y>=117 && x<82) detail=-1;
    else if(y>=117 && x>=166) land_page=(land_page+1)%LAND_PAGES;
    else if(y>=117 && renown_owned(TITLE_WORLD)) renown_mine.title=renown_mine.title==TITLE_WORLD?0:TITLE_WORLD;
    else if(y>=24 && y<24+LAND_LINES*15 && land<REALMS)
    {
        if(x<195) return show_land(land);
        if(renown_owned(land+1)) renown_mine.title=renown_mine.title==land+1?0:land+1;
    }
    return false;
}

// A mesterség küldetése a Naplóban: az utolsó sor és a lapja.
static void draw_jobs_row(int y)
{
    const Job *j=errand_mine.theme?&errand_mine.job:&ties_mine.job;
    char buf[64];
    job_text(j,buf,sizeof(buf));
    card(5,y,246,BOOK_ROW-1,INK);
    label(12,y+3,MUTE,"Munkáim");
    label(68,y+3,j->type?PAPER:MUTE,j->type?buf:"Kérj a fogadóban vagy a maffiától");
}

static void draw_fates_row(int y)
{
    char buf[64];
    fates_ui_row(buf,sizeof(buf));
    card(5,y,246,BOOK_ROW-1,INK);
    label(12,y+3,MUTE,"Döntéseim");
    label(68,y+3,PAPER,buf);
}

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

// Szóhatárnál levágja, ami nem fér ki.
static void cut(char *text,int room)
{
    if(ui_text_width(text)<=room) return;
    while(ui_text_width(text)>room-6 && strrchr(text,' ')) *strrchr(text,' ')=0;
    strcat(text,"..");
}

static void draw_quest_row(int slot,int y)
{
    const Quest *q=journal_at(&journal_mine,slot);
    const LogEntry *e=&journal_mine.log[slot];
    bool ready=journal_ready(&journal_mine,slot),failed=e->state&LOG_FAILED;
    int far=agenda_at(slot)->far;
    char buf[64];
    if(!q) return;
    card(5,y,WAY_X-6,BOOK_ROW-1,tracked==slot?DEEP:INK);
    snprintf(buf,sizeof(buf),"%d.",q->level);
    label(25-ui_text_width(buf),y+3,q->level>my_level()+2?ROSE:MUTE,buf);
    if(failed) snprintf(buf,sizeof(buf),"lejárt");
    else if(ready && q->kind!=Q_RUSH) snprintf(buf,sizeof(buf),"kész");
    else if(q->kind==Q_RUSH) snprintf(buf,sizeof(buf),"%d:%02d",e->left/60,e->left%60);
    else snprintf(buf,sizeof(buf),"%d/%d",e->count,q->count);
    int right=WAY_X-5-ui_text_width(buf);
    label(right,y+3,failed?ROSE:ready?GOLD:MUTE,buf);
    snprintf(buf,sizeof(buf),"%s",q->title);
    cut(buf,right-34);
    label(29,y+3,tracked==slot?MINT:ready?GOLD:e->state&LOG_DAILY?PLUM:PAPER,buf);
    if(far==AGENDA_ANYWHERE) snprintf(buf,sizeof(buf),"bárhol");
    else if(far<4) snprintf(buf,sizeof(buf),"itt");
    else snprintf(buf,sizeof(buf),"%d m",far<60?far:(far+5)/10*10);
    card(WAY_X,y,251-WAY_X,BOOK_ROW-1,tracked==slot?DEEP:SLATE);
    ui_text_center((WAY_X+251)/2,y+3,buf,tracked==slot?MINT:PAPER,false);
}

static void draw_quest(const Hero *hero,int local)
{
    const Quest *q=journal_at(&journal_mine,detail);
    const PlayerPacket *me=&net_party()->players[local];
    char buf[96];
    if(!q) { detail=-1; changed=true; return; }
    const LogEntry *e=&journal_mine.log[detail];
    bool ready=journal_ready(&journal_mine,detail);
    card(4,25,248,91,INK);
    label(12,31,GOLD,q->title);
    snprintf(buf,sizeof(buf),"%s %d.%s",region_title(quest_region(q->id)),q->level,q->group?" csapat":"");
    label(244-ui_text_width(buf),31,MUTE,buf);
    label(12,45,MUTE,q->story);
    label(12,58,e->state&LOG_FAILED||ready?MUTE:MINT,q->goal);
    // Ugyanaz a mondat, mint a felső képernyőn: mi a dolgom most.
    char now[96],way[64];
    quest_guide_text(hero,detail,now,sizeof(now),way,sizeof(way));
    cut(now,232);
    label(12,72,e->state&LOG_FAILED?ROSE:ready?GOLD:PAPER,now);
    quests_reward(q,buf,sizeof(buf));
    label(12,87,GOLD,buf);
    int part,whole;
    journal_part(q->id,&part,&whole);
    snprintf(now,sizeof(now),"%d/%d. rész",part,whole);
    if(whole>1 && ui_text_width(buf)+ui_text_width(now)<224) label(244-ui_text_width(now),87,MUTE,now);
    int x=me->x/16,z=me->y/16,a,b;
    if(town_goal(detail,x,z,&a,&b))
    {
        const char *step=waypoint(x,z,&a,&b);
        int dx=a-x,dz=b-z,d=fx_sqrt_int(dx*dx+dz*dz);
        if(d<=2) snprintf(buf,sizeof(buf),"%s  -  Itt vagy",step);
        else snprintf(buf,sizeof(buf),"%s   %s%s   %d mező",step,dz<-1?"É":dz>1?"D":"",dx<-1?"Ny":dx>1?"K":"",d);
        label(12,101,MINT,buf);
    }
    card(7,119,72,31,SLATE);
    ui_text_center(43,129,"Vissza",PAPER,false);
    card(85,119,78,31,SLATE);
    ui_text_center(124,129,sure?"Biztos?":"Eldobom",sure?ROSE:MUTE,false);
    card(169,119,80,31,GOLD);
    ui_text_center(209,129,"Követem",NIGHT,false);
}

static void book(const Hero *hero,int local)
{
    const HostPacket *v=net_party();
    const NetReward *r=&v->rewards[local];
    static const char *heads[]={"Táska","Képességek","Küldetésnapló","Csapat","Menü"};
    char buf[64];
    wood(0,156);
    if(active_tab==TAB_SKILLS || gifting)
    {
        // Két gomb vált a képességfa és a mesterség közt.
        if(craft_panel_whole()) { craft_panel_draw(hero); return; }
        if(gifting)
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
    else if(active_tab==TAB_QUESTS)
    {
        snprintf(buf,sizeof(buf),"Küldetésnapló  %d / %d",journal_used(&journal_mine),LOG_ROOM);
        label(10,10,GOLD,buf);
    }
    else label(10,10,GOLD,heads[active_tab]);
    if(active_tab!=TAB_SKILLS && active_tab!=TAB_MENU) label(175,10,MUTE,"START  vissza");
    if(active_tab==TAB_QUESTS)
    {
        if(detail<0)
        {
            book_count=agenda_order(book_order);
            if(book_page>=book_pages()) book_page=0;
            if(agenda_ready())
            {
                snprintf(buf,sizeof(buf),"%d leadható",agenda_ready());
                label(121,10,PAPER,buf);
            }
            for(int i=0;i<BOOK_LINES;i++)
            {
                int row=book_row(book_page*BOOK_LINES+i),y=26+BOOK_ROW*i;
                if(row==ROW_CALLING) draw_calling_row(y);
                else if(row==ROW_LANDS) draw_lands_row(y);
                else if(row==ROW_JOBS) draw_jobs_row(y);
                else if(row==ROW_FATES) draw_fates_row(y);
                else if(row==ROW_DUTY) draw_duty_row(y);
                else if(row>=0) draw_quest_row(row,y);
            }
            if(book_pages()>1)
            {
                card(5,26+BOOK_ROW*BOOK_LINES,246,BOOK_ROW-1,SLATE);
                snprintf(buf,sizeof(buf),"Tovább   %d / %d",book_page+1,book_pages());
                ui_text_center(128,29+BOOK_ROW*BOOK_LINES,buf,PAPER,false);
            }
        }
        else if(detail==ROW_CALLING) draw_calling();
        else if(detail==ROW_LANDS) draw_lands();
        else if(detail==ROW_DUTY) draw_duty();
        else draw_quest(hero,local);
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
            ui_fill(130,1,122,21,craft_panel_page()==PAGE_ARTS?DEEP:SLATE);
            ui_outline(130,1,122,21,UI_INK);
            if(tree_free(&trades_mine,&craft_mine)) craft_star(133,4);
            label(248-ui_text_width(name),3,GOLD,name);
            snprintf(buf,sizeof(buf),"%d / %d",craft_mine.skill,craft_skill_cap(&craft_mine));
            label(248-ui_text_width(buf),12,craft_rank_price(&craft_mine)?ROSE:MINT,buf);
        }
        craft_panel_draw(hero);
    }
    if(active_tab==TAB_SKILLS && notice_left)
    {
        card(2,2,252,21,INK); // A fejléc fölé, hogy ne írjanak egymásra
        label(10,8,ROSE,notice);
    }
    if(active_tab==TAB_PARTY)
    {
        for(int i=0;i<NET_MAX_PLAYERS;i++)
        {
            int y=26+i*MATE_ROW;
            const NetReward *other=&v->rewards[i];
            // Keret nélküli kártya: két sor írás épp belefér
            ui_fill(7,y,242,MATE_ROW-1,UI_INK);
            ui_fill(8,y+1,240,MATE_ROW-3,i==local?DEEP:INK);
            if(!v->players[i].id) { label(15,y+6,MUTE,"Szabad hely"); continue; }
            char name[NAME_TEXT];
            name_text(v->players[i].name,name);
            label(15,y+2,PAPER,name);
            int after=21+ui_text_width(name);
            snprintf(buf,sizeof(buf),"%s %d.",class_name(other->progress.class_id),other->progress.level);
            label(after,y+2,MINT,buf);
            after+=6+ui_text_width(buf);
            int craft=i==local?trades_badge(&trades_mine,&craft_mine):v->players[i].craft;
            if(badge_prof(craft)) {
                // A hosszú név mellé csak a mesterség fér ki.
                const char *title=craft_title(badge_prof(craft),badge_rank(craft));
                if(after+ui_text_width(title)>246) title=craft_prof_name(badge_prof(craft));
                if(after+ui_text_width(title)<=246) label(after,y+2,GOLD,title);
            }
            if(!other->hp) snprintf(buf,sizeof(buf),"Elterült! Felsegítés: %d%%",other->lift*100/LIFT_FRAMES);
            else snprintf(buf,sizeof(buf),"HP %d/%d    MP %d/%d",other->hp,other->max_hp,other->mana,other->max_mana);
            label(15,y+12,other->hp?MINT:ROSE,buf);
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
        card(128,121,53,31,GOLD);
        ui_text_center(154,131,"Haza",NIGHT,false);
        card(184,121,65,31,emote_dancing()?DEEP:SLATE);
        ui_text_center(216,131,"Bulijel",emote_dancing()?MINT:PAPER,false);
    }
    if(active_tab==TAB_MENU)
    {
        if (detail>=0) { settings_draw(); return; }
        card(44,4,96,18,GOLD);
        ui_text_center(92,8,"Guide, Szörnykönyv",NIGHT,false);
        card(142,4,56,18,GOLD);
        ui_text_center(170,8,"Térképek",NIGHT,false);
        card(200,4,52,18,GOLD);
        ui_text_center(226,8,"Petek",NIGHT,false);
        card(4,25,248,126,INK);
        label(12,29,PAPER,"A   Ütés, beszéd. Tartsd, villanáskor engedd el!");
        label(12,41,PAPER,"Y   Gurulás   B   Ugrás   L / R   Kamera");
        label(12,53,PAPER,"X   Röviden: célváltás. Hosszan: elenged");
        label(12,65,PAPER,"SELECT   Világtérkép     L + SELECT   Napszak");
        label(12,79,BLUE,"Nyereg: röviden fel és le, hosszan a hátasok");
        label(12,91,BLUE,"Repülő hátas: B emelkedik, Y ereszkedik");
        card(8,102,240,23,DEEP);
        ui_text_center(128,108,"Beállítások és térképgombok",MINT,true);
        label(12,129,GOLD,"START: mentés és kilépés");
        label(12,139,save_ready()?MUTE:ROSE,save_ready()?"5 percenként magától is ment":"Nincs SD-kártya: semmi nem marad meg!");
        if(save_ready())
        {
            card(SAVE_BTN_X,SAVE_BTN_Y,SAVE_BTN_W,SAVE_BTN_H,GOLD);
            ui_text_center(SAVE_BTN_X+SAVE_BTN_W/2,SAVE_BTN_Y+5,"Mentés",NIGHT,false);
        }
    }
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
    else if(casino_shown())
    {
        if(all || clock_frames%3==0) casino_draw();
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
    else if(chart_open())
    {
        if(all || (chart_dirty() && clock_frames&1) || clock_frames%10==0) chart_draw(heroes,count,local,followed());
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
