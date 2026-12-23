#include "camps.h"

#include <stdlib.h>
#include <string.h>

#include "net_party.h"
#include "nodes.h"
#include "packs.h"
#include "regions.h"
#include "feats.h"
#include "world.h"

#define SPACING   10  // Mező: ekkora négyzetenként egy tábor
#define WAKE      (15 * 16)
#define SLEEP     (20 * 16)
#define UNSEEN    (13 * 16) // Ezen túl biztosan nem látszik
#define HELP      (7 * 16)
#define LEASH     (13 * 16)
#define LOSE      (11 * 16)
#define ROAD_CAMP 4  // Mező: ennyire laknak az úttól
#define ROAD_WALK 3  // Járőrözni sem mennek közelebb hozzá
#define ROAD_SEEN 20 // Az úton járót csak ennyiről veszik észre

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

static bool near_road(int x, int z, int range)
{
    for (int dz = -range; dz <= range; dz++)
        for (int dx = -range; dx <= range; dx++)
            if (world_ground(x + dx, z + dz) == GROUND_PATH)
                return true;
    return false;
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
    // Műhelynél senki ne zavarja a munkát.
    for (int i = 0; i < station_count; i++)
        if (distance2(x, z, stations[i].x, stations[i].z) < 10 * 10)
            return false;
    for (int i = -2; i <= 2; i++)
        if (!dry(x + i, z) || !dry(x, z + i) || world_prop(x + i, z) == PROP_CAVE_WALL
            || world_prop(x, z + i) == PROP_CAVE_WALL)
            return false;
    return true;
}

// Ki lakja a helyet: a vidék fajai közül, a súlyuk szerint. Mindig ugyanaz.
static void settle(Camp *c, uint32_t r)
{
    int total = 0, slot = 0;
    for (int i = 0; region_pack(c->area, i); i++)
        total += region_pack(c->area, i)->weight;
    for (int left = r % total; left >= region_pack(c->area, slot)->weight; slot++)
        left -= region_pack(c->area, slot)->weight;
    const Pack *pack = region_pack(c->area, slot);
    c->kind = pack->kind;
    c->count = pack->min + (r >> 12) % (pack->max - pack->min + 1);
    c->level = region_level(c->area, c->x, c->z);
}

static void add_place(int x, int z, uint32_t r)
{
    camps[count] = (Camp){ .x = x, .z = z, .area = habitat(x, z) };
    settle(&camps[count++], r);
}

static bool crowded(int x, int z, int range)
{
    for (int i = 0; i < count; i++)
        if (distance2(x, z, camps[i].x, camps[i].z) < range * range)
            return true;
    return false;
}

static const Pack *lives_there(int area, int kind)
{
    for (int k = 0; region_pack(area, k); k++)
        if (region_pack(area, k)->kind == kind)
            return region_pack(area, k);
    return NULL;
}

// Ahova egy küldetés szörnyért küld, ott lakjon is ilyen. A küldetés helye sokszor
// épp az úton van: a tábor mellé kerül, a legközelebbi csendes helyre.
static void beside(int x, int z, int kind)
{
    Camp found = { 0 };
    for (int i = 0; i < count; i++)
        if (camps[i].kind == kind && distance2(x, z, camps[i].x, camps[i].z) <= 10 * 10)
            return;
    // Szűk helyen, utak között, egy mezővel közelebb is jó az úthoz.
    for (int road = ROAD_WALK; road >= ROAD_WALK - 1 && !found.kind; road--)
    {
        int best = 10 * 10 + 1;
        for (int nz = z - 10; nz <= z + 10; nz++)
            for (int nx = x - 10; nx <= x + 10; nx++)
            {
                int d = distance2(x, z, nx, nz);
                if (d >= best || crowded(nx, nz, 7) || !good_place(nx, nz) || near_road(nx, nz, road))
                    continue;
                int area = habitat(nx, nz);
                const Pack *own = lives_there(area, kind);
                if (!own)
                    continue;
                best = d;
                found = (Camp){ .x = nx, .z = nz, .area = area, .kind = kind, .count = own->max,
                                .level = region_level(area, nx, nz) };
            }
    }
    if (found.kind && count < CAMP_MAX)
        camps[count++] = found;
}

// Ha mégsem fért el külön tábor, egy közeli lesz olyan.
static void promise(int x, int z, int kind)
{
    int best = -1, best_d = 11 * 11 + 1;
    for (int i = 0; i < count; i++)
    {
        int d = distance2(x, z, camps[i].x, camps[i].z);
        const Pack *own = lives_there(camps[i].area, kind);
        if (d <= 11 * 11 && camps[i].kind == kind)
            return;
        // Zöldhon közepén két faj is kell: a másikét ne vegye el.
        if (own && d < best_d && !(kind == MOB_WOLF && camps[i].kind == MOB_SLIME && d < 5 * 5))
        {
            best_d = d;
            best = i;
        }
    }
    if (best < 0)
        return;
    camps[best].count = lives_there(camps[best].area, kind)->max;
    camps[best].kind = kind;
}

static void find_places(void)
{
    // Kis helyek, amiket a rács kihagyna, de küldetés vezet oda.
    static const int16_t fixed[][2] = { { 11, 99 }, { 27, 147 }, { IN_ROOM(MINE, 7, 8) }, { 108, 42 },
                                        { 104, 176 }, { 108, 240 }, { 108, 280 },
                                        { 103, 232 }, { 113, 231 }, { 101, 245 }, { 114, 248 }, // Borostyánlépcső
                                        { 100, 277 }, { 113, 271 }, { 112, 288 } };             // Vihartű
    enum { FIXED = sizeof(fixed) / sizeof(fixed[0]) };
    static const struct { int16_t x, z; uint8_t kind; } wanted[] = {
        { 52, 52, MOB_SLIME }, { 52, 52, MOB_WOLF }, { 44, 132, MOB_GOOSE }, { 12, 100, MOB_BONES },
        { 108, 44, MOB_REEF_CRAB }, { 172, 52, MOB_LAVA_GIANT }, { 260, 52, MOB_WARDEN_ICE }, { 58, 203, MOB_SHADE },
        { 166, 203, MOB_MAGMA }, { 250, 187, MOB_FROST }, { 52, 108, MOB_SLIME }, { 60, 108, MOB_SPORE },
        { 362, 72, MOB_WILD_PIANO }, { 362, 233, MOB_STUB }, { 104, 176, MOB_LANTERN }, { 108, 240, MOB_SANDMAGE },
        { 108, 240, MOB_SCARAB }, { 108, 280, MOB_THUNDERBIRD }, { 108, 280, MOB_RIMEWOLF },
    };
    count = 0;
    for (int i = 0; i < FIXED; i++)
    {
        // Ha épp úton lenne, pár mezővel odébb húzódik.
        int x = fixed[i][0], z = fixed[i][1];
        for (int k = 0; k < 49 && near_road(x, z, ROAD_WALK); k++)
        {
            int nx = fixed[i][0] + k % 7 - 3, nz = fixed[i][1] + k / 7 - 3;
            if (!near_road(nx, nz, ROAD_WALK) && good_place(nx, nz) && habitat(nx, nz) == habitat(x, z))
            {
                x = nx;
                z = nz;
            }
        }
        add_place(x, z, 0);
    }
    for (unsigned i = 0; i < sizeof(wanted) / sizeof(wanted[0]); i++)
        beside(wanted[i].x, wanted[i].z, wanted[i].kind);
    for (int gz = 0; gz * SPACING + 8 < OUTDOOR_DEPTH; gz++)
        for (int gx = 0; gx * SPACING + 8 < REGION_WIDTH; gx++)
            for (int i = 0; i < 40 && count < CAMP_MAX; i++)
            {
                uint32_t r = scramble(gx * 7919 + gz * 104729 + i * 31 + 5);
                int x = gx * SPACING + (int)(r % 10), z = gz * SPACING + (int)(r / 16 % 10);
                if (crowded(x, z, 7) || !good_place(x, z) || near_road(x, z, ROAD_CAMP))
                    continue;
                add_place(x, z, scramble(r + 99));
                break;
            }
    for (unsigned i = 0; i < sizeof(wanted) / sizeof(wanted[0]); i++)
        promise(wanted[i].x, wanted[i].z, wanted[i].kind);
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
    if (!kind || c->level < 4 || p->camps.rare_rest[c->area] || p->camps.dead[c - camps]
        || !rng_chance(&p->rng, 1, RARE_CHANCE))
        return 0;
    for (int m = 0; m < CAMP_SLOTS; m++)
        if (p->view.mobs[m].hp && p->view.mobs[m].kind == kind)
            return 0;
    return kind;
}

static void wake_up(NetParty *p, int first, int camp)
{
    // A falka szorosan áll, a magának élők szétszórva.
    static const int8_t place[PACK_MAX][2] = { { 0, -10 }, { -10, 6 }, { 10, 7 }, { -4, 14 }, { 13, -9 } };
    const Camp *c = &camps[camp];
    int rare = rare_guest(p, c), n = rare ? 1 : c->count, slot = first;
    int spread = c->count == 1 ? 0 : mob_social(c->kind) ? 2 : 4;
    for (int k = 0; k < n; k++)
    {
        if (p->camps.dead[camp] & 1 << k)
            continue;
        while (slot < CAMP_SLOTS && !camps_free(p, slot))
            slot++;
        if (slot >= CAMP_SLOTS)
            return;
        party_place_mob(p, slot, rare ? rare : c->kind, c->level + (rare ? 2 : k & 1),
                        c->x * 16 + 8 + place[k][0] * spread, c->z * 16 + 8 + place[k][1] * spread);
        p->camps.camp[slot] = camp;
        p->camps.member[slot] = k;
        // Néhány tábornak elit vezére van, mindig ugyanazoknak: meg lehet jegyezni.
        if (!rare && !k && c->level >= 4 && !giant_kind(c->kind) && scramble(camp * 613 + 77) % 8 == 0)
            party_elite(p, slot);
        p->minds[slot].leashed = true;
        p->minds[slot].wait = rng_range(&p->rng, 20, 200);
    }
    if (!rare)
        tame_wake(p, camp);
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

static bool calm(const NetParty *p, int camp)
{
    for (int m = 0; m < CAMP_SLOTS; m++)
        if (p->camps.camp[m] == camp && p->minds[m].state != MOB_PATROL)
            return false;
    return true;
}

// Felébreszti a legközelebbi tábort, amelyiknek van és csinálható hely. Csak
// olyat altat el érte, amelyiket senki sem láthatja, és nem verekszik.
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
            could += far[m] > UNSEEN * UNSEEN && far[m] > d;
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
            if (p->camps.camp[m] >= 0 && far[m] > UNSEEN * UNSEEN && far[m] > best_d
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

int camps_lend(NetParty *p, int n)
{
    for (int first = CAMP_SLOTS - n; first >= WAVE_COUNT; first--)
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

void camps_return(NetParty *p, int first, int n)
{
    for (int m = first; m < first + n; m++)
        if (p->camps.camp[m] == CAMP_LENT)
            p->camps.camp[m] = -1;
}

void camps_tick(NetParty *p, bool dungeon)
{
    CampState *s = &p->camps;
    int first = dungeon ? WAVE_COUNT : 0;
    // Az első helyek azonnal kellenek a kazamata hullámának, később már azt törölné.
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
        for (int c = 0; c < count; c++)
        {
            if (!s->timer[c] || --s->timer[c])
                continue;
            if (!awake(p, c) && camp_distance(p, c, NULL) > UNSEEN * UNSEEN)
                s->dead[c] = 0;
            else
                s->timer[c] = 1; // Amíg ott állnak, nem jelenik meg az orruk előtt
        }
    }
    if (s->clock % 6)
        return;
    for (int m = first; m < CAMP_SLOTS; m++)
        if (s->camp[m] >= 0 && camp_distance(p, s->camp[m], NULL) > SLEEP * SLEEP)
            put_to_sleep(p, s->camp[m]);
    int16_t close[CLOSE_MAX];
    int found = find_close(p, close);
    for (int i = 0; i < 4; i++)
        choose(p, first, close, found);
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
    p->camps.timer[camp] = CAMP_RESPAWN;
    p->camps.camp[mob] = -1;
    p->camps.rest[mob] = 90;
}

static int hunters(const NetParty *p, int player)
{
    int n = 0;
    for (int m = 0; m < CAMP_SLOTS; m++)
        n += p->view.mobs[m].hp && p->minds[m].state == MOB_HUNT && p->target[m] == player;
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
// A kazamata őrei mindig együtt mozdulnak.
void camps_alert(NetParty *p, int mob, int player)
{
    if (mob >= BOSS)
        return;
    const ArenaMob *hit = &p->view.mobs[mob];
    bool wild = p->camps.camp[mob] >= 0, social = !wild || mob_social(hit->kind);
    int helpers = 0, room = CAMP_SLOTS;
    if (wild && social)
        room = pack_limit(p, player) - hunters(p, player) - (p->minds[mob].state != MOB_HUNT);
    for (int m = 0; m < CAMP_SLOTS; m++)
    {
        const ArenaMob *other = &p->view.mobs[m];
        MobBrain *mind = &p->minds[m];
        if (!other->hp || mind->state == MOB_HUNT)
            continue;
        if (m != mob && (!social || (p->camps.camp[m] >= 0) != wild
                         || (wild && (p->camps.camp[m] != p->camps.camp[mob] || room <= 0))
                         || distance2(other->x, other->y, hit->x, hit->y) > HELP * HELP))
            continue;
        room -= m != mob;
        mind->state = MOB_HUNT;
        mind->blocked = 0;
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
    kind = mob_base(kind);
    return kind == MOB_HART || kind == MOB_RIMEWOLF || kind == MOB_LYNX || kind == MOB_WOLF || kind == MOB_GOOSE
           || kind == MOB_SHADE;
}

int mob_reach(int kind)
{
    switch (mob_base(kind))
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
        fighter_hit(&p->rng, &p->enemy[j], hero, feat_lit(p, j) ? 170 : 100);
        feat_hit(p, j, i);
        if (grade_rule(p, RULE_VAMPIRE) && j < WAVE_COUNT && !feat_lit(p, j))
            fighter_heal(&p->enemy[j], p->enemy[j].stats.value[STAT_HP] / 12);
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
            if (!feat_finish(p, j))
                land(p, j);
            p->swing[j] = quick(m->kind) ? 45 : 70;
        }
        return;
    }
    if (p->swing[j])
        p->swing[j]--;
    if (p->swing[j] && j < WAVE_COUNT && m->hp * 3 < m->max_hp && grade_rule(p, RULE_RAGE))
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
    if (feat_flees(m->kind))
    {
        // Kicsit lassabb a futó koboldnál, és a fal mentén oldalra tér ki.
        int dx = m->x - v->players[target].x, dy = m->y - v->players[target].y;
        if ((v->sequence + j) % 4 && best < 160 * 160 && !step(p, j, m->x + dx, m->y + dy))
            step(p, j, m->x + (j & 1 ? dy : -dy), m->y + (j & 1 ? -dx : dx));
        return;
    }
    if (feat_hunt(p, j, target, best))
        return;
    if (v->sequence % 2)
        spread_out(p, j);
    int range = mob_reach(m->kind) - 7;
    if (best <= range * range)
    {
        mind->blocked = 0;
        if (!p->swing[j] && boss_kind(m->kind))
        {
            if (!trick_quiet(&v->live.trick))
                m->warning = m->span = hall_windup(p);
        }
        else if (!p->swing[j])
            feat_windup(p, j, target);
        return;
    }
    // A vadak gyorsak, a nagyok lassúak. A lassított minden második lépést kihagyja.
    int pace = quick(m->kind) ? 1 : giant_kind(m->kind) ? 3 : 2;
    if (pace > 1 && j < WAVE_COUNT && grade_rule(p, RULE_SWIFT))
        pace--;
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
        int who = -1, range = mind->leashed ? mob_notice(m->kind) : 380;
        int d = nearest_player(p, m->x, m->y, &who);
        if (who >= 0 && d <= range * range && p->camps.camp[j] >= 0)
        {
            // Aki már harcol, abba más tábor nem köt bele.
            if (hunters(p, who))
                range = -1;
            else if (range > ROAD_SEEN && on_road(&p->view.players[who]))
                range = ROAD_SEEN;
        }
        if (who >= 0 && range >= 0 && d <= range * range && fighter_alive(&p->heroes[who]))
            camps_alert(p, j, who);
        else if (mind->leashed)
            patrol(p, j);
    }
}
