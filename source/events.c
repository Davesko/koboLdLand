#include "events.h"

#include "net_party.h"
#include "regions.h"
#include "tricks.h"
#include "world.h"

#define FIRST ((GROUP_COUNT - 1) * GROUP_SIZE) // Az esemény ellenfelei a mobs tömbben

static int near2(int x, int y, int a, int b) { return (x - a) * (x - a) + (y - b) * (y - b); }

static bool playing(const NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    return a->id && a->zone == p->view.zone;
}

static EventView *view_of(NetParty *p) { return &p->view.craft.event; }

bool events_busy(const NetParty *p) { return p->view.craft.event.kind; }

// Amíg a kihirdetése látszik, a hely már felszabadul.
static void clear_mobs(NetParty *p)
{
    for (int m = FIRST; m < FIRST + GROUP_SIZE; m++)
    {
        if (!p->view.mobs[m].hp)
            continue;
        party_remove_mob(p, m);
        p->view.mobs[m].state = MOB_LEAVING; // Nem meghalt: ne maradjon utána zsákmány
    }
}

void events_reset(NetParty *p)
{
    uint32_t seed = p->events.rng.state ? rng_next(&p->events.rng) : p->rng.state ^ 0x5a17c3u;
    p->events = (EventHost){ .wait = p->events.wait == EVENT_OFF ? EVENT_OFF : EVENT_FIRST };
    rng_init(&p->events.rng, seed);
    *view_of(p) = (EventView){ 0 };
}

static int alive(const NetParty *p)
{
    int n = 0;
    for (int m = FIRST; m < FIRST + GROUP_SIZE; m++)
        n += p->view.mobs[m].hp > 0;
    return n;
}

static int level_near(const NetParty *p, int x, int y)
{
    int level = 1;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (playing(p, i) && near2(p->view.players[i].x, p->view.players[i].y, x, y) < EVENT_NEAR * EVENT_NEAR
            && p->view.rewards[i].progress.level > level)
            level = p->view.rewards[i].progress.level;
    return level;
}

static void place(NetParty *p, int m, int kind, int x, int y)
{
    party_add_mob(p, FIRST + m, kind, level_near(p, x, y), x, y);
}

// Akinek a szintje ide való. A sivatag alatt lakó nem jelenik meg kezdőknek.
static int bandit(const NetParty *p, int m)
{
    const EventView *e = &p->view.craft.event;
    int kind = resident(habitat(e->x / 16, e->y / 16), m);
    return kind ? kind : MOB_WOLF;
}

static void bandits(NetParty *p)
{
    static const int8_t around[GROUP_SIZE][2] = { { 0, -30 }, { -28, 18 }, { 28, 18 } };
    const EventView *e = view_of(p);
    for (int m = 0; m < GROUP_SIZE; m++)
    {
        int kind = bandit(p, m);
        place(p, m, giant_kind(kind) ? bandit(p, 0) : kind, e->x + around[m][0], e->y + around[m][1]);
        p->minds[FIRST + m].leashed = true;
    }
}

static void flock(NetParty *p)
{
    const EventView *e = view_of(p);
    int turn = rng_range(&p->events.rng, 0, 3);
    static const int8_t sides[4][2] = { { 0, -96 }, { 96, 0 }, { 0, 96 }, { -96, 0 } };
    for (int m = 0; m < GROUP_SIZE; m++)
    {
        int x = e->x + sides[turn][0] + (m - 1) * (sides[turn][1] ? 30 : 0);
        int y = e->y + sides[turn][1] + (m - 1) * (sides[turn][0] ? 30 : 0);
        GroundId g = world_ground(x >> 4, y >> 4);
        if (g == GROUND_WATER || g == GROUND_LAVA)
        {
            x = e->x + (m - 1) * 30;
            y = e->y;
        }
        place(p, m, MOB_GOOSE, x, y);
    }
}

static bool open_ground(int x, int z)
{
    GroundId g = world_ground(x, z);
    return g != GROUND_WATER && g != GROUND_LAVA && world_prop(x, z) == PROP_NONE && !near_gate(x, z)
           && !sanctuary(habitat(x, z));
}

// A nyolc irány közül a leghosszabb szabad út mezőben.
static int find_road(int x, int z, int8_t *way_x, int8_t *way_z)
{
    static const int8_t ways[8][2] = { { 0, 1 }, { 1, 1 }, { 1, 0 }, { 1, -1 }, { 0, -1 }, { -1, -1 }, { -1, 0 }, { -1, 1 } };
    int best = 0;
    for (int k = 0; k < 8; k++)
    {
        int n = 0;
        while (n < 18 && open_ground(x + ways[k][0] * (n + 1), z + ways[k][1] * (n + 1)))
            n++;
        if (n > best)
        {
            best = n;
            *way_x = ways[k][0];
            *way_z = ways[k][1];
        }
    }
    return best;
}

// A vezető játékostól 10-16 mezőre, ahova a történet már beengedi.
static bool find_place(NetParty *p, int kind, int guide)
{
    EventHost *h = &p->events;
    EventView *e = view_of(p);
    const PlayerPacket *a = &p->view.players[guide];
    int px = a->x / 16, pz = a->y / 16;
    Area area = area_at(px, pz);
    for (int k = 0; k < 60; k++)
    {
        int x = px + (int)rng_range(&h->rng, 0, 32) - 16, z = pz + (int)rng_range(&h->rng, 0, 32) - 16;
        int d = near2(x, z, px, pz);
        if (d < 10 * 10 || d > 16 * 16 || x < area.x + 4 || z < area.z + 4 || x >= area.x + area.w - 4
            || z >= area.z + area.h - 4 || story_need(x, z) > party_story(&p->view))
            continue;
        bool free = true;
        for (int i = -1; i <= 1; i++)
            for (int j = -1; j <= 1; j++)
                free &= open_ground(x + i, z + j);
        if (!free)
            continue;
        int road = kind == HAPPEN_CART ? find_road(x, z, &h->way_x, &h->way_z) : 0;
        if (kind == HAPPEN_CART && road < 9)
            continue;
        h->road = road * 16;
        e->x = h->from_x = x * 16 + 8;
        e->y = h->from_y = z * 16 + 8;
        return true;
    }
    return false;
}

bool events_start(NetParty *p, int kind, int guide)
{
    EventHost *h = &p->events;
    EventView *e = view_of(p);
    if (!find_place(p, kind, guide))
        return false;
    static const uint16_t length[HAPPEN_COUNT] = { 0, 240, 200, 240, 50 };
    // Ami ott aludt volna, annak a csoportja most az eseményé.
    camps_yield(p);
    e->kind = h->last = kind;
    e->phase = PHASE_FIGHT;
    e->value = kind == HAPPEN_CART ? 100 : kind == HAPPEN_GEESE ? 1 : 0;
    h->left = length[kind];
    h->clock = h->alone = h->wave = h->step = 0;
    h->done = 0;
    int level = level_near(p, e->x, e->y), home = resident(habitat(e->x / 16, e->y / 16), 0);
    switch (kind)
    {
        case HAPPEN_CART: bandits(p); break;
        case HAPPEN_GEESE: flock(p); break;
        case HAPPEN_GIANT:
        {
            int giant = resident(habitat(e->x / 16, e->y / 16), GROUP_SIZE - 1);
            place(p, 0, giant_kind(giant) ? giant : level >= 12 ? MOB_LAVA_GIANT : home ? home : MOB_WOLF, e->x, e->y);
            party_elite(p, FIRST);
            p->minds[FIRST].leashed = true;
            break;
        }
        default:
            place(p, 0, MOB_MOLE, e->x, e->y);
            break;
    }
    return true;
}

static void finish(NetParty *p, bool won)
{
    EventView *e = view_of(p);
    e->phase = won ? PHASE_WON : PHASE_LOST;
    p->events.left = 6; // Eddig marad kint a híre
    clear_mobs(p);
    if (!won)
        return;
    const MobDef *worth = content_mob(MOB_WARDEN_ICE);
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &p->view.players[i];
        if (!playing(p, i) || near2(a->x, a->y, e->x, e->y) > EVENT_NEAR * EVENT_NEAR)
            continue;
        NetReward *r = &p->view.rewards[i];
        int level = r->progress.level, friends = 0;
        for (int k = 0; k < NET_MAX_PLAYERS; k++)
            friends += k != i && playing(p, k)
                       && near2(p->view.players[k].x, p->view.players[k].y, e->x, e->y) <= EVENT_NEAR * EVENT_NEAR;
        party_gain(p, i, xp_for_kill(worth, level, level), 40 + level * 6);
        Item item;
        if (loot_roll(&p->events.rng, worth, level, r->progress.class_id, &item))
            party_give(p, i, &item);
        journal_update(&r->journal, 0, 0, KILL_EVENT, friends);
    }
}

// Ha mindenki elment, vagy kazamatába ment, az esemény csendben véget ér.
static bool abandoned(NetParty *p)
{
    const EventView *e = view_of(p);
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (playing(p, i) && near2(p->view.players[i].x, p->view.players[i].y, e->x, e->y) < 40 * 16 * 40 * 16)
        {
            p->events.alone = 0;
            return false;
        }
    return ++p->events.alone >= 20;
}

// Áll-e a szekér mellett élő játékos.
static bool escorted(const NetParty *p)
{
    const EventView *e = &p->view.craft.event;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (playing(p, i) && fighter_alive(&p->heroes[i]) && !party_aloft(p, i)
            && near2(p->view.players[i].x, p->view.players[i].y, e->x, e->y) <= EVENT_ESCORT * EVENT_ESCORT)
            return true;
    return false;
}

static void cart(NetParty *p, bool second)
{
    EventHost *h = &p->events;
    EventView *e = view_of(p);
    int robbers = alive(p);
    if (robbers)
    {
        // Amíg senki nem foglalkozik velük, a rakományt hordják.
        if (second && h->left % 2 == 0)
            e->value = e->value > robbers ? e->value - robbers : 0;
        if (!e->value)
            finish(p, false);
        return;
    }
    e->phase = PHASE_ESCORT;
    if (!escorted(p) || ++h->step < 5)
        return;
    h->step = 0;
    if (++h->done >= h->road)
    {
        finish(p, true);
        return;
    }
    e->x = h->from_x + h->way_x * h->done;
    e->y = h->from_y + h->way_z * h->done;
    if (!h->wave && h->done * 2 >= h->road) // Félúton lesben állnak
    {
        h->wave = 1;
        e->phase = PHASE_FIGHT;
        bandits(p);
    }
}

static bool ready_for(const NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    int x = a->x / 16, z = a->y / 16;
    return playing(p, i) && !indoor(z) && !sanctuary(habitat(x, z)) && fighter_alive(&p->heroes[i])
           && !party_aloft(p, i) && !party_in_fight(p, i) && p->view.rewards[i].progress.level >= 3;
}

void events_tick(NetParty *p)
{
    EventHost *h = &p->events;
    EventView *e = view_of(p);
    bool second = ++h->clock >= 60;
    if (second)
        h->clock = 0;
    if (!e->kind)
    {
        if (!second || h->wait == EVENT_OFF || (h->wait && --h->wait))
            return;
        int first = rng_range(&h->rng, 0, NET_MAX_PLAYERS - 1);
        for (int k = 0; k < NET_MAX_PLAYERS; k++)
        {
            int guide = (first + k) % NET_MAX_PLAYERS;
            if (!ready_for(p, guide))
                continue;
            int kind = rng_range(&h->rng, HAPPEN_CART, HAPPEN_COUNT - 1);
            if (kind == h->last)
                kind = kind % (HAPPEN_COUNT - 1) + 1;
            if (events_start(p, kind, guide))
                return;
            break;
        }
        h->wait = 12; // Most nem jó, nemsokára újra próbálja
        return;
    }
    if (second && h->left)
        h->left--;
    e->left = (h->left + 3) / 4;
    if (e->phase >= PHASE_WON || (second && abandoned(p)))
    {
        if (e->phase >= PHASE_WON && h->left)
            return;
        clear_mobs(p);
        *e = (EventView){ 0 };
        h->wait = rng_range(&h->rng, 240, 380);
        return;
    }
    if (!h->left)
    {
        finish(p, false);
        return;
    }
    switch (e->kind)
    {
        case HAPPEN_CART:
            cart(p, second);
            break;
        case HAPPEN_GEESE:
            if (alive(p))
                break;
            if (e->value >= EVENT_WAVES)
                finish(p, true);
            else
            {
                e->value++;
                flock(p);
            }
            break;
        default:
            if (!alive(p))
            {
                finish(p, true);
                break;
            }
            // A térkép a vándorral együtt mozog.
            e->x = p->view.mobs[FIRST].x;
            e->y = p->view.mobs[FIRST].y;
            break;
    }
}
