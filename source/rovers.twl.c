#include "rovers.h"

#include <stdlib.h>
#include <string.h>

#include "baked.h"
#include "fx.h"
#include "mafia.h"
#include "net_party.h"
#include "packs.h"
#include "regions.h"
#include "world.h"

#define HIDDEN   (47 * 16) // Ezen túl köd van: itt jelenhet meg és tűnhet el
#define FARTHEST (64 * 16) // Ennél messzebb már senkit sem érdekel
#define NOTICED  (30 * 16) // Innentől számít úgy, hogy a játékos láthatta
#define CROWD    (14 * 16) // Eseménytől, bandától, a másiktól ennyire
#define KILLS    2         // Ennyi szörnyet visz el egy táborból
#define GRAB     (11 * 16) // Ennyiről megy neki egy szörnynek

static int distance2(int x, int y, int a, int b) { return fx_span2(x, y, a, b); }

static bool ranged(int class_id) { return class_id == CLASS_HUNTER || class_id == CLASS_MAGE || class_id == CLASS_SHAMAN; }

static bool outside(const NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    return a->id && a->zone == p->view.zone && !indoor(a->y >> 4);
}

static int nearest(const NetParty *p, int x, int y, int *who)
{
    int best = 1 << 30;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        int d = outside(p, i) ? distance2(p->view.players[i].x, p->view.players[i].y, x, y) : 1 << 30;
        if (d < best)
        {
            best = d;
            if (who)
                *who = i;
        }
    }
    return best;
}

static bool dry(int x, int z)
{
    if (x < 2 || z < 2 || x >= REGION_WIDTH - 2 || z >= OUTDOOR_DEPTH - 2)
        return false;
    GroundId g = world_ground(x, z);
    return g != GROUND_WATER && g != GROUND_LAVA;
}

// Ahol kalandor lehet: szárazon, a vadonban, kapun és hídon kívül.
static bool wild(int x, int z)
{
    return dry(x, z) && world_ground(x, z) != GROUND_BRIDGE && world_prop(x, z) == PROP_NONE && !settlement_at(x, z)
           && !sanctuary(habitat(x, z)) && !near_gate(x, z);
}

static bool crowded(const NetParty *p, int slot, int x, int y)
{
    const LiveView *l = &p->view.live;
    if (l->happen.kind && distance2(l->happen.x, l->happen.y, x, y) < CROWD * CROWD)
        return true;
    if (l->mafia.gang && l->mafia.first < BOSS
        && distance2(p->view.mobs[l->mafia.first].x, p->view.mobs[l->mafia.first].y, x, y) < CROWD * CROWD)
        return true;
    for (int s = 0; s < ROVER_SLOTS; s++)
        if (s != slot && l->rovers[s].who && distance2(l->rovers[s].x, l->rovers[s].y, x, y) < 2 * CROWD * CROWD)
            return true;
    return false;
}

static void clear(NetParty *p, int slot)
{
    uint8_t serial = p->view.live.rovers[slot].serial;
    p->view.live.rovers[slot] = (RoverView){ .serial = serial };
    p->rovers.mind[slot] = (RoverMind){ .camp = -1 };
}

// Két találkozás közt: többnyire pár perc, néha jóval több.
static int pause(RoverBrain *b)
{
    bool many = b->pace == ROVERS_MANY;
    int wait = many ? rng_range(&b->rng, 15, 60) : rng_range(&b->rng, 30, 150);
    if (rng_chance(&b->rng, 1, 4))
        wait += many ? 60 : rng_range(&b->rng, 90, 300);
    return wait;
}

void rovers_reset(NetParty *p)
{
    for (int s = 0; s < ROVER_SLOTS; s++)
        clear(p, s);
    if (!p->rovers.rng.state) // Saját sorozat: a többi véletlent nem tolja el
        rng_init(&p->rovers.rng, p->rng.state * 2654435761u ^ 0x5eed);
    p->rovers.wait = pause(&p->rovers) / 2;
}

static void begin(NetParty *p, int slot, RoverAct act, int seconds)
{
    RoverView *v = &p->view.live.rovers[slot];
    RoverMind *m = &p->rovers.mind[slot];
    v->act = act;
    v->foe = 0;
    v->hp = (m->hp * 15 + 99) / 100;
    m->left = seconds;
    m->stuck = 0;
    m->goal_x = m->home_x = v->x;
    m->goal_y = m->home_y = v->y;
    m->swing = 40;
    m->hurt = 60;
}

static void wander(NetParty *p, int slot, int from, int to)
{
    RoverView *v = &p->view.live.rovers[slot];
    RoverMind *m = &p->rovers.mind[slot];
    Rng *rng = &p->rovers.rng;
    for (int n = 0; n < 6; n++)
    {
        int x = v->x + rng_range(rng, -to, to) * 16, y = v->y + rng_range(rng, -to, to) * 16;
        if (distance2(x, y, v->x, v->y) < from * from * 256 || x < 32 || y < 32 || !wild(x >> 4, y >> 4))
            continue;
        m->goal_x = x;
        m->goal_y = y;
        return;
    }
}

static bool good_camp(const NetParty *p, int c, int level)
{
    const Camp *camp = camp_at(c);
    return !p->camps.dead[c] && camp->count > 1 && !camp->chief && camp->level <= level + 3 && !mob_peaceful(camp->kind)
           && !giant_kind(camp->kind) && mafia_family(camp->kind) < 0;
}

// Errefelé tart: elmegy a játékos mellett, nem hozzá. Vagy kinézett magának egy közeli tábort.
static void pass_by(NetParty *p, int slot, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    RoverMind *m = &p->rovers.mind[slot];
    int found = 0, pick = -1;
    if (m->hp >= 50 && !m->kills && !rng_chance(&p->rovers.rng, 1, 3))
        BAKED_NEAR(c, baked()->camp_first, a->x >> 4, a->y >> 4, 20)
        {
            int d = distance2(a->x, a->y, camp_at(c)->x * 16, camp_at(c)->z * 16);
            if (d > 9 * 16 * 9 * 16 && d < 20 * 16 * 20 * 16 && good_camp(p, c, p->view.live.rovers[slot].level) && !rng_range(&p->rovers.rng, 0, found++))
                pick = c;
        }
    if (pick >= 0)
    {
        begin(p, slot, ROVE_FIGHT, 150);
        m->camp = pick;
        m->goal_x = camp_at(pick)->x * 16;
        m->goal_y = camp_at(pick)->z * 16;
        return;
    }
    int x = a->x + rng_range(&p->rovers.rng, -12, 12) * 16, y = a->y + rng_range(&p->rovers.rng, -12, 12) * 16;
    if (x < 32 || y < 32 || !wild(x >> 4, y >> 4))
        return;
    m->goal_x = x;
    m->goal_y = y;
    m->left = 60;
}

// Ha végzett, sorsolja a következőt. Fáradtan leül, különben bármi jöhet.
static void next(NetParty *p, int slot)
{
    RoverMind *m = &p->rovers.mind[slot];
    Rng *rng = &p->rovers.rng;
    if (m->hp < 60)
        begin(p, slot, ROVE_REST, rng_range(rng, 25, 70));
    else if (rng_chance(rng, 1, 4))
        begin(p, slot, ROVE_SMOKE, rng_range(rng, 15, 45));
    else
    {
        begin(p, slot, ROVE_WALK, rng_range(rng, 20, 60));
        wander(p, slot, 8, 26);
        int who = -1;
        if (!m->seen && nearest(p, p->view.live.rovers[slot].x, p->view.live.rovers[slot].y, &who) < 1 << 30)
            pass_by(p, slot, who);
    }
}

bool rovers_put(NetParty *p, int slot, int who, RoverAct act, int x, int y, int level)
{
    if (!rover_def(who))
        return false;
    RoverBrain *b = &p->rovers;
    RoverMind *m = &b->mind[slot];
    clear(p, slot);
    RoverView *v = &p->view.live.rovers[slot];
    v->x = x;
    v->y = y;
    v->who = who + 1;
    v->level = rover_level(who, level);
    v->serial = ++b->serial;
    m->hp = act == ROVE_DOWN ? 0 : rng_range(&b->rng, 45, 100);
    m->stay = rng_range(&b->rng, 150, 420);
    begin(p, slot, act, act == ROVE_FIGHT ? 240 : act == ROVE_DOWN ? 300 : rng_range(&b->rng, 40, 120));
    if (act == ROVE_WALK)
        wander(p, slot, 10, 30);
    memmove(b->recent + 1, b->recent, sizeof(b->recent) - 1);
    b->recent[0] = who + 1;
    return true;
}

static int pick_who(NetParty *p)
{
    RoverBrain *b = &p->rovers;
    for (;;)
    {
        int who = rng_range(&b->rng, 0, ROVERS - 1);
        bool fresh = true;
        for (unsigned k = 0; k < sizeof(b->recent); k++)
            fresh &= b->recent[k] != who + 1;
        for (int s = 0; s < ROVER_SLOTS; s++)
            fresh &= p->view.live.rovers[s].who != who + 1;
        if (fresh)
            return who;
    }
}

// Jó hely-e a felbukkanásra: a ködön túl, de nem a világ végén, és ha a játékos halad, inkább előtte.
static bool fits(const NetParty *p, int slot, int i, int x, int y, bool ahead)
{
    const PlayerPacket *a = &p->view.players[i];
    int d = distance2(a->x, a->y, x, y);
    if (nearest(p, x, y, NULL) < HIDDEN * HIDDEN || d > (FARTHEST - 32) * (FARTHEST - 32))
        return false;
    int dx = a->x - p->rovers.past_x[i], dy = a->y - p->rovers.past_y[i];
    if (ahead && dx * dx + dy * dy > 16 * 16 && dx * (x - a->x) + dy * (y - a->y) < abs(dx) * 16 * 16 + abs(dy) * 16 * 16)
        return false;
    Area here = area_at(a->x >> 4, a->y >> 4), there = area_at(x >> 4, y >> 4);
    return here.x == there.x && here.z == there.z && !crowded(p, slot, x, y);
}

static bool appear(NetParty *p, int slot)
{
    RoverBrain *b = &p->rovers;
    Rng *rng = &b->rng;
    int players[NET_MAX_PLAYERS], n = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (outside(p, i))
            players[n++] = i;
    if (!n)
        return false;
    int i = players[rng_range(rng, 0, n - 1)], who = pick_who(p);
    const PlayerPacket *a = &p->view.players[i];
    int level = p->view.rewards[i].progress.level, own = rover_level(who, level), roll = rng_range(rng, 0, 99);
    bool ahead = !rng_chance(rng, 1, 4);
    RoverAct act = roll < 44 ? ROVE_FIGHT : roll < 58 ? ROVE_WALK : roll < 72 ? ROVE_REST : roll < 81 ? ROVE_SMOKE
                   : roll < 92 ? ROVE_GATHER : ROVE_DOWN;
    int found = 0, x = 0, y = 0, camp = -1;
    if (act == ROVE_FIGHT || act == ROVE_DOWN)
        BAKED_NEAR(c, baked()->camp_first, a->x >> 4, a->y >> 4, FARTHEST / 16)
        {
            const Camp *at = camp_at(c);
            int cx = at->x * 16 + 8, cy = at->z * 16 + 8;
            if (!good_camp(p, c, own) || !fits(p, slot, i, cx, cy, ahead) || rng_range(rng, 0, found++))
                continue;
            camp = c;
            x = cx;
            y = cy;
        }
    else if (act == ROVE_GATHER)
        BAKED_NEAR(c, baked()->node_first, a->x >> 4, a->y >> 4, FARTHEST / 16)
        {
            const Node *at = node_at(c);
            int cx = at->x * 16 + 8, cy = at->z * 16 + 8;
            if (at->group == GROUP_NONE || at->group == GROUP_CHEST || !fits(p, slot, i, cx, cy, ahead) || rng_range(rng, 0, found++))
                continue;
            x = cx;
            y = cy;
        }
    else
        for (int k = 0; k < 10 && !found; k++)
        {
            x = a->x + rng_range(rng, -FARTHEST, FARTHEST);
            y = a->y + rng_range(rng, -FARTHEST, FARTHEST);
            found = x > 32 && y > 32 && fits(p, slot, i, x, y, ahead) && wild(x >> 4, y >> 4);
        }
    if (!found)
        return false;
    if (act == ROVE_FIGHT || act == ROVE_DOWN || act == ROVE_GATHER)
    {
        // Nem a tábor közepére, hanem mellé: a kidőlt messzebb kúszott.
        int far = act == ROVE_DOWN ? 10 * 16 : act == ROVE_GATHER ? 18 : 6 * 16;
        bool good = false;
        for (int k = 0; k < 8 && !good; k++)
        {
            int nx = x + rng_range(rng, -far, far), ny = y + rng_range(rng, -far, far);
            good = distance2(nx, ny, x, y) > far * far / 2 && nearest(p, nx, ny, NULL) > HIDDEN * HIDDEN && wild(nx >> 4, ny >> 4);
            if (good)
            {
                x = nx;
                y = ny;
            }
        }
        if (!good)
            return false;
    }
    rovers_put(p, slot, who, act, x, y, level);
    b->mind[slot].camp = act == ROVE_FIGHT ? camp : -1;
    if (act == ROVE_WALK && rng_chance(rng, 4, 5))
        pass_by(p, slot, i);
    return true;
}

// Egy lépés a cél felé. Hamis, ha már ott van, vagy nem tud arra menni.
static bool step(NetParty *p, int slot, int x, int y)
{
    RoverView *v = &p->view.live.rovers[slot];
    int nx = v->x + (x > v->x) - (x < v->x), ny = v->y + (y > v->y) - (y < v->y);
    if (nx == v->x && ny == v->y)
        return false;
    if (!dry(nx >> 4, ny >> 4))
    {
        if (nx != v->x && dry(nx >> 4, v->y >> 4))
            ny = v->y;
        else if (ny != v->y && dry(v->x >> 4, ny >> 4))
            nx = v->x;
        else
            return false;
    }
    int32_t fx = nx * 256 + 128, fz = ny * 256 + 128;
    if ((nx + ny) % 4 == 0)
    {
        world_push_out(&fx, &fz, FX(0.25));
        if (!dry(fx >> 12, fz >> 12))
            return false;
    }
    bool moved = v->x != fx >> 8 || v->y != fz >> 8;
    v->x = fx >> 8;
    v->y = fz >> 8;
    return moved;
}

static void travel(NetParty *p, int slot, int pace)
{
    RoverView *v = &p->view.live.rovers[slot];
    RoverMind *m = &p->rovers.mind[slot];
    if (!m->seen) // Amíg nem látják, siet
        pace = 1;
    if ((p->view.sequence + slot) % pace)
        return;
    int before = distance2(v->x, v->y, m->goal_x, m->goal_y);
    if (before < 12 * 12)
    {
        Rng *rng = &p->rovers.rng;
        if (v->act == ROVE_WALK && rng_chance(rng, 3, 5)) // Megérkezett: leül, rágyújt vagy kapirgál
            begin(p, slot, rng_chance(rng, 1, 2) ? ROVE_REST : rng_chance(rng, 1, 2) ? ROVE_SMOKE : ROVE_GATHER, rng_range(rng, 25, 80));
        else if (v->act == ROVE_WALK || v->act == ROVE_FLEE)
            wander(p, slot, 8, 24);
        return;
    }
    if (!step(p, slot, m->goal_x, m->goal_y) || distance2(v->x, v->y, m->goal_x, m->goal_y) >= before)
    {
        if (++m->stuck > 40) // Fa vagy víz állja az útját: másfelé indul
        {
            m->stuck = 0;
            wander(p, slot, 5, 16);
        }
    }
    else if (m->stuck)
        m->stuck--;
}

static int living(const NetParty *p, int camp)
{
    int n = 0;
    for (int m = 0; m < CAMP_SLOTS; m++)
        n += p->camps.camp[m] == camp && p->view.mobs[m].hp;
    return n;
}

// Akivel verekedhet: egy tábor közönséges lakója. Aki a játékost üldözi, annál csak besegít.
static bool may_fight(const NetParty *p, int j)
{
    const ArenaMob *m = &p->view.mobs[j];
    int state = p->minds[j].state;
    return p->camps.camp[j] >= 0 && fighter_alive(&p->enemy[j]) && !mob_peaceful(m->kind) && !mob_rare(m->kind)
           && !giant_kind(m->kind) && !mob_elite(m) && state != MOB_RETURN
           && (state == MOB_HUNT || living(p, p->camps.camp[j]) > 1);
}

static int find_foe(const NetParty *p, int slot)
{
    const RoverView *v = &p->view.live.rovers[slot];
    const RoverMind *m = &p->rovers.mind[slot];
    int best = GRAB * GRAB, found = -1;
    for (int j = 0; j < CAMP_SLOTS; j++)
    {
        int d = distance2(p->view.mobs[j].x, p->view.mobs[j].y, v->x, v->y);
        bool hunts = p->minds[j].state == MOB_HUNT;
        if (d >= best || !may_fight(p, j) || (!hunts && (m->kills >= KILLS || p->camps.camp[j] != m->camp)))
            continue;
        best = d;
        found = j;
    }
    return found;
}

static void show_blow(RoverView *v, RoverDuel kind) { v->blow = ((v->blow >> 2) + 1) << 2 | kind; }

static void strike(NetParty *p, int slot, int j)
{
    RoverView *v = &p->view.live.rovers[slot];
    RoverMind *m = &p->rovers.mind[slot];
    Rng *rng = &p->rovers.rng;
    ArenaMob *mob = &p->view.mobs[j];
    Fighter *enemy = &p->enemy[j];
    bool heavy = rng_chance(rng, 1, 4), shared = p->minds[j].state == MOB_HUNT;
    int max = enemy->stats.value[STAT_HP], level = mob_level(mob);
    m->swing = heavy ? 95 : rng_range(rng, 48, 70);
    if (rng_chance(rng, 1, 7)) // Mellé
    {
        show_blow(v, DUEL_HIT);
        return;
    }
    int pct = (heavy ? 30 : 17) * (20 + v->level) / (20 + level);
    if (shared)
        pct /= 3;
    int hit = max * (pct > 60 ? 60 : pct) / 100 + 1;
    show_blow(v, heavy ? DUEL_HEAVY : DUEL_HIT);
    if (shared)
    {
        // Amihez a játékos hozzáért, az az övé: a kalandor csak gyengíti.
        v->aided |= 1 << p->target[j];
        if (enemy->hp - hit < max * 30 / 100)
            return;
    }
    if (enemy->hp > hit)
    {
        enemy->hp -= hit;
        mob->hp = enemy->hp;
        return;
    }
    // Az ő zsákmánya. Nem megy végig a játékosok jutalmán, csak a tábor jegyzi meg.
    enemy->hp = mob->hp = 0;
    mob->warning = 0;
    mob->state = MOB_LEAVING;
    camps_killed(p, j);
    m->kills++;
    v->foe = 0;
}

static void fall(NetParty *p, int slot)
{
    begin(p, slot, ROVE_DOWN, rng_range(&p->rovers.rng, 100, 200));
}

static void fight(NetParty *p, int slot)
{
    RoverView *v = &p->view.live.rovers[slot];
    RoverMind *m = &p->rovers.mind[slot];
    Rng *rng = &p->rovers.rng;
    int j = v->foe - 1;
    if (j < 0 || !may_fight(p, j) || (p->minds[j].state != MOB_HUNT && p->camps.camp[j] != m->camp)
        || distance2(p->view.mobs[j].x, p->view.mobs[j].y, v->x, v->y) > 2 * GRAB * GRAB)
    {
        j = find_foe(p, slot);
        v->foe = j + 1;
        if (j < 0)
        {
            // Ha a tábor még alszik, a szélén ólálkodik. Ha végzett, továbbáll.
            if (m->kills >= KILLS || m->camp < 0 || (m->seen && living(p, m->camp) == 1))
                next(p, slot);
            else if (distance2(v->x, v->y, m->goal_x, m->goal_y) < 12 * 12 && rng_chance(rng, 1, 150))
            {
                const Camp *c = camp_at(m->camp);
                int x = c->x * 16 + rng_range(rng, -110, 110), y = c->z * 16 + rng_range(rng, -110, 110);
                if (wild(x >> 4, y >> 4))
                {
                    m->goal_x = x;
                    m->goal_y = y;
                }
            }
            travel(p, slot, distance2(v->x, v->y, m->goal_x, m->goal_y) > GRAB * GRAB ? 2 : 3);
            return;
        }
        // Mire odaérünk, már javában tart: nem ránk vártak.
        if (!m->kills && p->minds[j].state == MOB_PATROL && nearest(p, v->x, v->y, NULL) > 12 * 16 * 12 * 16)
        {
            Fighter *enemy = &p->enemy[j];
            enemy->hp = enemy->hp * rng_range(rng, 55, 100) / 100 + 1;
            p->view.mobs[j].hp = enemy->hp;
        }
    }
    const ArenaMob *mob = &p->view.mobs[j];
    bool far = ranged(rover_def(v->who - 1)->class_id);
    int reach = far ? 78 : 26, d = distance2(mob->x, mob->y, v->x, v->y);
    if (d > reach * reach)
    {
        m->goal_x = mob->x;
        m->goal_y = mob->y;
        travel(p, slot, 2);
    }
    else if (!m->swing)
    {
        strike(p, slot, j);
        if (!v->foe)
            return;
    }
    if (m->swing)
        m->swing--;
    // Csak az bántja, aki vele foglalkozik. A játékost üldözők nem.
    if (p->minds[j].state != MOB_PATROL || d > 34 * 34 || (m->hurt && --m->hurt))
        return;
    m->hurt = rng_range(rng, 75, 125);
    if (rng_chance(rng, 2, 5))
    {
        show_blow(v, DUEL_ROLL);
        return;
    }
    int hurt = rng_range(rng, 13, 24) * (20 + mob_level(mob)) / (20 + v->level);
    m->hp = hurt >= m->hp ? 0 : m->hp - hurt;
    show_blow(v, DUEL_HURT);
    if (!m->hp)
        fall(p, slot);
    else if (m->hp < 22 && rng_chance(rng, 1, 2))
    {
        begin(p, slot, ROVE_FLEE, 12);
        int x = v->x + (v->x - mob->x) * 6, y = v->y + (v->y - mob->y) * 6;
        if (x > 32 && y > 32 && dry(x >> 4, y >> 4))
        {
            m->goal_x = x;
            m->goal_y = y;
        }
    }
}

// Útközben is belebotlik egy táborba. De nem abba, amelyiknél a játékos áll.
static void pick_fight(NetParty *p, int slot)
{
    const RoverView *v = &p->view.live.rovers[slot];
    RoverMind *m = &p->rovers.mind[slot];
    if (m->hp < 60 || m->kills || !rng_chance(&p->rovers.rng, 1, 3))
        return;
    for (int j = 0; j < CAMP_SLOTS; j++)
    {
        const ArenaMob *mob = &p->view.mobs[j];
        int camp = p->camps.camp[j];
        if (distance2(mob->x, mob->y, v->x, v->y) > GRAB * GRAB || !may_fight(p, j) || !good_camp(p, camp, v->level)
            || p->minds[j].state != MOB_PATROL || nearest(p, mob->x, mob->y, NULL) < 9 * 16 * 9 * 16)
            continue;
        begin(p, slot, ROVE_FIGHT, 120);
        m->camp = camp;
        return;
    }
}

static void second(NetParty *p, int slot)
{
    RoverView *v = &p->view.live.rovers[slot];
    RoverMind *m = &p->rovers.mind[slot];
    int d = nearest(p, v->x, v->y, NULL);
    m->age++;
    m->seen |= d < NOTICED * NOTICED;
    bool hidden = d > HIDDEN * HIDDEN;
    if (d > FARTHEST * FARTHEST || (hidden && (m->age > m->stay || (m->seen && v->act != ROVE_FIGHT) || m->age > 150)))
    {
        bool met = m->seen;
        clear(p, slot);
        // Ha úgysem találkoztunk, hamarabb jön valaki más.
        int wait = pause(&p->rovers);
        if (p->rovers.wait < wait)
            p->rovers.wait = met ? wait : wait / 3;
        return;
    }
    // Aki a ködben ragadt, az sem ül ott örökké: elindul errefelé.
    if (!m->seen && m->age == 45 && v->act != ROVE_WALK && v->act != ROVE_DOWN)
    {
        begin(p, slot, ROVE_WALK, 60);
        int who = -1;
        if (nearest(p, v->x, v->y, &who) < 1 << 30)
            pass_by(p, slot, who);
    }
    if (m->talk)
        m->talk--;
    if (v->act == ROVE_REST || v->act == ROVE_SMOKE)
        m->hp = m->hp > 97 ? 100 : m->hp + 2;
    if (v->act == ROVE_WALK && !m->talk)
        pick_fight(p, slot);
    if (m->left && --m->left)
        return;
    if (m->talk)
        m->left = 2;
    else if (v->act == ROVE_DOWN)
    {
        m->hp = 25; // Senki sem segített: összeszedi magát
        begin(p, slot, ROVE_REST, 60);
    }
    else
        next(p, slot);
}

static void live(NetParty *p, int slot)
{
    RoverView *v = &p->view.live.rovers[slot];
    RoverMind *m = &p->rovers.mind[slot];
    if (!m->talk || v->act == ROVE_FIGHT)
        switch (v->act)
        {
            case ROVE_FIGHT: fight(p, slot); break;
            case ROVE_WALK: travel(p, slot, 2); break;
            case ROVE_FLEE: travel(p, slot, 1); break;
            default: break;
        }
    v->hp = (m->hp * 15 + 99) / 100;
}

void rovers_tick(NetParty *p)
{
    RoverBrain *b = &p->rovers;
    if (!b->rng.state)
        rovers_reset(p);
    bool off = b->pace == ROVERS_OFF;
    b->clock = (b->clock + 1) % 60;
    for (int s = 0; s < ROVER_SLOTS; s++)
    {
        if (!p->view.live.rovers[s].who)
            continue;
        if (off)
            clear(p, s);
        else if (b->clock == s)
            second(p, s);
        if (p->view.live.rovers[s].who)
            live(p, s);
    }
    if (off || b->clock != 30)
        return;
    int free = -1, players = 0;
    for (int s = 0; s < ROVER_SLOTS; s++)
        free = p->view.live.rovers[s].who ? free : s;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        players += outside(p, i);
    if (players && b->wait)
        b->wait--;
    if (players && !b->wait && free >= 0)
        b->wait = appear(p, free) ? pause(b) : 3;
    for (int i = 0; i < NET_MAX_PLAYERS; i++) // Lassan követi: ebből látszik, merre tart
    {
        b->past_x[i] += (p->view.players[i].x - b->past_x[i]) / 6;
        b->past_y[i] += (p->view.players[i].y - b->past_y[i]) / 6;
    }
}

bool rovers_spar(const NetParty *p, int j, int *x, int *y)
{
    for (int s = 0; j < CAMP_SLOTS && s < ROVER_SLOTS; s++)
    {
        const RoverView *v = &p->view.live.rovers[s];
        if (!v->who || v->act != ROVE_FIGHT || v->foe != j + 1)
            continue;
        *x = v->x;
        *y = v->y;
        return true;
    }
    return false;
}

void rovers_act(NetParty *p, int i, int arg, int arg2)
{
    int slot = arg & 3, what = arg >> 2;
    if (slot >= ROVER_SLOTS || !outside(p, i))
        return;
    RoverView *v = &p->view.live.rovers[slot];
    RoverMind *m = &p->rovers.mind[slot];
    const PlayerPacket *a = &p->view.players[i];
    if (!v->who || v->serial != arg2 || distance2(a->x, a->y, v->x, v->y) > (ROVER_REACH + 24) * (ROVER_REACH + 24))
        return;
    switch (what)
    {
        case ROVER_HAIL:
            m->talk = 20;
            break;
        case ROVER_LIFT:
            if (v->act != ROVE_DOWN)
                break;
            m->hp = 50;
            begin(p, slot, ROVE_SMOKE, 40);
            break;
        case ROVER_SHOO:
            m->talk = 0;
            if (v->act == ROVE_DOWN)
                break;
            begin(p, slot, ROVE_WALK, 90);
            m->age = m->stay;
            wander(p, slot, 14, 30);
            break;
    }
}
