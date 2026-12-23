#include "camps.h"

#include <stdlib.h>
#include <string.h>

#include "net_party.h"
#include "regions.h"
#include "tricks.h"
#include "world.h"

#define SPACING   16  // Mező: ekkora négyzetenként egy tábor
#define WAKE      (15 * 16)
#define SLEEP     (20 * 16)
#define UNSEEN    (13 * 16) // Ezen túl biztosan nem látszik
#define NOTICE    (5 * 16)
#define HELP      (7 * 16)
#define LEASH     (13 * 16)
#define LOSE      (11 * 16)
#define ROAM      40

static Camp camps[CAMP_MAX];
static int count;

static int distance2(int x, int y, int a, int b)
{
    return (x - a) * (x - a) + (y - b) * (y - b);
}

static uint32_t scramble(uint32_t v)
{
    v = (v ^ (v >> 15)) * 0x2c1b3c6du;
    v = (v ^ (v >> 12)) * 0x297a2d39u;
    return v ^ (v >> 15);
}

static bool dry(int x, int z)
{
    GroundId g = world_ground(x, z);
    return g != GROUND_WATER && g != GROUND_LAVA && g != GROUND_BRIDGE;
}

static bool good_place(int x, int z)
{
    int32_t start_x, start_z;
    world_start(&start_x, &start_z);
    Area area = area_at(x, z);
    if (x < area.x + 5 || x >= area.x + area.w - 5 || z < area.z + 5 || z >= area.z + area.h - 5
        || sanctuary(habitat(x, z)))
        return false;
    // A kezdőhely és az átjárók környéke szabad marad.
    if (distance2(x, z, start_x >> 12, start_z >> 12) < 9 * 9)
        return false;
    for (int i = 0; i < gate_count; i++)
        if (distance2(x, z, gates[i].x, gates[i].z) < 5 * 5)
            return false;
    for (int i = -2; i <= 2; i++)
        if (!dry(x + i, z) || !dry(x, z + i) || world_prop(x + i, z) == PROP_CAVE_WALL
            || world_prop(x, z + i) == PROP_CAVE_WALL)
            return false;
    return true;
}

static void find_places(void)
{
    // Kis helyek, amiket a rács kihagyna, de küldetés vezet oda.
    static const int16_t fixed[][2] = { { 11, 99 }, { 27, 147 }, { IN_ROOM(MINE, 7, 8) },
        {104,176}, {108,240}, {108,280} };
    enum { FIXED_COUNT=sizeof(fixed)/sizeof(fixed[0]) };
    count = 0;
    for (int i = 0; i < FIXED_COUNT; i++)
        camps[count++] = (Camp){ fixed[i][0], fixed[i][1], habitat(fixed[i][0], fixed[i][1]) };
    for (int gz = 0; gz * SPACING + 8 < OUTDOOR_DEPTH; gz++)
        for (int gx = 0; gx * SPACING + 8 < REGION_WIDTH; gx++)
            for (int i = 0; i < 16 && count < CAMP_MAX; i++)
            {
                uint32_t r = scramble(gx * 7919 + gz * 104729 + i * 31 + 5);
                int x = gx * SPACING + 5 + (int)(r % 7), z = gz * SPACING + 5 + (int)(r / 7 % 7);
                if (!good_place(x, z))
                    continue;
                bool crowded = false;
                for (int k = 0; k < FIXED_COUNT; k++)
                    crowded |= distance2(x, z, camps[k].x, camps[k].z) < 10 * 10;
                if (crowded)
                    continue;
                camps[count++] = (Camp){ x, z, habitat(x, z) };
                break;
            }
}

int camp_count(void)
{
    if (!count)
        find_places();
    return count;
}

const Camp *camp_at(int index)
{
    return index >= 0 && index < camp_count() ? &camps[index] : NULL;
}

static bool playing(const NetParty *p, int i)
{
    return p->view.players[i].id && p->view.players[i].zone == p->view.zone && !party_aloft(p, i);
}

static int nearest_player(const NetParty *p, int x, int y, int *who)
{
    int best = 1 << 30;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &p->view.players[i];
        int d = playing(p, i) ? distance2(a->x, a->y, x, y) : 1 << 30;
        if (d < best)
        {
            best = d;
            if (who)
                *who = i;
        }
    }
    return best;
}

static int camp_distance(const NetParty *p, int camp, int *who)
{
    return nearest_player(p, camps[camp].x * 16, camps[camp].z * 16, who);
}

void camps_reset(NetParty *p)
{
    camp_count();
    memset(&p->camps, 0, sizeof(p->camps));
    for (int g = 0; g < GROUP_COUNT; g++)
        p->camps.active[g] = -1;
}

static void put_to_sleep(NetParty *p, int group)
{
    int camp = p->camps.active[group];
    // A kihűlt óra akkor támasztja fel őket, amikor már senki sem látja.
    if (camp >= 0 && !p->camps.timer[camp])
        p->camps.dead[camp] = 0;
    p->camps.active[group] = -1;
    for (int m = group * GROUP_SIZE; m < (group + 1) * GROUP_SIZE; m++)
        party_remove_mob(p, m);
}

static void wake_up(NetParty *p, int group, int camp)
{
    static const int8_t place[GROUP_SIZE][2] = { { 0, -10 }, { -22, 10 }, { 22, 10 } };
    const Camp *c = &camps[camp];
    int who = 0;
    camp_distance(p, camp, &who);
    p->camps.active[group] = camp;
    for (int m = 0; m < GROUP_SIZE; m++)
    {
        int slot = group * GROUP_SIZE + m, kind = resident(c->area, m);
        if (!kind || p->camps.dead[camp] & 1 << m)
            continue;
        int level = p->view.rewards[who].progress.level;
        if (kind == MOB_LYNX || kind == MOB_WARDEN_ICE)
            level += 3;
        party_add_mob(p, slot, kind, level, c->x * 16 + 8 + place[m][0],
                      c->z * 16 + 8 + place[m][1]);
        // Néhány tábornak elit vezére van, mindig ugyanazoknak: meg lehet jegyezni.
        if (!m && level >= 4 && !giant_kind(kind) && scramble(camp * 613 + 77) % 6 == 0)
            party_elite(p, slot);
        p->minds[slot].leashed = true;
        p->minds[slot].wait = rng_range(&p->rng, 20, 200);
    }
}

static bool cleared(const NetParty *p, int group)
{
    for (int m = group * GROUP_SIZE; m < (group + 1) * GROUP_SIZE; m++)
        if (p->view.mobs[m].hp)
            return false;
    return true;
}

// Akik elég közel vannak az ébredéshez. Egyszer kell végignézni a sok tábort, nem
// csoportonként. Ennyi biztosan elég: 16 mezőnként egy tábor van.
#define CLOSE_MAX 48
static int find_close(const NetParty *p, int16_t close[CLOSE_MAX])
{
    int found = 0, players = 0, x[NET_MAX_PLAYERS], y[NET_MAX_PLAYERS];
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (playing(p, i))
        {
            x[players] = p->view.players[i].x;
            y[players++] = p->view.players[i].y;
        }
    for (int c = 0; c < count && found < CLOSE_MAX; c++)
        for (int i = 0; i < players; i++)
            if (distance2(x[i], y[i], camps[c].x * 16, camps[c].z * 16) < WAKE * WAKE)
            {
                close[found++] = c;
                break;
            }
    return found;
}

static void choose(NetParty *p, int first, int last, const int16_t close[], int close_count)
{
    int best = -1, best_d = WAKE * WAKE;
    for (int i = 0; i < close_count; i++)
    {
        int c = close[i];
        if (p->camps.dead[c] == (1 << GROUP_SIZE) - 1)
            continue;
        bool awake = false;
        for (int g = 0; g < GROUP_COUNT; g++)
            awake |= p->camps.active[g] == c;
        int d = awake ? 1 << 30 : camp_distance(p, c, NULL);
        if (d < best_d)
        {
            best_d = d;
            best = c;
        }
    }
    if (best < 0)
        return;

    int free = -1, far = UNSEEN * UNSEEN;
    for (int g = first; g < last; g++)
    {
        int camp = p->camps.active[g];
        if (camp < 0)
        {
            free = g;
            break;
        }
        // Betelt: csak olyat vált le, amelyiket senki sem láthatja.
        int d = cleared(p, g) ? 1 << 29 : camp_distance(p, camp, NULL);
        if (d > far && d > best_d)
        {
            far = d;
            free = g;
        }
    }
    if (free < 0)
        return;
    put_to_sleep(p, free);
    wake_up(p, free, best);
}

void camps_tick(NetParty *p, bool dungeon)
{
    CampState *s = &p->camps;
    // Az első csoport helye azonnal kell a kazamata hullámának, később már azt törölné.
    if (dungeon && s->active[0] >= 0)
        put_to_sleep(p, 0);
    if (++s->clock >= 60)
    {
        s->clock = 0;
        for (int c = 0; c < count; c++)
        {
            if (!s->timer[c] || --s->timer[c])
                continue;
            bool awake = false;
            for (int g = 0; g < GROUP_COUNT; g++)
                awake |= s->active[g] == c;
            if (!awake && camp_distance(p, c, NULL) > UNSEEN * UNSEEN)
                s->dead[c] = 0;
            else
                s->timer[c] = 1; // Amíg ott állnak, nem jelenik meg az orruk előtt
        }
    }
    if (s->clock % 6)
        return;
    for (int g = dungeon; g < GROUP_COUNT; g++)
        if (s->active[g] >= 0 && camp_distance(p, s->active[g], NULL) > SLEEP * SLEEP)
            put_to_sleep(p, g);
    int16_t close[CLOSE_MAX];
    int found = find_close(p, close);
    for (int i = 0; i < GROUP_COUNT; i++)
        choose(p, dungeon, GROUP_COUNT - events_busy(p), close, found);
}

void camps_yield(NetParty *p) { put_to_sleep(p, GROUP_COUNT - 1); }

void camps_killed(NetParty *p, int mob)
{
    int camp = mob < GROUP_COUNT * GROUP_SIZE ? p->camps.active[mob / GROUP_SIZE] : -1;
    if (camp < 0)
        return;
    p->camps.dead[camp] |= 1 << mob % GROUP_SIZE;
    p->camps.timer[camp] = CAMP_RESPAWN;
}

// Az egész csapat egyszerre támad.
void camps_alert(NetParty *p, int mob, int player)
{
    if (mob >= BOSS)
        return;
    const ArenaMob *hit = &p->view.mobs[mob];
    int first = mob / GROUP_SIZE * GROUP_SIZE;
    for (int m = first; m < first + GROUP_SIZE; m++)
    {
        const ArenaMob *other = &p->view.mobs[m];
        MobBrain *mind = &p->minds[m];
        if (!other->hp || mind->state == MOB_HUNT
            || (m != mob && distance2(other->x, other->y, hit->x, hit->y) > HELP * HELP))
            continue;
        mind->state = MOB_HUNT;
        mind->blocked = 0;
        p->target[m] = player;
        if (p->swing[m] < 25)
            p->swing[m] = 25 + 14 * (m - first); // Ne egyszerre üssenek
    }
}

bool party_in_fight(const NetParty *p, int player)
{
    const PlayerPacket *a = &p->view.players[player];
    for (int m = 0; m < BOSS; m++)
        if (p->view.mobs[m].hp && p->minds[m].state == MOB_HUNT && p->target[m] == player)
            return true;
    return boss_fighting(&p->view.boss)
           && distance2(a->x, a->y, BOSS_HOME_X, BOSS_HOME_Y) < 256 * 256;
}

// Egy lépés a cél felé. Hamis, ha víz vagy láva állja az útját.
static bool step(NetParty *p, int j, int x, int y)
{
    ArenaMob *m = &p->view.mobs[j];
    int nx = m->x + (x > m->x) - (x < m->x), ny = m->y + (y > m->y) - (y < m->y);
    if (!dry(nx >> 4, ny >> 4))
    {
        if (dry(nx >> 4, m->y >> 4) && nx != m->x)
            ny = m->y;
        else if (dry(m->x >> 4, ny >> 4) && ny != m->y)
            nx = m->x;
        else if (dry(m->x >> 4, m->y >> 4))
            return false;
    }
    m->x = nx;
    m->y = ny;
    if ((p->view.sequence + j) % 4 == 0)
    {
        int32_t fx = m->x * 256, fz = m->y * 256;
        world_push_out(&fx, &fz, FX(0.25));
        m->x = fx >> 8;
        m->y = fz >> 8;
    }
    return true;
}

// Ne álljanak egymásban: a túl közeli társától ellép.
static void spread_out(NetParty *p, int j)
{
    ArenaMob *m = &p->view.mobs[j];
    for (int o = 0; o < BOSS; o++)
    {
        const ArenaMob *other = &p->view.mobs[o];
        if (o == j || !other->hp || distance2(m->x, m->y, other->x, other->y) >= 16 * 16)
            continue;
        int x = m->x == other->x ? j - o : m->x - other->x;
        int y = m->y == other->y ? 0 : m->y - other->y;
        step(p, j, m->x + x, m->y + y);
        return;
    }
}

static void patrol(NetParty *p, int j)
{
    ArenaMob *m = &p->view.mobs[j];
    MobBrain *mind = &p->minds[j];
    if (mind->wait)
    {
        mind->wait--;
        return;
    }
    if ((p->view.sequence + j) % 5)
        return;
    int old_x = m->x, old_y = m->y;
    bool there = distance2(m->x, m->y, mind->goal_x, mind->goal_y) <= 4;
    if (!there && step(p, j, mind->goal_x, mind->goal_y) && (m->x != old_x || m->y != old_y)
        && ++mind->blocked < 90)
        return;
    mind->blocked = 0;
    mind->wait = rng_range(&p->rng, 60, 260);
    int x = mind->home_x + (int)rng_range(&p->rng, 0, 2 * ROAM) - ROAM;
    int y = mind->home_y + (int)rng_range(&p->rng, 0, 2 * ROAM) - ROAM;
    if (dry(x >> 4, y >> 4) && !sanctuary(habitat(x >> 4, y >> 4)))
    {
        mind->goal_x = x;
        mind->goal_y = y;
    }
}

static bool quick(int kind)
{
    return kind == MOB_HART || kind == MOB_RIMEWOLF || kind == MOB_LYNX || kind == MOB_WOLF || kind == MOB_GOOSE || kind == MOB_SHADE;
}

int mob_reach(int kind)
{
    switch (kind)
    {
        case MOB_SANDMAGE: return 78;
        case MOB_LANTERN: case MOB_THUNDERBIRD: return 62;
        case MOB_EMBER: case MOB_SPORE: return 68;
        case MOB_WISP: case MOB_FROST: return 60;
        default: if (giant_kind(kind)) return 36;
            return boss_kind(kind) ? 55 : 27;
    }
}

static void land(NetParty *p, int j)
{
    HostPacket *v = &p->view;
    ArenaMob *m = &v->mobs[j];
    if (boss_kind(m->kind))
    {
        hall_strike(p); // A csarnokok urai az egész termet ütik
        return;
    }
    // A nagyok körbe csapnak, a többi csak a célpontját üti.
    bool sweep = giant_kind(m->kind) || trick_leaps(m->kind) || trick_lit(p, j);
    int range = trick_radius(m);
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        Fighter *hero = &p->heroes[i];
        if ((!sweep && i != p->target[j]) || !playing(p, i) || !fighter_alive(hero)
            || distance2(v->players[i].x, v->players[i].y, m->x, m->y) > range * range)
            continue;
        if (v->rewards[i].evade)
        {
            // Tökéletes kitérés: füstöt ad, az ellenfél pedig megtántorodik.
            party_mana(p, i, 12);
            party_event(p, i, EVENT_DODGE);
            fighter_add_status(&p->enemy[j], STATUS_STUN, 0, 40);
            continue;
        }
        fighter_hit(&p->rng, &p->enemy[j], hero, trick_lit(p, j) ? 170 : 100);
        trick_hit(p, j, i);
    }
}

static void hunt(NetParty *p, int j)
{
    HostPacket *v = &p->view;
    ArenaMob *m = &v->mobs[j];
    MobBrain *mind = &p->minds[j];
    Fighter *enemy = &p->enemy[j];
    if (m->warning)
    {
        if (--m->warning == 0)
        {
            if (!trick_finish(p, j))
                land(p, j);
            p->swing[j] = quick(m->kind) ? 45 : 70;
        }
        return;
    }
    if (p->swing[j])
        p->swing[j]--;

    int best = 1 << 30, target = -1;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &v->players[i];
        if (!playing(p, i) || !fighter_alive(&p->heroes[i]))
            continue;
        int d = distance2(a->x, a->y, m->x, m->y);
        if (d < best)
        {
            best = d;
            target = i;
        }
    }
    int home = distance2(m->x, m->y, mind->home_x, mind->home_y);
    if (target < 0 || (mind->leashed && (home > LEASH * LEASH || best > LOSE * LOSE
                                         || mind->blocked > 90)))
    {
        mind->state = mind->leashed ? MOB_RETURN : MOB_PATROL;
        mind->blocked = 0;
        return;
    }
    p->target[j] = target;
    if (trick_flees(m->kind))
    {
        // Kicsit lassabb a futó koboldnál, és a fal mentén oldalra tér ki.
        int dx = m->x - v->players[target].x, dy = m->y - v->players[target].y;
        if ((v->sequence + j) % 4 && best < 160 * 160 && !step(p, j, m->x + dx, m->y + dy))
            step(p, j, m->x + (j & 1 ? dy : -dy), m->y + (j & 1 ? -dx : dx));
        return;
    }
    if (trick_hunt(p, j, target, best))
        return;
    if (v->sequence % 2)
        spread_out(p, j);
    int range = mob_reach(m->kind) - 7;
    if (best <= range * range)
    {
        mind->blocked = 0;
        if (!p->swing[j] && boss_kind(m->kind))
            m->warning = m->span = hall_windup(p);
        else if (!p->swing[j])
            trick_windup(p, j, target);
        return;
    }
    // A vadak gyorsak, a nagyok lassúak. A lassított minden második lépést kihagyja.
    int pace = quick(m->kind) ? 1 : giant_kind(m->kind) ? 3 : 2;
    if (fighter_speed_pct(enemy) < 100)
        pace *= 2;
    if ((v->sequence + j) % pace == 0)
        mind->blocked = step(p, j, v->players[target].x, v->players[target].y)
                            ? 0 : mind->blocked + 1;
}

static void go_home(NetParty *p, int j)
{
    ArenaMob *m = &p->view.mobs[j];
    MobBrain *mind = &p->minds[j];
    Fighter *enemy = &p->enemy[j];
    int max = enemy->stats.value[STAT_HP];
    fighter_heal(enemy, max / 90 + 1);
    // Ha valami útban van, átlép rajta: haza mindig hazaér.
    if (distance2(m->x, m->y, mind->home_x, mind->home_y) > 4)
    {
        if (!step(p, j, mind->home_x, mind->home_y) || ++mind->blocked > 250)
        {
            m->x = mind->home_x;
            m->y = mind->home_y;
        }
        return;
    }
    if (enemy->hp < max)
        return;
    mind->state = MOB_PATROL;
    mind->blocked = 0;
    mind->wait = 90;
}

void mob_tick(NetParty *p, int j)
{
    ArenaMob *m = &p->view.mobs[j];
    MobBrain *mind = &p->minds[j];
    m->state &= ~(MOB_ANGRY | MOB_LEAVING);
    if (trick_lit(p, j))
    {
        m->state |= MOB_ANGRY;
        if (m->warning && --m->warning)
            return;
        land(p, j);
        p->enemy[j].hp = 0;
        return;
    }
    if (mind->state == MOB_RETURN)
        m->state |= MOB_LEAVING;
    if (mind->state == MOB_HUNT)
        m->state |= MOB_ANGRY;
    if (!fighter_can_act(&p->enemy[j]))
    {
        m->warning = 0;
        if (boss_kind(m->kind))
            p->view.hall.blow = BLOW_NONE;
        return;
    }
    if (mind->state == MOB_HUNT)
        hunt(p, j);
    else if (mind->state == MOB_RETURN)
        go_home(p, j);
    else
    {
        int who = -1, range = mind->leashed ? NOTICE : 380;
        int d = nearest_player(p, m->x, m->y, &who);
        if (who >= 0 && d <= range * range && fighter_alive(&p->heroes[who]))
            camps_alert(p, j, who);
        else if (mind->leashed)
            patrol(p, j);
    }
}
