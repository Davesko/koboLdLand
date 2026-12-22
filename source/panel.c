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
static int aiming=-1;            // Erre a gombra várja a helyet a térképen
static bool aimed;               // Most érintette meg
static int aim_dx, aim_dy;       // Térképi képpont
static int chosen;               // Kijelölt hely a képességfán
static bool sure;                // Az újraosztás első nyomása megvolt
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
        detail=aiming=-1;
        sure=false;
        bag_shown=tab==TAB_BAG;
        if(bag_shown) bag_open();
        changed=true;
    }
    return PANEL_NONE;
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
        else if(active_tab==TAB_SKILLS) return touch_tree(x,y,index);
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
        if(!v->mobs[i].hp || x*x+z*z>=46*46) continue;
        if(i==v->players[local].lock-1)
            for(int a=-5;a<=5;a++)
                for(int b=-5;b<=5;b++)
                    if(a*a+b*b<=29 && a*a+b*b>10 && on_map(x+a,z+b)) ui_row(MAP_Y+z+b)[MAP_X+x+a]=UI_WHITE;
        draw_dot(x,z,v->mobs[i].state&MOB_ANGRY || i==BOSS?ROSE:UI_GOLD);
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
            text=near->kind==MOB_MOTHER?"Méreg! Kitérés":near->kind==MOB_ANVIL?"Csapás! Távolodj":
                 near->kind==MOB_TIDE?"Hullám! Bújj hozzá":near->kind==MOB_CINDER?"Tűz! Le az utakról":
                 near->kind==MOB_MOON?"Életrablás! Távolodj":"Manarablás!";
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
    if(aiming>=0) text="Hova? Bökj a térképre";
    else if(signal_text) text=signal_text;
    else if(gate) text=gate->label;
    else if(who) text=greeting;
    else if(net_state()==NET_LOST) text="Megszakadt a kapcsolat";
    if (all || text != drawn_text || (text==enemy && clock_frames%10==0))
        draw_ribbon(text, notice_left || aiming>=0 || text==signal_text);
    drawn_text = text;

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
    if (!notice_left)
        label(88, 8, points ? MINT : MUTE, buf);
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

static void book(int local)
{
    const HostPacket *v=net_party();
    const NetReward *r=&v->rewards[local];
    const Journal *j=&r->journal;
    static const char *lines[]={"Főszál","Felfedezés","Vadászat"};
    static const char *heads[]={"Táska","Képességek","Küldetésnapló","Csapat","Irányítás"};
    char buf[64];
    wood(0,156);
    bool told=active_tab==TAB_SKILLS && notice_left;
    label(10,10,told?ROSE:GOLD,told?notice:heads[active_tab]);
    if(active_tab!=TAB_SKILLS) label(175,10,MUTE,"START  vissza");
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
        draw_tree(r);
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
        label(12,31,PAPER,"A   Ütés. Tartsd, villanáskor engedd el!");
        label(12,45,PAPER,"Y   Gurulás       B   Ugrás");
        label(12,59,PAPER,"X   Röviden: célváltás. Hosszan: elenged");
        label(12,73,PAPER,"L / R   Kamera       SELECT   Napszak");
        label(12,87,MINT,"Nagy varázslat: ikon, aztán a térkép");
        label(12,101,MINT,"Arany keret: most üt nagyot");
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
