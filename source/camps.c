#include "camps.h"
#include "breeds.h"
#include "knacks.h"
#include "fx.h"

#include <stdlib.h>
#include <string.h>

#include "baked.h"
#include "net_party.h"
#include "nodes.h"
#include "packs.h"
#include "regions.h"
#include "feats.h"
#include "world.h"

#define WAKE      (21 * 16)
#define SLEEP     (26 * 16)
#define SLEEP_LONG (46 * 16) // A még harcoló vagy hazafelé tartó tábor
#define UNSEEN    (17 * 16) // Ezen túl elaltatható: onnantól a herds.c rajzolja tovább
#define GONE      (34 * 16) // Ezen túl már a ködben van, ott támadhat fel
#define HELP      (7 * 16)
#define LEASH     (13 * 16)
#define LOSE      (11 * 16)
// Amíg folyik az ütésváltás, sokkal tovább kitart.
#define FRESH      300       // Az utolsó ütéstől ennyi képkockáig tart a harc
#define LEASH_LONG (26 * 16)
#define LOSE_LONG  (18 * 16)
#define HEAL_AFTER 240       // Hazafelé ennyi után kezd gyógyulni
#define ROAD_WALK 3  // Járőrözni sem mennek közelebb hozzá
#define ROAD_SEEN 20 // Az úton járót csak ennyiről veszik észre

static int distance2(int x, int y, int a, int b) { return fx_span2(x, y, a, b); }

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

static bool near_road(int x, int z, int range)
{
    for (int dz = -range; dz <= range; dz++)
        for (int dx = -range; dx <= range; dx++)
            if (world_ground(x + dx, z + dz) == GROUND_PATH)
                return true;
    return false;
}

static const Camp *camps; // A baked adja

int camp_count(void)
{
    camps = baked_camps();
    return baked()->camp_count;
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

static bool calm(const NetParty *p, int camp);

static int camp_distance(const NetParty *p, int camp, int *who)
{
    return nearest_player(p, camps[camp].x * 16, camps[camp].z * 16, who);
}

int camp_slot(const NetParty *p, int camp, int member)
{
    for (int m = 0; m < CAMP_SLOTS; m++)
        if (p->camps.camp[m] == camp && p->camps.member[m] == member)
            return m;
    return -1;
}

static bool awake(const NetParty *p, int camp)
{
    for (int m = 0; m < CAMP_SLOTS; m++)
        if (p->camps.camp[m] == camp)
            return true;
    return false;
}

static int all_dead(const Camp *c) { return (1 << c->count) - 1; }

void camps_reset(NetParty *p)
{
    camp_count();
    memset(&p->camps, 0, sizeof(p->camps));
    for (int m = 0; m < CAMP_SLOTS; m++)
        p->camps.camp[m] = -1;
}

static void put_to_sleep(NetParty *p, int camp)
{
    // A kihűlt óra akkor támasztja fel őket, amikor már senki sem látja.
    if (!p->camps.timer[camp])
        p->camps.dead[camp] = 0;
    for (int m = 0; m < CAMP_SLOTS; m++)
        if (p->camps.camp[m] == camp)
        {
            p->camps.camp[m] = -1;
            party_remove_mob(p, m);
        }
}

bool camps_free(const NetParty *p, int m)
{
    return p->camps.camp[m] == -1 && !p->camps.rest[m];
}

// A vidék nevesített szörnye néha elfoglal egy tábort.
static int rare_guest(NetParty *p, const Camp *c)
{
    int kind = region_rare(c->area);
    for (int k = 0; k < c->count; k++)
        if (grudge_level(p, c - camps, k))
            return 0; // Itt a gyilkosod vár
    if (!kind || c->level < 4 || p->camps.rare_rest[c->area] || p->camps.dead[c - camps]
        || !rng_chance(&p->rng, 1, RARE_CHANCE))
        return 0;
    for (int m = 0; m < CAMP_SLOTS; m++)
        if (p->view.mobs[m].hp && p->view.mobs[m].kind == kind)
            return 0;
    return kind;
}

void camp_member(int camp, int k, int *x, int *y, bool *elite)
{
    // A falka szorosan áll, a magának élők szétszórva.
    static const int8_t place[PACK_MAX][2] = { { 0, -10 }, { -10, 6 }, { 10, 7 }, { -4, 14 }, { 13, -9 } };
    const Camp *c = &camps[camp];
    int spread = c->count == 1 ? 0 : mob_social(c->kind) ? 2 : 4;
    *x = c->x * 16 + 8 + place[k][0] * spread;
    *y = c->z * 16 + 8 + place[k][1] * spread;
    // Néhány tábornak elit vezére van, mindig ugyanazoknak: meg lehet jegyezni.
    *elite = !k && (c->chief || (c->level >= 4 && !giant_kind(c->kind) && scramble(camp * 613 + 77) % 8 == 0));
}

static void wake_up(NetParty *p, int first, int camp)
{
    const Camp *c = &camps[camp];
    int rare = rare_guest(p, c), n = rare ? 1 : c->count, slot = first;
    for (int k = 0; k < n; k++)
    {
        int x, y;
        bool elite;
        camp_member(camp, k, &x, &y, &elite);
        if (p->camps.dead[camp] & 1 << k)
            continue;
        while (slot < CAMP_SLOTS && !camps_free(p, slot))
            slot++;
        if (slot >= CAMP_SLOTS)
            return;
        party_place_mob(p, slot, rare ? rare : c->kind, c->level + (rare || (c->chief && !k) ? 2 : k & 1)
                        + (rare ? 0 : grudge_level(p, camp, k)),
                        x, y);
        p->camps.camp[slot] = camp;
        p->camps.member[slot] = k;
        if (!rare && elite)
            party_elite(p, slot);
        grudge_wake(p, slot);
        p->minds[slot].leashed = true;
        p->minds[slot].wait = rng_range(&p->rng, 20, 200);
    }
    if (!rare)
        tame_wake(p, camp);
}

// Akik elég közel vannak az ébredéshez. Egyszer kell végignézni a sok tábort, nem
// csoportonként. Ennyi biztosan elég: 13 mezőnként egy tábor van.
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
    for (int i = 0; i < players; i++)
        BAKED_NEAR(c, baked()->camp_first, x[i] >> 4, y[i] >> 4, WAKE / 16)
        {
            bool known = found == CLOSE_MAX || distance2(x[i], y[i], camps[c].x * 16, camps[c].z * 16) >= WAKE * WAKE;
            for (int k = 0; k < found && !known; k++)
                known = close[k] == c;
            if (!known)
                close[found++] = c;
        }
    return found;
}

static bool calm(const NetParty *p, int camp)
{
    for (int m = 0; m < CAMP_SLOTS; m++)
        if (p->camps.camp[m] == camp && p->minds[m].state != MOB_PATROL)
            return false;
    return true;
}

// Átadja-e a helyét egy nyugodt falka egy d távolságúnak? Ha senki sem látja, igen.
// Ha látják is, de a másik sokkal közelebb van valakihez: különben az a falka szoborként
// állna a játékos előtt. Az elaltatott alakja ilyenkor is kint marad, lásd herds.h.
static bool yields(int far, int d)
{
    return far > d && (far > UNSEEN * UNSEEN || far > 2 * d + 48 * 48);
}

// Felébreszti a legközelebbi tábort, amelyiknek van és csinálható hely. Csak
// olyat altat el érte, amelyik átadja a helyét, és nem verekszik.
static void choose(NetParty *p, int first, const int16_t close[], int close_count)
{
    int room = 0, far[CAMP_SLOTS];
    for (int m = first; m < CAMP_SLOTS; m++)
    {
        room += camps_free(p, m);
        far[m] = p->camps.camp[m] < 0 || !calm(p, p->camps.camp[m]) ? 0 : camp_distance(p, p->camps.camp[m], NULL);
    }
    int best = -1, best_d = WAKE * WAKE;
    for (int i = 0; i < close_count; i++)
    {
        int c = close[i], d = camp_distance(p, c, NULL), could = room;
        if (d >= best_d || p->camps.dead[c] == all_dead(&camps[c]) || awake(p, c))
            continue;
        for (int m = first; m < CAMP_SLOTS; m++)
            could += p->camps.camp[m] >= 0 && yields(far[m], d);
        if (could < camps[c].count - __builtin_popcount(p->camps.dead[c]))
            continue;
        best_d = d;
        best = c;
    }
    if (best < 0)
        return;
    int need = camps[best].count - __builtin_popcount(p->camps.dead[best]);
    while (room < need)
    {
        int worst = -1;
        for (int m = first; m < CAMP_SLOTS; m++)
            if (p->camps.camp[m] >= 0 && yields(far[m], best_d)
                && (worst < 0 || far[m] > far[worst]))
                worst = m;
        if (worst < 0)
            return;
        put_to_sleep(p, p->camps.camp[worst]);
        room = 0;
        for (int m = first; m < CAMP_SLOTS; m++)
            room += camps_free(p, m);
    }
    wake_up(p, first, best);
}

// A dungeon helyeiből nem ad kölcsön.
static int lowest(const NetParty *p) { return p->area >= 0 ? DELVE_SLOTS : WAVE_COUNT; }

int camps_lend(NetParty *p, int n)
{
    for (int first = CAMP_SLOTS - n; first >= lowest(p); first--)
    {
        bool good = true;
        for (int m = first; m < first + n; m++)
        {
            int camp = p->camps.camp[m];
            good &= camps_free(p, m) || (camp >= 0 && calm(p, camp) && camp_distance(p, camp, NULL) > UNSEEN * UNSEEN);
        }
        if (!good)
            continue;
        for (int m = first; m < first + n; m++)
        {
            if (p->camps.camp[m] >= 0)
                put_to_sleep(p, p->camps.camp[m]);
            p->camps.camp[m] = CAMP_LENT;
        }
        return first;
    }
    return 0;
}

int camps_take(NetParty *p, int n)
{
    int found = camps_lend(p, n), best = 0;
    if (found)
        return found;
    for (int first = CAMP_SLOTS - n; first >= lowest(p); first--)
    {
        int near = 1 << 30; // A hely legközelebbi falkája
        for (int m = first; m < first + n; m++)
        {
            int camp = p->camps.camp[m];
            int far = camps_free(p, m) ? 1 << 30 : camp >= 0 && calm(p, camp) ? camp_distance(p, camp, NULL) : 0;
            near = far < near ? far : near;
        }
        if (near > best)
        {
            best = near;
            found = first;
        }
    }
    for (int m = found; found && m < found + n; m++)
    {
        if (p->camps.camp[m] >= 0)
            put_to_sleep(p, p->camps.camp[m]);
        p->camps.camp[m] = CAMP_LENT;
    }
    return found;
}

void camps_return(NetParty *p, int first, int n)
{
    for (int m = first; m < first + n; m++)
        if (p->camps.camp[m] == CAMP_LENT)
            p->camps.camp[m] = -1;
}

// Kiírja a csomagba, ki melyik tábor lakója, és sorban egyet a megritkult táborokból.
static void show(NetParty *p)
{
    CampView *v = &p->view.camps;
    int last = v->fallen - 1, next = -1, lowest = -1, turn = p->camps.clock % 6;
    memset(v->camp, 0, sizeof(v->camp));
    memset(v->member, 0, sizeof(v->member));
    for (int m = 0; m < CAMP_SLOTS; m++)
        if (p->camps.camp[m] >= 0)
        {
            v->camp[m] = p->camps.camp[m] + 1;
            v->member[m / 2] |= p->camps.member[m] << m % 2 * 4;
        }
    if (turn) // Ritkábban vált, mint ahogy a csomagok mennek: mindegyik átér
        return;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        if (!playing(p, i))
            continue;
        BAKED_NEAR(c, baked()->camp_first, p->view.players[i].x >> 4, p->view.players[i].y >> 4, 52)
        {
            if (!p->camps.dead[c])
                continue;
            if (lowest < 0 || c < lowest)
                lowest = c;
            if (c > last && (next < 0 || c < next))
                next = c;
        }
    }
    if (next < 0)
        next = lowest;
    v->fallen = next + 1;
    v->mask = next < 0 ? 0 : p->camps.dead[next];
}

static void run(NetParty *p, bool dungeon)
{
    CampState *s = &p->camps;
    int first = dungeon ? DELVE_SLOTS : 0;
    // Az első helyek azonnal kellenek a dungeon lakóinak.
    for (int m = 0; m < CAMP_SLOTS; m++)
    {
        if (s->rest[m])
            s->rest[m]--;
        if (m < first && s->camp[m] >= 0)
            put_to_sleep(p, s->camp[m]);
    }
    if (++s->clock >= 60)
    {
        s->clock = 0;
        for (unsigned i = 0; i < sizeof(s->rare_rest) / sizeof(s->rare_rest[0]); i++)
            if (s->rare_rest[i])
                s->rare_rest[i]--;
    }
    // Másodpercenként mindegyik tábor sorra kerül, képkockánként a hatvanada.
    for (int c = s->clock; c < baked()->camp_count; c += 60)
    {
        if (!s->timer[c] || --s->timer[c])
            continue;
        if (!awake(p, c) && camp_distance(p, c, NULL) > GONE * GONE)
            s->dead[c] = 0;
        else
            s->timer[c] = 1; // Amíg ott állnak, nem jelenik meg az orruk előtt
    }
    if (s->clock % 6)
        return;
    for (int m = first; m < CAMP_SLOTS; m++)
    {
        // Akit messzire elcsaltak, az nem tűnhet el harc közben.
        int far = s->camp[m] >= 0 ? camp_distance(p, s->camp[m], NULL) : 0;
        if (far > SLEEP_LONG * SLEEP_LONG || (far > SLEEP * SLEEP && calm(p, s->camp[m])))
            put_to_sleep(p, s->camp[m]);
    }
    int16_t close[CLOSE_MAX];
    int found = find_close(p, close);
    for (int i = 0; i < 4; i++)
        choose(p, first, close, found);
}

void camps_tick(NetParty *p, bool dungeon)
{
    run(p, dungeon);
    show(p);
}

bool camps_room(NetParty *p, int first, int need, uint8_t slots[])
{
    for (;;)
    {
        int found = 0, worst = -1, far = UNSEEN * UNSEEN;
        for (int m = first; m < CAMP_SLOTS && found < need; m++)
            if (camps_free(p, m) && !p->view.mobs[m].hp)
                slots[found++] = m;
        if (found == need)
            return true;
        for (int m = first; m < CAMP_SLOTS; m++)
        {
            int camp = p->camps.camp[m];
            if (camp < 0 || !calm(p, camp) || camp_distance(p, camp, NULL) <= far)
                continue;
            far = camp_distance(p, camp, NULL);
            worst = camp;
        }
        if (worst < 0)
            return false;
        put_to_sleep(p, worst);
    }
}

void camps_killed(NetParty *p, int mob)
{
    int camp = mob < CAMP_SLOTS ? p->camps.camp[mob] : -1;
    if (camp < 0)
        return;
    int kind = p->view.mobs[mob].kind;
    if (mob_rare(kind))
    {
        p->camps.dead[camp] = all_dead(&camps[camp]);
        p->camps.rare_rest[camps[camp].area] = RARE_REST;
    }
    else if (p->camps.member[mob] != CAMP_CALLED)
        p->camps.dead[camp] |= 1 << p->camps.member[mob];
    int players = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        players += playing(p, i);
    p->camps.timer[camp] = camps_respawn(players);
    p->camps.camp[mob] = -1;
    p->camps.rest[mob] = 90;
}

static int hunters(const NetParty *p, int player)
{
    int n = 0;
    for (int m = 0; m < CAMP_SLOTS; m++)
        n += p->view.mobs[m].hp && p->minds[m].state == MOB_HUNT && p->target[m] == player
             && !mob_peaceful(p->view.mobs[m].kind);
    return n;
}

static bool on_road(const PlayerPacket *a) { return near_road(a->x >> 4, a->y >> 4, 1); }

// A falkából ennyien támadhatnak egyszerre: egyedül kettő, minden közeli társsal
// eggyel több. Az úton járóra csak egy.
static int pack_limit(const NetParty *p, int player)
{
    const PlayerPacket *a = &p->view.players[player];
    int limit = 1;
    if (on_road(a))
        return limit;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        limit += playing(p, i) && distance2(a->x, a->y, p->view.players[i].x, p->view.players[i].y) < UNSEEN * UNSEEN;
    return limit;
}

// Akit megütöttek, az támad. Hogy a táborából segít-e valaki, az a fajon múlik.
// A dungeonben egy csapat mindig együtt mozdul, a többi nem.
void camps_alert(NetParty *p, int mob, int player)
{
    if (mob >= BOSS)
        return;
    const ArenaMob *hit = &p->view.mobs[mob];
    p->view.mobs[mob].state &= ~MOB_LEAVING; // Akit hazafelé ütnek le, az is zsákmány
    p->craft.hidden[player] = 0; // Aki üt, azt már látják
    bool wild = p->camps.camp[mob] >= 0, social = !wild || mob_social(hit->kind);
    int helpers = 0, room = CAMP_SLOTS;
    if (wild && social && !mob_peaceful(hit->kind))
        room = pack_limit(p, player) - hunters(p, player) - (p->minds[mob].state != MOB_HUNT);
    for (int m = 0; m < CAMP_SLOTS; m++)
    {
        const ArenaMob *other = &p->view.mobs[m];
        MobBrain *mind = &p->minds[m];
        if (!other->hp || mind->state == MOB_HUNT)
            continue;
        if (m != mob && mafia_calm(p, m))
            continue; // Békés banda nem száll be más harcába: megütni sem lehetne őket
        if (m != mob && (delve_mob(p, mob) || delve_mob(p, m)))
        {
            if (!delve_mates(p, m, mob))
                continue;
        }
        else if (m != mob && (!social || (p->camps.camp[m] >= 0) != wild
                         || (wild && (p->camps.camp[m] != p->camps.camp[mob] || room <= 0))
                         || distance2(other->x, other->y, hit->x, hit->y) > HELP * HELP))
            continue;
        room -= m != mob;
        mind->state = MOB_HUNT;
        mind->calm = p->minds[mob].calm;
        mind->balked = false;
        mind->blocked = mind->tries = mind->detour = mind->paces = 0;
        p->target[m] = player;
        if (p->swing[m] < 25)
            p->swing[m] = 25 + 14 * helpers; // Ne egyszerre üssenek
        helpers++;
    }
}

bool party_in_fight(const NetParty *p, int player)
{
    const PlayerPacket *a = &p->view.players[player];
    for (int m = 0; m < BOSS; m++)
        if (p->view.mobs[m].hp && p->minds[m].state == MOB_HUNT && p->target[m] == player
            && !mob_peaceful(p->view.mobs[m].kind))
            return true;
    return boss_fighting(&p->view.boss)
           && distance2(a->x, a->y, BOSS_HOME_X, BOSS_HOME_Y) < 256 * 256;
}

// A hídon csak a maffia jár át: a vadak a saját partjukon maradnak.
static bool footing(const ArenaMob *m, int x, int z)
{
    bool gang = mafia_family(m->kind) >= 0;
    // A fővárosba üldözés közben sem jön be vad. Aki mégis bent van, kimehet.
    const Settlement *capital = &settlements[0];
    if (!gang && !indoor(z) && settlement_at(x, z) == capital && settlement_at(m->x >> 4, m->y >> 4) != capital)
        return false;
    return dry(x, z) || (gang && world_ground(x, z) == GROUND_BRIDGE);
}

// Egy lépés a cél felé. Hamis, ha víz vagy láva állja az útját.
static bool step(NetParty *p, int j, int x, int y)
{
    ArenaMob *m = &p->view.mobs[j];
    int nx = m->x + (x > m->x) - (x < m->x), ny = m->y + (y > m->y) - (y < m->y);
    if (!footing(m, nx >> 4, ny >> 4))
    {
        if (footing(m, nx >> 4, m->y >> 4) && nx != m->x)
            ny = m->y;
        else if (footing(m, m->x >> 4, ny >> 4) && ny != m->y)
            nx = m->x;
        else if (footing(m, m->x >> 4, m->y >> 4))
            return false;
    }
    m->x = nx;
    m->y = ny;
    if ((p->view.sequence + j) % 4 == 0)
    {
        int32_t fx = m->x * 256, fz = m->y * 256;
        world_push_out(&fx, &fz, FX(0.25));
        // Egy fa vagy szikla se lökje vízbe: ott nem lehetne megütni.
        if (footing(m, fx >> 12, fz >> 12) || !footing(m, m->x >> 4, m->y >> 4))
        {
            m->x = fx >> 8;
            m->y = fz >> 8;
        }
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
    if (mafia_family(m->kind) >= 0) // Az útját a mafia modul adja
    {
        step(p, j, mind->goal_x, mind->goal_y);
        return;
    }
    bool there = distance2(m->x, m->y, mind->goal_x, mind->goal_y) <= 4;
    if (!there && step(p, j, mind->goal_x, mind->goal_y) && (m->x != old_x || m->y != old_y)
        && ++mind->blocked < 90)
        return;
    mind->blocked = 0;
    if (delve_walk(p, j))
        return;
    mind->wait = rng_range(&p->rng, 60, 260);
    int roam = mob_roam(m->kind);
    int x = mind->home_x + (int)rng_range(&p->rng, 0, 2 * roam) - roam;
    int y = mind->home_y + (int)rng_range(&p->rng, 0, 2 * roam) - roam;
    if (dry(x >> 4, y >> 4) && !sanctuary(habitat(x >> 4, y >> 4)) && !near_road(x >> 4, y >> 4, ROAD_WALK))
    {
        mind->goal_x = x;
        mind->goal_y = y;
    }
}

static bool quick(int kind)
{
    kind = mob_habits(kind);
    return kind == MOB_HART || kind == MOB_RIMEWOLF || kind == MOB_LYNX || kind == MOB_WOLF || kind == MOB_GOOSE
           || kind == MOB_SHADE;
}

int mob_reach(int kind)
{
    switch (mob_habits(kind))
    {
        case MOB_SANDMAGE: return 78;
        case MOB_LANTERN: case MOB_THUNDERBIRD: return 62;
        case MOB_EMBER: case MOB_SPORE: return 68;
        case MOB_WISP: case MOB_FROST: return 60;
        default: if (giant_kind(kind)) return 36;
            return lord_kind(kind) ? 55 : 27;
    }
}

static void land(NetParty *p, int j)
{
    HostPacket *v = &p->view;
    ArenaMob *m = &v->mobs[j];
    if (lord_kind(m->kind))
    {
        hall_strike(p); // A bossok az egész termet ütik
        return;
    }
    // A nagyok körbe csapnak, a többi csak a célpontját üti.
    bool sweep = giant_kind(m->kind) || feat_leaps(m->kind) || feat_lit(p, j);
    int range = feat_radius(m);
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
        p->minds[j].calm = 0;
        fighter_hit(&p->rng, &p->enemy[j], hero, breed_frost(v->rewards[i].breed, mob_cold(m->kind), (feat_lit(p, j) ? 170 : 100)
                    * trait_fierce(p, j) / 100 * (air_night(p, m->y) ? NIGHT_FIERCE : 100) / 100));
        feat_hit(p, j, i);
        trait_struck(p, j);
        knacks_struck(p, i, j);
        if (!fighter_alive(hero))
            grudge_fell(p, i, j);
        if (grade_rule(p, RULE_VAMPIRE) && delve_mob(p, j) && !feat_lit(p, j))
            fighter_heal(&p->enemy[j], p->enemy[j].stats.value[STAT_HP] / 12);
    }
}

// Az üldöző lépése. Ha egy helyben topog, egyre hosszabb ívben oldalra kerül,
// felváltva a két irányba.
static bool chase(NetParty *p, int j, int x, int y)
{
    ArenaMob *m = &p->view.mobs[j];
    MobBrain *mind = &p->minds[j];
    if (++mind->paces >= 16)
    {
        mind->paces = 0;
        // Víznél nem kerül: ott a blocked számol, és végül hazamegy.
        if (!mind->blocked && distance2(m->x, m->y, mind->past_x, mind->past_y) < 6 * 6)
        {
            mind->tries++;
            mind->detour = mind->tries < 6 ? 20 * mind->tries : 120;
        }
        mind->past_x = m->x;
        mind->past_y = m->y;
    }
    if (mind->detour)
    {
        mind->detour--;
        int side = (mind->tries + j) & 1 ? 1 : -1, dx = x - m->x, dy = y - m->y;
        if (step(p, j, m->x - dy * side, m->y + dx * side))
            return true;
        mind->detour = 0; // Arra víz van
    }
    return step(p, j, x, y);
}

// Feladja-e az üldözést. A dungeonben tovább kitart, a boss pedig csak a termét nézi.
static bool strayed(const NetParty *p, int j, int home, int best)
{
    const MobBrain *mind = &p->minds[j];
    bool fresh = mind->calm < FRESH;
    if (delve_boss(p, j))
        return false;
    if (mind->blocked > 200)
        return true;
    if (delve_mob(p, j))
        return !fresh && (home > (24 * 16) * (24 * 16) || best > (18 * 16) * (18 * 16));
    int leash = fresh ? LEASH_LONG : LEASH, lose = fresh ? LOSE_LONG : LOSE;
    return home > leash * leash || best > lose * lose;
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
            if (!feat_finish(p, j))
                land(p, j);
            p->swing[j] = quick(m->kind) ? 45 : 70;
        }
        return;
    }
    if (mind->calm < FRESH)
        mind->calm++;
    if (p->swing[j])
        p->swing[j]--;
    if (p->swing[j] && delve_mob(p, j) && m->hp * 3 < m->max_hp && grade_rule(p, RULE_RAGE))
        p->swing[j]--;

    int best = 1 << 30, target = -1;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &v->players[i];
        if (!playing(p, i) || !fighter_alive(&p->heroes[i]) || (p->craft.hidden[i] && !delve_boss(p, j)))
            continue;
        if (delve_boss(p, j) && !delve_faces(p, j, i)) // A boss nem hagyja el a termét
            continue;
        int d = distance2(a->x, a->y, m->x, m->y);
        if (d < best)
        {
            best = d;
            target = i;
        }
    }
    int home = distance2(m->x, m->y, mind->home_x, mind->home_y);
    if (target < 0 || (mind->leashed && !trait_fear(p, j) // A megfutamodott nem megy haza gyógyulni
                       && strayed(p, j, home, best)))
    {
        mind->state = mind->leashed ? MOB_RETURN : MOB_PATROL;
        mind->balked = mind->blocked > 200;
        mind->calm = 0;
        mind->blocked = 0;
        return;
    }
    p->target[j] = target;
    // A falon túlra senki nem üt: oda megy, ahol utoljára látta.
    bool hall = delve_mob(p, j), sees = !hall || best > 24 * 24 * 256 || delve_clear(m->x, m->y, v->players[target].x, v->players[target].y);
    int to_x = v->players[target].x, to_y = v->players[target].y;
    if (hall && sees)
        mind->goal_x = to_x, mind->goal_y = to_y;
    else if (hall)
        to_x = mind->goal_x, to_y = mind->goal_y;
    if (!sees && distance2(m->x, m->y, to_x, to_y) < 12 * 12)
    {
        mind->blocked++;
        return;
    }
    bool coward = feat_flees(m->kind);
    if (coward || trait_fear(p, j))
    {
        // Kicsit lassabb a futó koboldnál, és a fal mentén oldalra tér ki. A megfutamodott a pórázán belül marad.
        int dx = m->x - v->players[target].x, dy = m->y - v->players[target].y;
        bool room = coward ? best < 160 * 160 : best < 140 * 140 && home < (LEASH - 32) * (LEASH - 32);
        if ((v->sequence + j) % 4 && room && !step(p, j, m->x + dx, m->y + dy))
            step(p, j, m->x + (j & 1 ? dy : -dy), m->y + (j & 1 ? -dx : dx));
        return;
    }
    if (!lord_kind(m->kind) && sees && feat_hunt(p, j, target, best))
        return;
    if (v->sequence % 2)
        spread_out(p, j);
    int range = mob_reach(m->kind) - 7;
    if (sees && best <= range * range)
    {
        mind->blocked = mind->tries = mind->detour = 0; // Odaért
        if (!p->swing[j] && lord_kind(m->kind))
        {
            if (!trick_quiet(&v->live.trick))
                m->warning = m->span = hall_windup(p);
        }
        else if (!p->swing[j])
            feat_windup(p, j, target);
        // A Nagyfülű előbb meghallja: neki tovább látszik a jelzés.
        if (m->warning && m->warning == m->span && m->span < HOWL_SPAN - BREED_HEAR && m->span != FUSE_SPAN
            && m->span + BREED_HEAR != FUSE_SPAN && v->rewards[target].breed == BREED_EARED)
            m->warning = m->span += BREED_HEAR;
        return;
    }
    // A vadak gyorsak, a nagyok lassúak. A lassított minden második lépést kihagyja.
    int pace = quick(m->kind) ? 1 : giant_kind(m->kind) ? 3 : 2;
    if (pace > 1 && delve_mob(p, j) && grade_rule(p, RULE_SWIFT))
        pace--;
    if (fighter_speed_pct(enemy) < 100)
        pace *= 2;
    if ((v->sequence + j) % pace == 0)
        mind->blocked = chase(p, j, to_x, to_y)
                            ? 0 : mind->blocked + 1;
}

static void go_home(NetParty *p, int j)
{
    ArenaMob *m = &p->view.mobs[j];
    MobBrain *mind = &p->minds[j];
    Fighter *enemy = &p->enemy[j];
    int max = enemy->stats.value[STAT_HP], who = -1;
    if (mind->calm < HEAL_AFTER)
        mind->calm++;
    if (mind->balked || mind->calm >= HEAL_AFTER)
        fighter_heal(enemy, max / 180 + 1);
    // Aki utánamegy, azzal ott folytatja, ahol abbahagyták.
    else if (enemy->hp < max && mind->calm > 30 && nearest_player(p, m->x, m->y, &who) < 90 * 90 && who >= 0
             && fighter_alive(&p->heroes[who]) && !p->craft.hidden[who] && distance2(m->x, m->y, mind->home_x, mind->home_y) < LEASH * LEASH
             && (!delve_mob(p, j) || delve_clear(m->x, m->y, p->view.players[who].x, p->view.players[who].y)))
    {
        mind->calm = FRESH;
        camps_alert(p, j, who);
        return;
    }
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
    if (feat_lit(p, j))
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
    if (mind->state == MOB_HUNT && !mob_peaceful(m->kind))
        m->state |= MOB_ANGRY;
    if (!fighter_can_act(&p->enemy[j]))
    {
        m->warning = 0;
        if (lord_kind(m->kind))
            p->view.hall.blow = BLOW_NONE;
        return;
    }
    int rover_x, rover_y;
    if (mind->state == MOB_HUNT)
        hunt(p, j);
    else if (mind->state == MOB_PATROL && rovers_live(p) && rovers_spar(p, j, &rover_x, &rover_y))
    {
        // Egy kalandorral verekszik: a játékost csak akkor veszi észre, ha az megüti.
        if ((p->view.sequence + j) % 2 == 0 && distance2(m->x, m->y, rover_x, rover_y) > 22 * 22)
            step(p, j, rover_x, rover_y);
    }
    else if (mind->state == MOB_RETURN)
        go_home(p, j);
    else
    {
        int who = -1, range = mind->leashed ? mob_notice(m->kind) : 380;
        int d = nearest_player(p, m->x, m->y, &who);
        if (who >= 0 && delve_mob(p, j))
        {
            if (delve_boss(p, j)) // Csak arra mozdul, aki belép a termébe
                range = delve_faces(p, j, who) && delve_clear(m->x, m->y, p->view.players[who].x, p->view.players[who].y) ? 400 : -1;
            else if (d > range * range || !delve_clear(m->x, m->y, p->view.players[who].x, p->view.players[who].y))
                range = -1;
        }
        if (who >= 0 && d <= range * range && p->camps.camp[j] >= 0)
        {
            range = air_notice(p, j, who, range);
            // Aki már harcol, abba más tábor nem köt bele.
            if (hunters(p, who) && !mob_peaceful(m->kind))
                range = -1;
            else if (range > ROAD_SEEN && on_road(&p->view.players[who]))
                range = ROAD_SEEN;
        }
        if (who >= 0 && range >= 0 && d <= range * range && fighter_alive(&p->heroes[who]) && !p->craft.hidden[who])
        {
            mind->calm = FRESH; // Még senki nem ütött
            camps_alert(p, j, who);
        }
        else if (mind->leashed)
            patrol(p, j);
    }
}
