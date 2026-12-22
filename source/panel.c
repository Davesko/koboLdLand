#include "panel.h"
#include "regions.h"
#include "menu_style.h"

#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "bag.h"
#include "npc.h"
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
    if (npc_close()) { changed=true; return true; }
    if (atlas_open) { atlas_open=false; changed=true; return true; }
    if (active_tab<0) return false;
    active_tab=detail=-1;
    bag_shown = false;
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
        detail=-1;
        bag_shown=tab==TAB_BAG;
        if(bag_shown) bag_open();
        changed=true;
    }
    return PANEL_NONE;
}

PanelAction panel_touch(Hero *hero, int x, int y, int *index)
{
    if (y >= TAB_Y)
    {
        npc_close();
        return touch_tab(fx_clamp((x - 3) / 50, 0, TAB_COUNT - 1));
    }
    if (npc_talking())
    {
        *index = npc_touch(x, y);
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
            if(y>=121 && x>=128) { panel_close(); return PANEL_HOME; }
            if(y>=26 && row<NET_MAX_PLAYERS && row!=net_local_slot() && net_party()->players[row].id)
            {
                *index=row;
                panel_close();
                return PANEL_JOIN;
            }
        }
        else panel_close();
        changed=true;
        return PANEL_NONE;
    }
    bool left = x < 3 + BUTTON_W;
    if (!left && x < 199)
    {
        if(y>=132 && near_gate(hero->x>>12,hero->z>>12)) return PANEL_PASSAGE;
        const Npc *npc=npc_near(hero->x>>12,hero->z>>12);
        if(y>=132 && npc) { npc_open(npc); changed=true; return PANEL_NONE; }
        if(y>=132) touch_tab(TAB_QUESTS);
        else { atlas_open=true; changed=true; }
        return PANEL_NONE;
    }
    if (y >= QUICK_Y)
    {
        if (left)
            return PANEL_POTION;
        return PANEL_PET;
    }
    *index = (y >= 56 ? 2 : 0) + !left;
    return PANEL_SKILL;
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

static void draw_skill(const Hero *hero, int slot)
{
    const SkillDef *skill = content_skill(hero->skills.id[slot]);
    int x = skill_pos[slot][0], y = skill_pos[slot][1];
    ui_background(SHEET_PLAY,x,y,BUTTON_W,SKILL_H);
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
    ui_background(SHEET_PLAY,3,QUICK_Y,BUTTON_W,QUICK_H);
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
        if(v->mobs[i].hp && x*x+z*z<47*47) draw_dot(x,z,ROSE);
    }
    const Journal *journal=&v->rewards[local].journal;
    for(int i=0;i<npc_count;i++)
    {
        int x=npcs[i].x*4+2-px,z=npcs[i].z*4+2-pz;
        if(npcs[i].shape!=LOOK_NONE && x*x+z*z<47*47)
            draw_dot(x,z,npcs[i].line>=0 && !journal_taken(journal,npcs[i].line)?GOLD:MINT);
    }
    const Quest *q=journal_current(journal,tracked);
    int tx,tz;
    if(npc_goal(journal,tracked,&tx,&tz))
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
        ui_background(SHEET_PLAY,121,2,15,15);
        ui_sprite((8 + sky) * 8, SHEET_MARKS, 8, 8, 124, 5, RAMP_GOLD);
    }
    drawn_sky = sky;

    if(all || clock_frames%10==0)
    {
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
    const Npc *npc=npc_near(hero->x>>12,hero->z>>12);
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
    if(signal_text) text=signal_text;
    else if(gate) text=gate->label;
    else if(npc)
    {
        snprintf(line,sizeof(line),"A: %s",npc->name);
        text=line;
    }
    else if(net_state()==NET_LOST) text="Megszakadt a kapcsolat";
    if (all || strcmp(text,drawn_text))
        draw_ribbon(text, notice_left || text==signal_text);
    snprintf(drawn_text,sizeof(drawn_text),"%s",text);

    if (all || clock_frames % MAP_FRAMES == 0)
        draw_map(heroes, count, local);
}

static void book(int local)
{
    const HostPacket *v=net_party();
    const NetReward *r=&v->rewards[local];
    const Journal *j=&r->journal;
    static const char *lines[]={"Főszál","Utak","Vadászat","Csapat","Bársony","Gá"};
    static const char *heads[]={"Táska","Képességek","Küldetésnapló","Csapat","Irányítás"};
    char buf[64];
    wood(0,156);
    label(10,10,GOLD,heads[active_tab]);
    label(175,10,MUTE,"START  vissza");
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
                if(npc_goal(j,detail,&a,&b)) {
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
                        snprintf(buf,sizeof(buf),"Nála: %s",npc_giver(detail)->name);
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
    if(active_tab==TAB_SKILLS)
        for(int i=0;i<4;i++)
        {
            const SkillDef *s=arena_skill(r->progress.class_id,i);
            if(!s) continue;
            int y=27+i*32,k=s->id-1;
            card(6,y,244,30,INK);
            ui_sprite(k%8*32,SHEET_SKILLS+k/8*32,32,32,9,y-1,RAMP_GOLD);
            label(45,y+5,PAPER,ui_name(s->name));
            snprintf(buf,sizeof(buf),"%d MP    %d mp    %d hatótáv",s->mana_pct*r->max_mana/100,s->cooldown/10,s->range?s->range:s->radius);
            label(45,y+16,MINT,buf);
        }
    if(active_tab==TAB_PARTY)
    {
        for(int i=0;i<NET_MAX_PLAYERS;i++)
        {
            int y=26+i*31;
            const NetReward *other=&v->rewards[i];
            card(7,y,242,29,i==local?DEEP:INK);
            if(!v->players[i].id) { label(15,y+9,MUTE,"Szabad hely"); continue; }
            snprintf(buf,sizeof(buf),"%s   %d. szint",class_name(other->progress.class_id),other->progress.level);
            label(15,y+4,PAPER,buf);
            if(!other->hp) snprintf(buf,sizeof(buf),"Elterült! Felsegítés: %d%%",other->lift*100/LIFT_FRAMES);
            else snprintf(buf,sizeof(buf),"HP %d/%d    MP %d/%d",other->hp,other->max_hp,other->mana,other->max_mana);
            label(15,y+16,other->hp?MINT:ROSE,buf);
            const char *who=i==local?"Te":"Hozzá >";
            label(242-ui_text_width(who),y+9,i==local?MUTE:GOLD,who);
        }
        card(7,121,117,31,INK);
        snprintf(buf,sizeof(buf),"Kötelék %d / %d",bond_level(v->bond),BOND_LEVELS);
        label(13,125,GOLD,buf);
        snprintf(buf,sizeof(buf),"Titkok %d / %d",npc_secrets(),npc_secret_count());
        label(13,138,MUTE,buf);
        card(128,121,121,31,GOLD);
        ui_text_center(188,131,"Haza Alsókortyba",NIGHT,false);
    }
    if(active_tab==TAB_MENU)
    {
        card(4,25,248,126,INK);
        label(12,35,PAPER,"A   Támadás, beszéd    B   Ugrás");
        label(12,55,PAPER,"X   Célrögzítés       Y   Gurulás");
        label(12,75,PAPER,"L / R   Kamera       SELECT   Napszak");
        label(12,95,MINT,"Képességek a térkép két oldalán");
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
    if(npc_goal(&net_party()->rewards[local].journal,tracked,&a,&b))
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
    if(npc_talking())
    {
        if(all || clock_frames%10==0) npc_panel(local);
    }
    else if(atlas_open)
    {
        if(all || clock_frames%10==0) draw_atlas(&heroes[local],local);
    }
    else if (bag_shown)
        bag_draw(&heroes[local]);
    else if(active_tab>=0)
    {
        if(all || clock_frames%10==0) book(local);
    }
    else draw_play(heroes, count, local, all);
    ui_flush();
}
