#include "panel.h"
#include "regions.h"
#include "menu_style.h"

#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "bag.h"
#include "sky.h"
#include "talk.h"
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
        return touch_tab(fx_clamp((x - 3) / 50, 0, TAB_COUNT - 1));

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
            if(detail<0 && y>=28 && y<151)
                detail=(y-28)/41;
            else if(detail>=0 && y>=115)
            {
                if(x<85) detail=-1;
                else
                {
                    const Journal *j=&net_party()->rewards[net_local_slot()].journal;
                    const Quest *q=journal_current(j,detail);
                    tracked=detail;
                    *index=detail;
                    panel_close();
                    if(q && j->count[tracked]>=q->count) return PANEL_CLAIM;
                }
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
        if(y>=132 && talk_near(hero)) return PANEL_TALK;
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
    const Quest *q=journal_current(&v->rewards[local].journal,tracked);
    if(q && q->x && net_party()->rewards[local].journal.count[tracked]<q->count)
    {
        int tx=q->x,tz=q->z;
        waypoint(px/4,pz/4,&tx,&tz);
        for(int i=0;i<MOB_COUNT;i++) {
            const ArenaMob *m=&v->mobs[i];
            if(m->hp && m->kind==q->mob && fx_length(m->x/4-px,m->y/4-pz)<64) {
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
    const Quest *goal=journal_current(journal,tracked);
    if(!notice_left && goal && journal->count[tracked]>=goal->count) text="Napló: jutalom vár";
    const Passage *gate=near_gate(hero->x>>12,hero->z>>12);
    static char enemy[64];
    const HostPacket *party=net_party();
    bool inside=dungeon(habitat(hero->x>>12,hero->z>>12));
    if(!notice_left) {
        int best=150*150;
        const ArenaMob *near=NULL;
        for(int i=0;i<MOB_COUNT;i++) {
            const ArenaMob *m=&party->mobs[i];
            int x=m->x-(hero->x>>8),z=m->y-(hero->z>>8);
            if(m->hp && x*x+z*z<best) { best=x*x+z*z; near=m; }
        }
        if(near && inside && party->wave==2 && near->warning)
            text=near->kind==MOB_MOTHER?"Méreg! Kitérés":near->kind==MOB_ANVIL?"Csapás! Távolodj":"Manarablás!";
        else if(near && (!goal || journal->count[tracked]<goal->count)) {
            snprintf(enemy,sizeof(enemy),"%s%s %d",inside?(party->wave==0?"1/3 ":party->wave==1?"2/3 ":"3/3 "):"",
                     content_mob(near->kind)->name,near->level);
            text=enemy;
        }
        else if(inside && party->wave==3) text="Megtisztítva";
    }
    static char greeting[48];
    static const Resident *greeted;
    const Resident *who=talk_near(hero);
    static bool calm;
    bool quiet=who && talk_calm(hero);
    if(who && (who!=greeted || quiet!=calm)) {
        snprintf(greeting,sizeof(greeting),"%s%s",quiet?"A   ":"",who->name);
        drawn_text=NULL; // Ugyanaz a tároló, más szöveg
    }
    greeted=who;
    calm=quiet;
    if(signal_text) text=signal_text;
    else if(gate) text=gate->label;
    else if(who) text=greeting;
    else if(net_state()==NET_LOST) text="Megszakadt a kapcsolat";
    if (all || text != drawn_text || (text==enemy && clock_frames%10==0))
        draw_ribbon(text, notice_left || text==signal_text);
    drawn_text = text;

    if (all || clock_frames % MAP_FRAMES == 0)
        draw_map(heroes, count, local);
}

static void book(int local)
{
    const HostPacket *v=net_party();
    const NetReward *r=&v->rewards[local];
    const Journal *j=&r->journal;
    static const char *lines[]={"Főszál","Felfedezés","Vadászat"};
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
                int y=28+41*i;
                card(7,y,242,37,tracked==i?DEEP:INK);
                label(16,y+7,tracked==i?MINT:MUTE,lines[i]);
                label(16,y+22,PAPER,q?q->title:"Teljesítve");
                if(q)
                {
                    snprintf(buf,sizeof(buf),"%d / %d",j->count[i],q->count);
                    label(202,y+15,j->count[i]==q->count?GOLD:MINT,buf);
                }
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
                snprintf(buf,sizeof(buf),"%d / %d      +%d XP",j->count[detail],q->count,q->xp);
                label(12,84,GOLD,buf);
                if(j->count[detail]<q->count) {
                    int x=v->players[local].x/16,z=v->players[local].y/16;
                    int a=q->x,b=q->z;
                    const char *step=waypoint(x,z,&a,&b);
                    int dx=a-x,dz=b-z;
                    int d=fx_sqrt_int(dx*dx+dz*dz);
                    if(d<=2) snprintf(buf,sizeof(buf),"%s  -  Itt vagy",step);
                    else snprintf(buf,sizeof(buf),"%s   %s%s   %d mező",step,
                        dz<-1?"É":dz>1?"D":"",dx<-1?"Ny":dx>1?"K":"",d);
                    label(12,101,MINT,buf);
                }
            }
            else label(12,43,MINT,"A szál lezárult.");
            card(7,119,72,31,SLATE);
            label(21,131,PAPER,"Vissza");
            card(85,119,164,31,GOLD);
            ui_text_center(167,129,!q?"Bezárás":j->count[detail]>=q->count?"Jutalom átvétele":"Követés",NIGHT,false);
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
        for(int i=0;i<NET_MAX_PLAYERS;i++)
        {
            int y=29+i*41;
            const NetReward *other=&v->rewards[i];
            card(7,y,242,36,i==local?DEEP:INK);
            if(!v->players[i].id) { label(15,y+14,MUTE,"Szabad hely"); continue; }
            snprintf(buf,sizeof(buf),"%s   %d. szint   %s",class_name(other->progress.class_id),other->progress.level,i==local?"Te":"Társ");
            label(15,y+6,PAPER,buf);
            snprintf(buf,sizeof(buf),"HP %d/%d    MP %d/%d",other->hp,other->max_hp,other->mana,other->max_mana);
            label(15,y+22,MINT,buf);
        }
    if(active_tab==TAB_MENU)
    {
        card(4,25,248,126,INK);
        label(12,35,PAPER,"A   Támadás           B   Ugrás");
        label(12,55,PAPER,"X   Célrögzítés       Y   Gurulás");
        label(12,75,PAPER,"L / R   Kamera       SELECT   Napszak");
        label(12,95,MINT,"Képességek a térkép két oldalán");
        label(12,118,GOLD,"START a harctéren kilép.");
        label(12,135,MUTE,"A próba nem ment az SD-kártyára.");
    }
}

static uint8_t chart[80][240];
static bool chart_ready;
static void draw_atlas(const Hero *h,int local)
{
    if(!chart_ready)
    {
        for(int y=0;y<80;y++)
            for(int x=0;x<240;x++)
            {
                int a=x*6/5,b=y*6/5;
                GroundId g=world_ground(a,b);
                // Ugyanazok a színek, mint a kerek térképen.
                int c=UI_GROUND+2*(g==GROUND_BRIDGE?GROUND_PATH:g)+((x*13+y*3)%11==0);
                if(world_prop(a,b)==PROP_TREE) c=UI_SMOKE_DARK;
                chart[y][x]=c;
            }
        chart_ready=true;
    }
    wood(0,156);
    card(4,20,248,88,INK);
    label(10,9,MINT,"Zöldhon");
    label(110,9,GOLD,"Hamuföld");
    label(191,9,BLUE,"Fagyperem");
    for(int y=0;y<80;y++) memcpy(ui_row(y+24)+8,chart[y],240);
    for(int i=8;i<12;i+=2)
        for(int a=gates[i].x+3;a<gates[i+1].x;a+=4)
            ui_fill(8+a*5/6,60,1,1,BLUE);
    for(int i=0;i<gate_count;i++)
    {
        const Passage *g=&gates[i];
        if(g->z>128) continue;
        int x=8+g->x*5/6,y=24+g->z*5/6;
        ui_fill(x-2,y-2,5,5,NIGHT);
        ui_fill(x-1,y-1,3,3,i<8?GOLD:i>=12?PLUM:BLUE);
    }
    int x=h->x>>12,z=h->z>>12;
    if(z>128) { int i=room_gate(x); x=gates[i].x; z=gates[i].z; }
    const Quest *q=journal_current(&net_party()->rewards[local].journal,tracked);
    if(q && q->x && net_party()->rewards[local].journal.count[tracked]<q->count)
    {
        int a=q->x,b=q->z;
        if(b>128) { int i=room_gate(a); a=gates[i].x; b=gates[i].z; }
        ui_outline(8+a*5/6-3,24+b*5/6-3,7,7,ROSE);
    }
    ui_fill(8+x*5/6-1,24+z*5/6-1,3,3,PAPER);
    label(8,112,PAPER,"Te");
    label(42,112,GOLD,"Bejárat");
    label(112,112,BLUE,"Rév");
    label(160,112,ROSE,"Küldetés");
    const char *place=world_place_name(h->x>>12,h->z>>12);
    label(8,136,MINT,place);
    label(160,136,MUTE,"Érintés: vissza");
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
    if(atlas_open)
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
