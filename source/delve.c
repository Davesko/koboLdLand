#include "delve.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "fx.h"
#include "maps.h"
#include "net_party.h"
#include "packs.h"
#include "world.h"

#define PACK_SLOTS  3 // Innen az őrcsapatok helyei, előtte a boss és a segítői
#define NEAR_BOSS   (32 * 16)
#define NEAR_PACK   (30 * 16)
#define HIDDEN      (20 * 16) // Ezen túl a falak nélkül sem látszik
#define HEAL_WAIT   240
#define RAIN_WAIT   360
#define BOSS_TAG    1024 // + terem. A csapatoké: terem * 16 + csapat * 4 + hányadik

enum { ROLE_TOUGH, ROLE_FIGHTER, ROLE_SHOOTER, ROLE_HEALER };

static const uint8_t crews[HALL_COUNT][4] = {
    { MOB_CROCODILE, MOB_PUFFER, MOB_SPORE, MOB_CAULDRON },
    { MOB_LAVA_GIANT, MOB_REEF_CRAB, MOB_EMBER, MOB_CAULDRON },
    { MOB_WARDEN_ICE, MOB_LYNX, MOB_FROST, MOB_CANDLE },
    { MOB_BEAR, MOB_SHADE, MOB_OWL, MOB_CANDLE },
    { MOB_LAVA_GIANT, MOB_MAGMA, MOB_EMBER, MOB_CANDLE },
    { MOB_BEAR, MOB_STUMP, MOB_LANTERN, MOB_EYE },
    { MOB_SCRAP, MOB_BONES, MOB_SLIME, MOB_MUG },
    { MOB_BONES, MOB_GOOSE, MOB_SQUIRREL, MOB_MUG },
    { MOB_WARDEN_ICE, MOB_BONES, MOB_FROST, MOB_KEG },
    { MOB_MUMMY, MOB_BAT, MOB_WISP, MOB_LANTERN },
    { MOB_CACTUS, MOB_SCORPION, MOB_VULTURE, MOB_JELLY },
    { MOB_STUB, MOB_SHARD, MOB_WISP, MOB_DREAMSHEEP },
};

int hall_crew(int hall, int role) { return crews[hall][role]; }

static DelveRun *running(NetParty *p) { return &p->delve.runs[dungeon(p->area) - 1]; }
static int alive_hall(const NetParty *p) { return dungeon(p->area) - 1; }

static bool present(const NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    return a->id && a->zone == p->view.zone && habitat(a->x / 16, a->y / 16) == p->area;
}

static bool close_to(int hall, int room, int x, int z, int rim)
{
    const DelveRoom *r = delve_room(hall, room);
    x = x / 16 - hall * HALL_PITCH;
    z = z / 16 - HALL_TOP;
    return r && x >= r->x - rim && x < r->x + r->w + rim && z >= r->z - rim && z < r->z + r->h + rim;
}

void delve_focus(const HostPacket *v, int *x, int *z)
{
    const DelveView *d = &v->live.delve;
    *x = *z = 0;
    if (!d->hall || !d->room)
        return;
    delve_center(d->hall - 1, d->room - 1, x, z);
    *x *= 16;
    *z *= 16;
}

// --- Kié a hely ----------------------------------------------------------------

bool delve_mob(const NetParty *p, int m) { return m < CAMP_SLOTS && p->camps.camp[m] == CAMP_HALL; }
bool delve_boss(const NetParty *p, int m) { return m == 0 && delve_mob(p, m); }

bool delve_mates(const NetParty *p, int m, int o)
{
    return delve_mob(p, m) && delve_mob(p, o) && p->delve.tag[m] >> 2 == p->delve.tag[o] >> 2;
}

bool delve_faces(const NetParty *p, int m, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    return present(p, i) && close_to(alive_hall(p), p->delve.tag[m] - BOSS_TAG, a->x, a->y, 3);
}

bool delve_with(const NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    return p->view.live.delve.room && present(p, i) && close_to(alive_hall(p), p->view.live.delve.room - 1, a->x, a->y, 3);
}

static void release(NetParty *p, int m)
{
    if (!delve_mob(p, m))
        return;
    party_remove_mob(p, m);
    p->camps.camp[m] = -1;
}

static void own(NetParty *p, int m, int tag)
{
    p->camps.camp[m] = CAMP_HALL;
    p->delve.tag[m] = tag;
    p->delve.leg[m] = 0;
    p->delve.aid[m] = HEAL_WAIT / 2;
    p->minds[m].leashed = true;
    grades_mob(p, m);
}

// --- Az állás ------------------------------------------------------------------

static unsigned open_gates(int hall, const DelveRun *run)
{
    unsigned open = run->broken;
    bool all = true;
    const DelveRoom *r;
    for (int i = 0; (r = delve_room(hall, i)); i++)
        all &= r->kind != DELVE_MINI || run->done >> i & 1;
    for (int i = 0; (r = delve_room(hall, i)); i++)
        if (r->key == DELVE_ALL ? all : r->key < DELVE_ALL && run->done >> r->key & 1)
            open |= 1 << i;
    return open;
}

static int tally(int hall, const DelveRun *run)
{
    int state = 0;
    const DelveRoom *r;
    for (int i = 0; run->mode && (r = delve_room(hall, i)); i++)
        if (run->done >> i & 1)
            state += r->kind == DELVE_MINI ? 1 : r->kind == DELVE_MAIN ? DELVE_WON : 0;
    return state | (run->mode ? DELVE_BEGUN : 0) | (run->mode == TRIAL_GROUP ? DELVE_GROUP : 0);
}

static void show(NetParty *p)
{
    DelveView *d = &p->view.live.delve;
    for (int k = 0; k < HALL_COUNT; k++)
        d->state[k] = tally(k, &p->delve.runs[k]);
    if (p->area < 0)
        return;
    const DelveRun *run = running(p);
    d->hall = alive_hall(p) + 1;
    d->check = run->check;
    d->seen = run->seen;
    d->done = run->done;
    d->looted = run->looted;
    d->open = open_gates(alive_hall(p), run);
    delve_open(alive_hall(p), d->open);
}

// Vége a harcnak vagy a feladatnak: a terem közepe már nem számít.
static void unfocus(NetParty *p)
{
    DelveView *d = &p->view.live.delve;
    if (p->view.trial.mode == TRIAL_GROUP && !p->view.trial.rage && d->boss)
        p->enemy[0].stats.value[STAT_ATTACK] /= 3; // A bőszülése is elmúlik
    d->room = d->boss = d->phase = 0;
    p->view.hall = (HallView){ 0 };
    p->blow = p->calls = 0;
    p->delve.rain = 0;
    tricks_reset(p);
    trial_begin(p);
    release(p, 1);
    release(p, 2);
}

static void clear_mobs(NetParty *p)
{
    unfocus(p);
    for (int m = 0; m < CAMP_SLOTS; m++)
        release(p, m);
}

static void start(NetParty *p, int mode)
{
    DelveRun *run = running(p);
    if (!run->mode || (p->wish && (p->wish != run->grade || p->wish_seed != run->seed)))
        *run = (DelveRun){ .mode = mode, .grade = p->wish, .seed = p->wish_seed, .seen = 1 };
    p->wish = run->grade;
    p->wish_seed = run->seed;
    p->view.trial = (TrialView){ .mode = run->mode };
    grades_enter(p);
    run->grade = p->view.live.grade.grade;
    const DelveRoom *r;
    p->view.wave = 0;
    for (int i = 0; (r = delve_room(alive_hall(p), i)); i++)
        if (r->kind == DELVE_MAIN && run->done >> i & 1)
            p->view.wave = 3;
}

void delve_enter(NetParty *p, int guide, int mode)
{
    p->delve.guide = guide;
    p->view.live.delve = (DelveView){ 0 };
    start(p, mode);
    unfocus(p);
    show(p);
}

void delve_leave(NetParty *p)
{
    clear_mobs(p);
    p->view.live.delve = (DelveView){ 0 };
    p->area = -1; // Már csak az állások látszanak
    show(p);
}

// --- Ellenfelek ----------------------------------------------------------------

// A történetben a dungeon szintje számít, a csapaté a vezetőjéhez is felnő.
static int level_of(const NetParty *p, int more)
{
    int hall = alive_hall(p), level = hall_level(hall), mine = p->view.rewards[p->delve.guide].progress.level;
    if (map_live(&p->view.live.grade))
        return maps_level(p, more >= 2);
    if (p->view.trial.mode == TRIAL_GROUP)
        level = (mine > level ? mine : level) + 1 + more;
    else // [ELDÖNTVE] A Záróra és az alvilág urai az Egyéni változatban 10 szinttel gyengébbek.
        level += more >= 2 && hall >= hall_index(MOB_CLOSING) ? -10 : more - 2;
    return fx_clamp(level, 1, LEVEL_MAX);
}

static int nearest(const NetParty *p, int x, int z, int *who)
{
    int best = 1 << 30;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        int d = present(p, i) ? fx_span2(p->view.players[i].x, p->view.players[i].y, x, z) : 1 << 30;
        if (d < best)
        {
            best = d;
            *who = i;
        }
    }
    return best;
}

// Látja-e valaki most ezt a helyet?
static bool watched(const NetParty *p, int x, int z)
{
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &p->view.players[i];
        if (present(p, i) && fx_span2(a->x, a->y, x, z) < HIDDEN * HIDDEN && delve_clear(a->x, a->y, x, z))
            return true;
    }
    return false;
}

static void place_boss(NetParty *p, int room)
{
    int hall = alive_hall(p), n = delve_mini(hall, room), x, z;
    const GradeView *g = &p->view.live.grade;
    delve_center(hall, room, &x, &z);
    if (map_live(g))
        maps_lord(p, x * 16, z * 16 - 32);
    else
    {
        party_place_mob(p, 0, hall_boss(hall), level_of(p, 2), x * 16, z * 16 - 32);
        int hp = fx_clamp(p->enemy[0].hp * trial_health(p, hall) / 100, 1, 60000);
        p->enemy[0].stats.value[STAT_HP] = p->enemy[0].hp = hp;
    }
    if (n >= 0) // A kisboss fele akkora életű, és kicsit gyengébben üt
    {
        p->view.mobs[0].kind = mini_boss(hall, n);
        p->enemy[0].hp = p->enemy[0].stats.value[STAT_HP] = p->enemy[0].hp / 2 + 1;
        p->enemy[0].stats.value[STAT_ATTACK] = p->enemy[0].stats.value[STAT_ATTACK] * 17 / 20;
    }
    p->view.mobs[0].hp = p->view.mobs[0].max_hp = p->enemy[0].hp;
    own(p, 0, BOSS_TAG + room);
}

// A legközelebbi élő boss áll a termében. Harc közben nem cserél.
static void wake_boss(NetParty *p)
{
    int hall = alive_hall(p), best = NEAR_BOSS * NEAR_BOSS, found = -1, who = 0;
    const DelveRoom *r;
    if (p->view.live.delve.boss || (!delve_mob(p, 0) && !camps_free(p, 0)))
        return;
    for (int i = 0; (r = delve_room(hall, i)); i++)
    {
        int x, z;
        if ((r->kind != DELVE_MINI && r->kind != DELVE_MAIN) || running(p)->done >> i & 1)
            continue;
        delve_center(hall, i, &x, &z);
        int d = nearest(p, x * 16, z * 16, &who);
        if (d < best)
        {
            best = d;
            found = i;
        }
    }
    if (found < 0 || (delve_mob(p, 0) && p->delve.tag[0] == BOSS_TAG + found))
        return;
    if (delve_mob(p, 0) && (p->minds[0].state != MOB_PATROL || watched(p, p->view.mobs[0].x, p->view.mobs[0].y)))
        return;
    release(p, 0);
    place_boss(p, found);
}

static bool patrolling(const DelveRoom *r, int pack) { return r->extra & PATROL && pack == delve_packs(r) - 1; }

static int pack_size(int hall, const DelveRoom *r, int pack)
{
    if (patrolling(r, pack))
        return 2;
    if (delve_packs(r) - (r->extra & PATROL ? 1 : 0) == 1)
        return hall_level(hall) < 15 ? 3 : 4;
    return hall_level(hall) < 15 && pack ? 2 : 3;
}

static int role_of(const DelveRoom *r, int pack, int k, int size)
{
    static const uint8_t two[2] = { ROLE_FIGHTER, ROLE_SHOOTER };
    static const uint8_t three[2][3] = { { ROLE_TOUGH, ROLE_SHOOTER, ROLE_FIGHTER }, { ROLE_FIGHTER, ROLE_SHOOTER, ROLE_HEALER } };
    if (patrolling(r, pack) || size == 2)
        return two[k];
    return size == 3 ? three[pack & 1][k] : k;
}

static void pack_place(int hall, int room, int pack, int *x, int *z)
{
    const DelveRoom *r = delve_room(hall, room);
    delve_center(hall, room, x, z);
    int still = delve_packs(r) - (r->extra & PATROL ? 1 : 0);
    *x *= 16;
    *z *= 16;
    if (patrolling(r, pack))
        *z += r->h * 16 / 2 - 48;
    else if (still > 1 && r->w >= r->h)
        *x += (pack ? 1 : -1) * r->w * 16 / 4;
    else if (still > 1)
        *z += (pack ? 1 : -1) * r->h * 16 / 4;
}

static void place_member(NetParty *p, int m, int room, int pack, int k)
{
    static const int8_t spread[4][2] = { { 0, -14 }, { -24, 6 }, { 24, 6 }, { 0, 24 } };
    int hall = alive_hall(p), x, z;
    const DelveRoom *r = delve_room(hall, room);
    const GradeView *g = &p->view.live.grade;
    int size = pack_size(hall, r, pack), role = role_of(r, pack, k, size);
    int kind = map_live(g) && role != ROLE_HEALER ? map_guard(g->rules[1], room & 1, role) : crews[hall][role];
    pack_place(hall, room, pack, &x, &z);
    party_place_mob(p, m, kind, level_of(p, room * 2 >= delve_room_count(hall)), x + spread[k][0], z + spread[k][1]);
    Fighter *f = &p->enemy[m];
    if (!giant_kind(kind) && role != ROLE_FIGHTER)
    {
        f->hp = f->hp * (role == ROLE_TOUGH ? 140 : 75) / 100 + 1;
        f->stats.value[STAT_HP] = p->view.mobs[m].hp = p->view.mobs[m].max_hp = f->hp;
    }
    own(p, m, room * 16 + pack * 4 + k);
    p->minds[m].wait = rng_range(&p->rng, 20, 160);
}

static bool pack_calm(const NetParty *p, int tag)
{
    for (int m = PACK_SLOTS; m < DELVE_SLOTS; m++)
        if (delve_mob(p, m) && p->delve.tag[m] >> 2 == tag >> 2 && p->minds[m].state != MOB_PATROL)
            return false;
    return true;
}

static bool pack_awake(const NetParty *p, int tag)
{
    for (int m = PACK_SLOTS; m < DELVE_SLOTS; m++)
        if (delve_mob(p, m) && p->delve.tag[m] >> 2 == tag >> 2)
            return true;
    return false;
}

// Kinek kell átadnia a helyét egy d távolságú csapatnak: a legtávolabbi nyugodt, akit nem látni.
static int laziest(const NetParty *p, int d)
{
    int worst = -1, far = d, who = 0;
    for (int m = PACK_SLOTS; m < DELVE_SLOTS; m++)
    {
        const ArenaMob *a = &p->view.mobs[m];
        int away = delve_mob(p, m) && a->hp ? nearest(p, a->x, a->y, &who) : 0;
        if (away > far && pack_calm(p, p->delve.tag[m]) && !watched(p, a->x, a->y))
        {
            far = away;
            worst = p->delve.tag[m];
        }
    }
    return worst;
}

static void wake_packs(NetParty *p)
{
    int hall = alive_hall(p), best = NEAR_PACK * NEAR_PACK, tag = -1, need = 0, room, who = 0;
    const DelveRoom *r;
    const DelveRun *run = running(p);
    for (int i = 0; (r = delve_room(hall, i)); i++)
        for (int pack = 0; pack < delve_packs(r); pack++)
        {
            int size = pack_size(hall, r, pack), dead = run->dead[i] >> pack * 4 & 15, x, z;
            if (dead == (1 << size) - 1 || pack_awake(p, i * 16 + pack * 4))
                continue;
            pack_place(hall, i, pack, &x, &z);
            int d = nearest(p, x, z, &who);
            if (d >= best)
                continue;
            best = d;
            tag = i * 16 + pack * 4;
            need = size - __builtin_popcount(dead);
        }
    if (tag < 0)
        return;
    for (;;)
    {
        room = 0;
        for (int m = PACK_SLOTS; m < DELVE_SLOTS; m++)
            room += camps_free(p, m);
        if (room >= need)
            break;
        int worst = laziest(p, best);
        if (worst < 0)
            return;
        for (int m = PACK_SLOTS; m < DELVE_SLOTS; m++)
            if (delve_mob(p, m) && p->delve.tag[m] >> 2 == worst >> 2)
                release(p, m);
    }
    for (int m = PACK_SLOTS, k = 0; k < 4; k++)
    {
        r = delve_room(hall, tag / 16);
        int pack = tag / 4 & 3;
        if (k >= pack_size(hall, r, pack) || run->dead[tag / 16] >> (pack * 4 + k) & 1)
            continue;
        while (m < DELVE_SLOTS && !camps_free(p, m))
            m++;
        if (m < DELVE_SLOTS)
            place_member(p, m, tag / 16, pack, k);
    }
}

// A járőr a terme közepe, a kapuja és a folyosó kanyara közt sétál.
bool delve_walk(NetParty *p, int m)
{
    if (!delve_mob(p, m))
        return false;
    if (p->delve.tag[m] >= BOSS_TAG)
        return true; // A bossok a helyükön várnak
    int hall = alive_hall(p), room = p->delve.tag[m] / 16, x, z;
    const DelveRoom *r = delve_room(hall, room);
    if (!patrolling(r, p->delve.tag[m] / 4 & 3))
        return false;
    MobBrain *mind = &p->minds[m];
    bool across, open = !r->key || p->view.live.delve.open >> room & 1;
    int leg = p->delve.leg[m]++ & 3;
    if (!open || !leg)
        delve_center(hall, room, &x, &z);
    else if (leg == 2)
        delve_bend(hall, room, &x, &z);
    else
        delve_gate(hall, room, &x, &z, &across);
    mind->goal_x = x * 16 + (p->delve.tag[m] & 3) * 14 - 6;
    mind->goal_y = z * 16 + (p->delve.tag[m] & 3) * 10 - 4;
    mind->wait = 50;
    return true;
}

static void healers(NetParty *p)
{
    for (int m = PACK_SLOTS; m < DELVE_SLOTS; m++)
    {
        const ArenaMob *a = &p->view.mobs[m];
        if (!delve_mob(p, m) || !a->hp || p->minds[m].state != MOB_HUNT || !fighter_can_act(&p->enemy[m]))
            continue;
        int tag = p->delve.tag[m];
        const DelveRoom *r = delve_room(alive_hall(p), tag / 16);
        if (role_of(r, tag / 4 & 3, tag & 3, pack_size(alive_hall(p), r, tag / 4 & 3)) != ROLE_HEALER)
            continue;
        if (p->delve.aid[m] && --p->delve.aid[m])
            continue;
        int worst = 90, who = -1;
        for (int o = PACK_SLOTS; o < DELVE_SLOTS; o++)
        {
            const ArenaMob *b = &p->view.mobs[o];
            if (b->hp && delve_mates(p, m, o) && b->hp * 100 / b->max_hp < worst)
            {
                worst = b->hp * 100 / b->max_hp;
                who = o;
            }
        }
        if (who < 0)
            continue;
        fighter_heal(&p->enemy[who], p->view.mobs[who].max_hp * 15 / 100);
        p->delve.aid[m] = HEAL_WAIT;
    }
}

// --- Harc és feladat -----------------------------------------------------------

static void fight(NetParty *p)
{
    DelveView *d = &p->view.live.delve;
    ArenaMob *m = &p->view.mobs[0];
    if (!delve_boss(p, 0) || !m->hp)
    {
        if (d->boss) // Eltűnt a helyéről
        {
            unfocus(p);
            p->view.wave = 0;
        }
        return;
    }
    int room = p->delve.tag[0] - BOSS_TAG;
    bool main = boss_kind(m->kind), on = p->minds[0].state == MOB_HUNT;
    if (on && !d->boss)
    {
        unfocus(p);
        d->boss = d->room = room + 1;
        p->view.wave = main ? 2 : 0;
    }
    else if (!on && d->boss)
    {
        unfocus(p);
        p->view.wave = 0;
    }
    if (!d->boss || !main)
        return;
    d->phase = m->hp * 10 <= m->max_hp * 3 ? 2 : m->hp * 10 <= m->max_hp * 6 ? 1 : d->phase;
    tricks_tick(p);
    // Az utolsó szakaszban a mennyezet is hullik.
    if (d->phase < 2 || ++p->delve.rain < RAIN_WAIT)
        return;
    p->delve.rain = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (delve_with(p, i) && fighter_alive(&p->heroes[i]) && !trial_held(p, i))
            zone_add(p, ZONE_FUSE, p->view.players[i].x, p->view.players[i].y, 30, 72, 0);
}

int delve_goal(const HostPacket *v, int hall, int room)
{
    int n = 0;
    const GradeView *g = &v->live.grade;
    for (int i = 0; i < room; i++)
        n += delve_room(hall, i)->kind == DELVE_GOAL;
    int goal = map_live(g) ? map_goal(g->rules[1], n & 1) : hall_goal(hall, n & 1);
    return goal ? goal : hall_goal(hall, 0);
}

static void goals(NetParty *p)
{
    DelveView *d = &p->view.live.delve;
    DelveRun *run = running(p);
    int hall = alive_hall(p);
    if (d->boss)
        return;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &p->view.players[i];
        if (!present(p, i) || (d->room && delve_with(p, i) && !(run->done >> (d->room - 1) & 1)))
            continue;
        int room = delve_room_at(a->x / 16, a->y / 16);
        const DelveRoom *r = room < 0 ? NULL : delve_room(hall, room);
        if (!r || r->kind != DELVE_GOAL || run->done >> room & 1)
            continue;
        bool busy = false; // Amíg a régiben van valaki, az marad
        for (int k = 0; k < NET_MAX_PLAYERS; k++)
            busy |= d->room && delve_with(p, k);
        if (busy)
            break;
        d->room = room + 1;
        hall_begin(p, delve_goal(&p->view, alive_hall(p), room));
    }
    if (!d->room)
        return;
    bool any = false;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        any |= delve_with(p, i) && fighter_alive(&p->heroes[i]);
    if (!any)
    {
        d->room = 0;
        p->view.hall = (HallView){ 0 };
    }
    else if (hall_tick(p))
    {
        run->done |= 1 << (d->room - 1);
        d->room = 0;
        p->view.hall = (HallView){ 0 };
    }
}

static void traps(NetParty *p)
{
    int hall = alive_hall(p);
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &p->view.players[i];
        if (p->delve.hurt[i])
            p->delve.hurt[i]--;
        if (p->delve.hurt[i] || !present(p, i) || !fighter_alive(&p->heroes[i]))
            continue;
        int room = delve_room_at(a->x / 16, a->y / 16);
        int trap = room < 0 ? TRAP_NONE : delve_trap(delve_room(hall, room));
        if (!trap || !trap_hits(hall, room, p->view.sequence, a->x, a->y))
            continue;
        p->delve.hurt[i] = 50;
        if (party_scald(p, i, trap_pain(trap)) && trap == TRAP_CRUMBLE)
            party_ail(p, i, STATUS_SLOW, 40, 90);
    }
}

void delve_tick(NetParty *p, int guide)
{
    DelveRun *run = running(p);
    int hall = alive_hall(p);
    p->delve.guide = guide;
    if (p->regrade)
    {
        int mode = run->mode;
        clear_mobs(p);
        *run = (DelveRun){ 0 };
        start(p, mode);
    }
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &p->view.players[i];
        int room = present(p, i) ? delve_room_at(a->x / 16, a->y / 16) : -1;
        if (room >= 0 && dungeon(p->area) - 1 == hall)
            run->seen |= 1 << room;
    }
    show(p);
    if (++p->delve.clock % 6 == 0 && hall_present(p))
    {
        wake_boss(p);
        wake_packs(p);
    }
    fight(p);
    goals(p);
    traps(p);
    healers(p);
    show(p);
}

// Kétszer segítséget hív, és amíg az él, a főboss nem sebezhető.
static void call_guards(NetParty *p)
{
    HostPacket *v = &p->view;
    ArenaMob *m = &v->mobs[0];
    if (m->kind >= MOB_TOLLMAN && p->calls < v->live.delve.phase)
    {
        ++p->calls;
        for (int k = 1; k < PACK_SLOTS; k++)
        {
            if (!camps_free(p, k) && !delve_mob(p, k))
                continue;
            if (map_live(&v->live.grade))
                maps_guard(p, k, m->x + (k == 1 ? -48 : 48), m->y);
            else
                party_add_mob(p, k, crews[alive_hall(p)][k], m->level, m->x + (k == 1 ? -48 : 48), m->y);
            own(p, k, p->delve.tag[0]);
            p->minds[k].state = MOB_HUNT;
        }
    }
    v->hall.shield = v->mobs[1].hp || v->mobs[2].hp;
    if (v->hall.shield || p->tough)
        p->enemy[0].statuses[STATUS_GUARD] = (StatusEffect){ v->hall.shield ? 100 : p->tough, 2 };
}

void delve_settle(NetParty *p)
{
    if (delve_boss(p, 0) && p->view.live.delve.boss && p->view.mobs[0].hp && boss_kind(p->view.mobs[0].kind))
        call_guards(p);
}

void delve_killed(NetParty *p, int m)
{
    if (!delve_mob(p, m))
        return;
    DelveRun *run = running(p);
    int tag = p->delve.tag[m];
    p->camps.camp[m] = -1;
    p->camps.rest[m] = 90; // A gépek még kirajzolják
    if (tag < BOSS_TAG)
    {
        run->dead[tag / 16] |= 1 << (tag & 15);
        return;
    }
    if (m)
        return;
    int room = tag - BOSS_TAG;
    run->done |= 1 << room;
    run->check = room;
    p->view.live.delve.boss = 0; // A bőszülése már senkit nem érdekel
    unfocus(p);
    p->view.wave = delve_room(alive_hall(p), room)->kind == DELVE_MAIN ? 3 : 0;
    show(p);
}

// --- Ládák, repedt falak, új menet ---------------------------------------------

static void treasure(NetParty *p, int room)
{
    bool group = p->view.trial.mode == TRIAL_GROUP;
    int hall = alive_hall(p), level = hall_level(hall);
    int rarity = RARITY_RARE + (group || delve_room(hall, room)->kind == DELVE_SECRET);
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        NetReward *r = &p->view.rewards[i];
        Item item;
        if (!present(p, i))
            continue;
        r->garas = fx_clamp(r->garas + 30 + level * 6, 0, GARAS_MAX);
        if (!loot_roll(&p->rng, content_mob(MOB_MINE_BRUTE), level, r->progress.class_id, &item))
            continue;
        item_make(&p->rng, item.base_id, rarity, level, &item);
        party_give(p, i, &item);
    }
}

void delve_act(NetParty *p, int i, int op, int what)
{
    const PlayerPacket *a = &p->view.players[i];
    if (op == DELVE_NEW)
    {
        // Csak ha senki nincs bent, és a kérő a kapujában áll.
        if ((unsigned)what >= HALL_COUNT)
            return;
        const Passage *g = &gates[HALL_GATE + 2 * what];
        for (int k = 0; k < NET_MAX_PLAYERS; k++)
            if (p->view.players[k].id && delve_hall(p->view.players[k].x / 16, p->view.players[k].y / 16) == what)
                return;
        if (fx_span2(a->x, a->y, g->x * 16, g->z * 16) > 64 * 64)
            return;
        if (alive_hall(p) == what && p->area >= 0)
            clear_mobs(p);
        p->delve.runs[what] = (DelveRun){ 0 };
        show(p);
        return;
    }
    if (p->area < 0 || !present(p, i) || !fighter_alive(&p->heroes[i]) || (unsigned)what >= DELVE_ROOMS)
        return;
    DelveRun *run = running(p);
    int hall = alive_hall(p), x, z;
    bool across;
    const DelveRoom *r = delve_room(hall, what);
    if (!r)
        return;
    if (op == DELVE_BREAK && r->key == DELVE_CRACK)
    {
        delve_gate(hall, what, &x, &z, &across);
        if (fx_span2(a->x, a->y, x * 16, z * 16) <= 56 * 56)
            run->broken |= 1 << what;
        show(p);
    }
    else if (op == DELVE_CHEST && delve_has_chest(r) && !(run->looted >> what & 1))
    {
        delve_chest(hall, what, &x, &z);
        if (fx_span2(a->x, a->y, x * 16 + 8, z * 16 + 8) > 48 * 48
            || (r->kind != DELVE_SECRET && !(tally(hall, run) & (DELVE_BOSSES | DELVE_WON))))
            return;
        run->looted |= 1 << what;
        show(p);
        treasure(p, what);
    }
}
