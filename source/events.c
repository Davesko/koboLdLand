#include "events.h"

#include <stddef.h>

#include "baked.h"
#include "craft_net.h"
#include "fx.h"
#include "land.h"
#include "net_party.h"
#include "packs.h"
#include "regions.h"
#include "world.h"

#define FIRST    100 // Másodperc
#define REST_MIN 130
#define REST_MAX 240
#define NEAR     (28 * 16) // Ennyin belül részese az eseménynek
#define ARRIVE   (11 * 16)
#define MOLE_TIME 50
#define ROAD_MIN 6  // Mező
#define ROAD_MAX 16
static const uint16_t lengths[HAPPENS] = { 0, 150, 170, 240, 180, 150, 180 };

static int distance2(int x, int y, int a, int b)
{
    return (x - a) * (x - a) + (y - b) * (y - b);
}

static bool outside(const NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    return a->id && a->zone == p->view.zone && !indoor(a->y / 16);
}

static bool near(const NetParty *p, int i, int range)
{
    const HappenView *e = &p->view.live.happen;
    const PlayerPacket *a = &p->view.players[i];
    return outside(p, i) && distance2(a->x, a->y, e->x, e->y) <= range * range;
}

static int around(const NetParty *p, int range)
{
    int n = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        n += near(p, i, range);
    return n;
}

static int level_here(const NetParty *p)
{
    int level = 1;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (near(p, i, NEAR) && p->view.rewards[i].progress.level > level)
            level = p->view.rewards[i].progress.level;
    return level;
}

void events_reset(NetParty *p)
{
    uint8_t serial = p->view.live.happen.serial;
    p->view.live.happen = (HappenView){ .serial = serial };
    p->happen = (HappenBrain){ .wait = FIRST };
}

static void clear_mobs(NetParty *p)
{
    int first = p->happen.first;
    for (int m = first; first && m < first + HAPPEN_PACK; m++)
        if (p->view.mobs[m].hp)
        {
            party_remove_mob(p, m);
            p->view.mobs[m].state = MOB_LEAVING; // Nem meghalt: ne maradjon utána zsákmány
        }
}

static void leave(NetParty *p)
{
    HappenBrain *b = &p->happen;
    clear_mobs(p);
    camps_return(p, b->first, HAPPEN_PACK);
    events_reset(p);
    b->wait = rng_range(&p->rng, REST_MIN, REST_MAX);
}

static int living(const NetParty *p)
{
    int n = 0, first = p->happen.first;
    for (int m = first; p->happen.first && m < first + HAPPEN_PACK; m++)
        n += p->view.mobs[m].hp > 0;
    return n;
}

// A vidék fajai sorban.
static int neighbour(int area, int k)
{
    int n = 0, found[PACK_KINDS];
    for (int i = 0; i < PACK_KINDS && region_pack(area, i); i++)
        if (!mob_peaceful(region_pack(area, i)->kind))
            found[n++] = region_pack(area, i)->kind;
    return n ? found[k % n] : 0;
}

static void spawn_wave(NetParty *p)
{
    static const int8_t sides[4][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
    HappenView *e = &p->view.live.happen;
    bool brawl = e->kind == HAPPEN_BRAWL, geese = e->kind == HAPPEN_GEESE;
    int side = rng_range(&p->rng, 0, 3), level = level_here(p), far = brawl ? 44 : 120;
    int area = habitat(e->x / 16, e->y / 16);
    for (int m = 0; m < HAPPEN_PACK; m++)
    {
        int x = e->x + sides[side][0] * far + (sides[side][1] ? (m - 1) * 26 : 0);
        int y = e->y + sides[side][1] * far + (sides[side][0] ? (m - 1) * 26 : 0);
        GroundId g = world_ground(x / 16, y / 16);
        if (g == GROUND_WATER || g == GROUND_LAVA || indoor(y / 16))
        {
            x = e->x + (m - 1) * 26;
            y = e->y + 34;
        }
        // A behajtó libák és az adósaik egymásnak estek. Most mindkettő téged talál meg.
        int kind = geese ? MOB_GOOSE : brawl ? (e->wave + m) & 1 ? MOB_GOOSE : MOB_BONES : neighbour(area, e->wave + m);
        int slot = p->happen.first + m;
        party_add_mob(p, slot, kind ? kind : MOB_BONES, level, x, y);
        p->minds[slot].leashed = true;
        p->minds[slot].goal_x = p->minds[slot].home_x = e->x + (m - 1) * 20;
        p->minds[slot].goal_y = p->minds[slot].home_y = e->y + 22;
    }
}

// Ahova a történet már beenged.
static bool unlocked(const NetParty *p, int x, int z) { return story_need(x, z) <= party_story(&p->view); }

static bool open_ground(const NetParty *p, int x, int z)
{
    GroundId g = world_ground(x, z);
    return g != GROUND_WATER && g != GROUND_LAVA && world_prop(x, z) == PROP_NONE && !near_gate(x, z)
           && !sanctuary(habitat(x, z)) && unlocked(p, x, z);
}

// A nyolc irány közül a leghosszabb szabad út a karavánnak.
static void find_road(NetParty *p, int x, int z)
{
    HappenBrain *b = &p->happen;
    static const int8_t ways[8][2] = { { 0, 1 }, { 1, 1 }, { 1, 0 }, { 1, -1 }, { 0, -1 }, { -1, -1 }, { -1, 0 }, { -1, 1 } };
    int best = ROAD_MIN - 1;
    for (int k = 0; k < 8; k++)
    {
        int n = 0;
        while (n < ROAD_MAX && open_ground(p, x + ways[k][0] * (n + 1), z + ways[k][1] * (n + 1)))
            n++;
        if (n <= best)
            continue;
        best = n;
        b->road = n * 16;
        b->way_x = ways[k][0];
        b->way_y = ways[k][1];
    }
}

// Egy közeli, alvó tábor helye: ott biztosan jó a talaj.
static bool place(NetParty *p, int who, int low, int high, int *x, int *y)
{
    const PlayerPacket *a = &p->view.players[who];
    Area here = area_at(a->x / 16, a->y / 16);
    int found = 0;
    BAKED_NEAR(c, baked()->camp_first, a->x / 16, a->y / 16, high)
    {
        const Camp *camp = camp_at(c);
        int d = distance2(a->x, a->y, camp->x * 16, camp->z * 16);
        Area there = area_at(camp->x, camp->z);
        if (d < low * low * 256 || d > high * high * 256 || here.x != there.x || here.z != there.z
            || !unlocked(p, camp->x, camp->z))
            continue;
        bool awake = false;
        for (int m = 0; m < CAMP_SLOTS; m++)
            awake |= p->camps.camp[m] == c;
        if (awake || rng_range(&p->rng, 0, found++)) // Mindegyik egyforma eséllyel marad meg
            continue;
        *x = camp->x * 16 + 8;
        *y = camp->z * 16 + 8;
    }
    return found > 0;
}

bool events_start(NetParty *p, HappenKind kind, int who)
{
    HappenView *e = &p->view.live.happen;
    HappenBrain *b = &p->happen;
    const PlayerPacket *a = &p->view.players[who];
    int x, y;
    land_from_plan(76, 46, &x, &y); // A kocsma előtt
    x = x * 16 + 8;
    y *= 16;
    if (e->kind || !outside(p, who))
        return false;
    if (kind == HAPPEN_BRAWL)
    {
        if (distance2(a->x, a->y, x, y) > 50 * 50 * 256)
            return false;
    }
    else if (!place(p, who, 32, 64, &x, &y)) // A ködön túl, nem az orruk előtt
        return false;
    int first = 0;
    if (kind != HAPPEN_MERCHANT && !(first = camps_lend(p, HAPPEN_PACK)))
        return false;
    uint8_t serial = e->serial + 1;
    *e = (HappenView){ .kind = kind, .life = 100, .serial = serial, .x = x, .y = y };
    *b = (HappenBrain){ .first = first, .left = lengths[kind] };
    if (kind == HAPPEN_GIANT)
    {
        // Ha a vidéknek van saját óriása, az jön. Elit: a tetemét ki lehet fosztani.
        static const uint8_t giants[] = { MOB_LAVA_GIANT, MOB_WARDEN_ICE, MOB_WILD_PIANO, MOB_STUB };
        int slot = first, area = habitat(x / 16, y / 16);
        int pick = giants[rng_range(&p->rng, 0, 3)];
        for (int k = 0; region_pack(area, k); k++)
            if (giant_kind(region_pack(area, k)->kind))
                pick = region_pack(area, k)->kind;
        int level = p->view.rewards[who].progress.level;
        party_add_mob(p, slot, pick, level, x, y);
        party_elite(p, slot);
        p->minds[slot].leashed = true;
        b->goal_x = x;
        b->goal_y = y;
    }
    if (kind == HAPPEN_MOLE)
        party_add_mob(p, first, MOB_MOLE, p->view.rewards[who].progress.level, x, y);
    if (kind == HAPPEN_CARAVAN)
    {
        b->from_x = x;
        b->from_y = y;
        find_road(p, x / 16, y / 16);
    }
    return true;
}

static void finish(NetParty *p, bool won)
{
    static const uint8_t garas[HAPPENS] = { 0, 110, 190, 170, 0, 150, 200 }, xp[HAPPENS] = { 0, 60, 100, 80, 0, 80, 60 };
    HappenView *e = &p->view.live.happen;
    e->state = won ? HAPPEN_WON : HAPPEN_LOST;
    p->happen.left = 6;
    for (int i = 0; won && i < NET_MAX_PLAYERS; i++)
    {
        if (!near(p, i, NEAR))
            continue;
        NetReward *r = &p->view.rewards[i];
        int level = r->progress.level;
        party_gain(p, i, xp[e->kind] + level * 8, garas[e->kind] + level * 6);
        int friends = -1;
        for (int k = 0; k < NET_MAX_PLAYERS; k++)
            friends += near(p, k, NEAR);
        journal_update(&r->journal, 0, 0, KILL_EVENT, friends);
        Item item;
        if (loot_roll(&p->rng, content_mob(MOB_MINE_BRUTE), level, r->progress.class_id, &item))
            party_give(p, i, &item);
        if (e->kind == HAPPEN_CARAVAN)
            craft_haul(p, i, craft_gathered(rng_range(&p->rng, 0, GATHER_GROUPS - 1), level > 24 ? 2 : level > 10), 4);
    }
}

// Az óriás ballag: az otthona vándorol előtte, üldözés közben pedig vele megy.
static void wander(NetParty *p)
{
    HappenView *e = &p->view.live.happen;
    HappenBrain *b = &p->happen;
    int j = b->first;
    MobBrain *mind = &p->minds[j];
    const ArenaMob *m = &p->view.mobs[j];
    e->x = m->x;
    e->y = m->y;
    if (mind->state != MOB_PATROL)
    {
        mind->home_x = m->x;
        mind->home_y = m->y;
        return;
    }
    int x, y;
    if (distance2(m->x, m->y, b->goal_x, b->goal_y) < 60 * 60)
        for (int i = 0; i < NET_MAX_PLAYERS; i++)
            if (outside(p, i) && place(p, i, 6, 60, &x, &y))
            {
                b->goal_x = x;
                b->goal_y = y;
                break;
            }
    mind->home_x = mind->goal_x = m->x + fx_clamp(b->goal_x - m->x, -60, 60);
    mind->home_y = mind->goal_y = m->y + fx_clamp(b->goal_y - m->y, -60, 60);
    mind->wait = 0;
}

// A karaván csak kísérővel halad. Félúton jön az utolsó hullám.
static void roll(NetParty *p)
{
    HappenView *e = &p->view.live.happen;
    HappenBrain *b = &p->happen;
    bool guarded = false;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        guarded |= near(p, i, HAPPEN_ESCORT) && fighter_alive(&p->heroes[i]) && !party_aloft(p, i);
    if (!guarded || ++b->step < 5)
        return;
    b->step = 0;
    b->done++;
    e->x = b->from_x + b->way_x * b->done;
    e->y = b->from_y + b->way_y * b->done;
    if (b->done >= b->road)
        finish(p, true);
    else if (e->wave < HAPPEN_WAVES && b->done * 2 >= b->road)
    {
        e->state = HAPPEN_RUN;
        b->left = lengths[e->kind];
        spawn_wave(p);
    }
}

static void second(NetParty *p)
{
    HappenView *e = &p->view.live.happen;
    HappenBrain *b = &p->happen;
    if (!e->kind)
    {
        if (b->wait && --b->wait)
            return;
        b->wait = 12; // Ha most nem sikerül, nemsokára újra próbálja
        int who = rng_range(&p->rng, 0, NET_MAX_PLAYERS - 1);
        for (int k = 0; k < NET_MAX_PLAYERS && !outside(p, who); k++)
            who = (who + 1) % NET_MAX_PLAYERS;
        if (!outside(p, who))
            return;
        int kind = rng_range(&p->rng, HAPPEN_BRAWL, HAPPENS - 1);
        if (kind == HAPPEN_GIANT && p->view.rewards[who].progress.level < 10)
            kind = HAPPEN_CARAVAN;
        if (!events_start(p, kind, who) && kind == HAPPEN_BRAWL)
            events_start(p, HAPPEN_CARAVAN, who);
        return;
    }
    if (b->left)
        b->left--;
    e->left = b->left / 2;
    if (e->state >= HAPPEN_WON)
    {
        if (!b->left)
            leave(p);
        return;
    }
    bool fight = e->kind == HAPPEN_BRAWL || e->kind == HAPPEN_CARAVAN || e->kind == HAPPEN_GEESE;
    if (fight && e->state == HAPPEN_CALL && around(p, ARRIVE))
    {
        e->state = HAPPEN_RUN;
        b->left = lengths[e->kind];
        spawn_wave(p);
        return;
    }
    // A vakond akkor kap észbe, amikor közel érnek hozzá.
    if (e->kind == HAPPEN_MOLE && e->state == HAPPEN_CALL && around(p, 14 * 16))
    {
        e->state = HAPPEN_RUN;
        b->left = MOLE_TIME;
    }
    if (fight && e->state == HAPPEN_RUN)
    {
        // A karavánt az pusztítja, aki mellette áll.
        for (int m = b->first; e->kind == HAPPEN_CARAVAN && m < b->first + HAPPEN_PACK; m++)
            if (p->view.mobs[m].hp && distance2(p->view.mobs[m].x, p->view.mobs[m].y, e->x, e->y) < 72 * 72)
                e->life = e->life > 1 ? e->life - 1 : 0;
        if (!e->life)
        {
            finish(p, false);
            return;
        }
        if (!living(p))
        {
            ++e->wave;
            if (b->road && e->wave >= HAPPEN_WAVES - 1)
            {
                e->state = HAPPEN_ROLL;
                b->left = lengths[e->kind];
            }
            else if (e->wave >= HAPPEN_WAVES)
                finish(p, true);
            else
                spawn_wave(p);
            return;
        }
    }
    if ((e->kind == HAPPEN_GIANT || e->kind == HAPPEN_MOLE) && !living(p))
    {
        finish(p, true);
        return;
    }
    if (e->kind == HAPPEN_MOLE && e->state == HAPPEN_RUN && !b->left)
    {
        clear_mobs(p); // Elásta magát
        finish(p, false);
        return;
    }
    // Lejárt, vagy mindenki elment.
    if (!b->left)
        leave(p);
}

void events_tick(NetParty *p)
{
    const HappenView *e = &p->view.live.happen;
    if (e->kind == HAPPEN_GIANT && e->state == HAPPEN_CALL && living(p))
        wander(p);
    if (e->kind == HAPPEN_MOLE && living(p))
    {
        p->view.live.happen.x = p->view.mobs[p->happen.first].x;
        p->view.live.happen.y = p->view.mobs[p->happen.first].y;
    }
    if (e->state == HAPPEN_ROLL)
        roll(p);
    if (++p->happen.clock < COMBAT_FPS)
        return;
    p->happen.clock = 0;
    second(p);
}

int merchant_price(int row)
{
    static const uint16_t prices[MERCHANT_ROWS] = { 420, 160, 240, 260 };
    return (unsigned)row < MERCHANT_ROWS ? prices[row] : 0;
}

int merchant_paint(int serial) { return 13 + serial % 3; }

// A festék a vevő gépén gyűlik, azt a PAY fizeti. A többit innen kapja.
void events_buy(NetParty *p, int i, int row)
{
    NetReward *r = &p->view.rewards[i];
    int price = merchant_price(row);
    if (p->view.live.happen.kind != HAPPEN_MERCHANT || !near(p, i, MERCHANT_NEAR + 24) || row >= MERCHANT_ROWS || row == 2
        || r->garas < price || p->happen.sold[i] >> row & 1)
        return;
    if (row == 0)
    {
        Item item;
        if (!loot_roll(&p->rng, content_mob(MOB_MINE_BRUTE), r->progress.level, r->progress.class_id, &item))
            return;
        int base = item.base_id;
        item_make(&p->rng, base, rng_chance(&p->rng, 1, 4) ? RARITY_LEGENDARY : RARITY_HEROIC, r->progress.level, &item);
        if (!party_give(p, i, &item))
            return;
    }
    else
        craft_haul(p, i, row == 1 ? MAT_SCROLL : GOOD_BASE + G_BEANSOUP, 1);
    r->garas -= price;
    p->happen.sold[i] |= 1 << row;
}

const char *happen_name(int kind)
{
    static const char *const names[HAPPENS] = { "", "Kocsmai verekedés", "Karavántámadás", "Kóborló óriás",
                                                "Az éjféli kereskedő", "Libahad", "Kincsvakond" };
    return (unsigned)kind < HAPPENS ? names[kind] : "";
}
