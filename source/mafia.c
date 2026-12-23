#include "mafia.h"

#include <stddef.h>

#include "baked.h"
#include "fx.h"
#include "net_party.h"
#include "packs.h"
#include "regions.h"

#define WAKE     (44 * 16) // Ilyen közel élednek meg, a ködön túl
#define SLEEP    (60 * 16)
#define TALK     (5 * 16)  // Aki ennyire jön, azt megvárják
#define ANGER    (13 * 16) // Innen támad, aki haragban van valakivel
#define HELP     (13 * 16) // Eddig segítenek a barátjuknak
#define PACE     3         // Negyed mező másodpercenként
#define COOL     240       // Másodperc, amíg a megvert banda összeszedi magát
#define HELP_WAIT     45        // Képkocka két segítő lövés közt

int mafia_family(int kind) { return kind >= MOB_HAND && kind <= MOB_SOCK ? kind - MOB_HAND : -1; }

const GangRoute *mafia_route(int gang)
{
    const GangRoute *all = (const GangRoute *)(baked_rests() + baked()->rest_count);
    return (unsigned)gang < GANGS && gang < baked()->route_count ? &all[gang] : NULL;
}

static int leg(const GangPoint *a) { return fx_length((a[1].x - a[0].x) * 4, (a[1].z - a[0].z) * 4); }

void mafia_spot(const GangRoute *r, int done, int *x, int *z)
{
    const GangPoint *p = (const GangPoint *)(mafia_route(0) + baked()->route_count) + r->first;
    int k = 0, size = leg(p);
    while (done > size && k < r->count - 2)
    {
        done -= size;
        size = leg(&p[++k]);
    }
    done = fx_clamp(done, 0, size);
    *x = p[k].x + (p[k + 1].x - p[k].x) * done / (size ? size : 1);
    *z = p[k].z + (p[k + 1].z - p[k].z) * done / (size ? size : 1);
}

static int distance2(int x, int y, int a, int b) { return fx_span2(x, y, a, b); }

static bool outside(const NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    return a->id && a->zone == p->view.zone && !indoor(a->y / 16);
}

static int nearest(const NetParty *p, int x, int y, int *who)
{
    int best = 1 << 30;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (outside(p, i) && distance2(p->view.players[i].x, p->view.players[i].y, x, y) < best)
        {
            best = distance2(p->view.players[i].x, p->view.players[i].y, x, y);
            if (who)
                *who = i;
        }
    return best;
}

static bool alive(const NetParty *p, int m) { return p->view.mobs[m].hp > 0; }

static int living(const NetParty *p)
{
    const MafiaView *v = &p->view.live.mafia;
    int n = 0;
    for (int m = v->first; v->gang && m < v->first + GANG_SIZE; m++)
        n += alive(p, m);
    return n;
}

static void send_home(NetParty *p)
{
    MafiaView *v = &p->view.live.mafia;
    if (!v->gang)
        return;
    for (int m = v->first; m < v->first + GANG_SIZE; m++)
        if (alive(p, m))
        {
            party_remove_mob(p, m);
            p->view.mobs[m].state = MOB_LEAVING; // Nem meghalt
        }
    camps_return(p, v->first, GANG_SIZE);
    v->gang = v->first = v->state = v->foes = 0;
}

void mafia_reset(NetParty *p, bool all)
{
    MafiaView *v = &p->view.live.mafia;
    MafiaBrain *b = &p->mafia;
    if (!all)
    {
        v->gang = v->first = v->state = v->foes = 0; // A helyeket a camps_reset már visszavette
        return;
    }
    *v = (MafiaView){ 0 };
    *b = (MafiaBrain){ 0 };
    // Szétszórva indulnak, különben mind a településén állna.
    for (int g = 0; g < GANGS && mafia_route(g); g++)
        b->done[g] = mafia_route(g)->length * (1 + g * 5 % 7) / 8;
}

bool mafia_calm(const NetParty *p, int m) { return mafia_peace(&p->view.live.mafia, m); }

void mafia_provoke(NetParty *p, int player)
{
    MafiaView *v = &p->view.live.mafia;
    if (!v->gang || v->state == GANG_BEATEN)
        return;
    if (v->state == GANG_CALM || !(v->foes >> player & 1))
        v->serial++;
    v->state = GANG_FIGHT;
    v->foes |= 1 << player;
    p->mafia.over = 0;
    for (int m = v->first; m < v->first + GANG_SIZE; m++)
        if (alive(p, m))
        {
            p->minds[m].state = MOB_HUNT;
            p->minds[m].blocked = 0;
            p->target[m] = player;
            p->swing[m] = 30 + 16 * (m - v->first); // Ne egyszerre üssenek
        }
}

void mafia_ties(NetParty *p, int player, int bits, int what)
{
    const MafiaView *v = &p->view.live.mafia;
    const PlayerPacket *a = &p->view.players[player];
    p->view.live.mafia.ties[player] = bits & 63;
    if (what == TIES_INSULT && v->gang && distance2(a->x, a->y, p->view.mobs[v->first].x, p->view.mobs[v->first].y) < ANGER * ANGER)
        mafia_provoke(p, player);
}

// Három ember ék alakban: elöl a vezér.
static void post(int x, int z, int k, int *px, int *py)
{
    static const int8_t off[GANG_SIZE][2] = { { 0, 0 }, { -17, 14 }, { 17, 14 } };
    *px = x * 16 + 8 + off[k][0];
    *py = z * 16 + 8 + off[k][1];
    GroundId g = world_ground(*px / 16, *py / 16);
    if (g == GROUND_WATER || g == GROUND_LAVA)
        *px = x * 16 + 8, *py = z * 16 + 8;
}

static void wake(NetParty *p)
{
    MafiaView *v = &p->view.live.mafia;
    int best = WAKE * WAKE, gang = -1, who = 0, x, z;
    for (int g = 0; g < GANGS && mafia_route(g); g++)
    {
        int near = 0;
        if (p->mafia.rest[g])
            continue;
        mafia_spot(mafia_route(g), p->mafia.done[g], &x, &z);
        int d = nearest(p, x * 16, z * 16, &near);
        if (d < best)
        {
            best = d;
            gang = g;
            who = near;
        }
    }
    int first = gang < 0 ? 0 : camps_lend(p, GANG_SIZE);
    if (!first)
        return;
    mafia_spot(mafia_route(gang), p->mafia.done[gang], &x, &z);
    int level = fx_clamp(p->view.rewards[who].progress.level, 4, 50);
    for (int k = 0; k < GANG_SIZE; k++)
    {
        int px, py;
        post(x, z, k, &px, &py);
        party_place_mob(p, first + k, MOB_HAND + mafia_route(gang)->family, level, px, py);
        p->minds[first + k].leashed = true;
    }
    party_elite(p, first);
    v->gang = gang + 1;
    v->first = first;
    v->state = GANG_CALM;
    v->foes = 0;
    v->serial++;
    p->mafia.stuck = p->mafia.over = 0;
}

static void stroll(NetParty *p, int g)
{
    MafiaBrain *b = &p->mafia;
    const GangRoute *r = mafia_route(g);
    int next = b->done[g] + (b->back >> g & 1 ? -PACE : PACE);
    if (next < 0 || next > r->length)
        b->back ^= 1 << g;
    b->done[g] = fx_clamp(next, 0, r->length);
}

static void guide(NetParty *p)
{
    MafiaView *v = &p->view.live.mafia;
    int g = v->gang - 1, x, z, lead = v->first;
    mafia_spot(mafia_route(g), p->mafia.done[g], &x, &z);
    if (!alive(p, lead))
        lead = alive(p, v->first + 1) ? v->first + 1 : v->first + 2;
    const ArenaMob *m = &p->view.mobs[lead];
    bool behind = distance2(m->x, m->y, x * 16 + 8, z * 16 + 8) > 44 * 44;
    bool visited = nearest(p, m->x, m->y, NULL) < TALK * TALK;
    if (!behind && !visited)
    {
        stroll(p, g);
        mafia_spot(mafia_route(g), p->mafia.done[g], &x, &z);
    }
    p->mafia.stuck = behind && !visited ? p->mafia.stuck + 1 : 0;
    for (int k = 0; k < GANG_SIZE; k++)
    {
        MobBrain *mind = &p->minds[v->first + k];
        int px, py;
        if (!alive(p, v->first + k) || mind->state != MOB_PATROL)
            continue;
        post(x, z, k, &px, &py);
        if (visited)
        {
            px = p->view.mobs[v->first + k].x;
            py = p->view.mobs[v->first + k].y;
        }
        mind->home_x = mind->goal_x = px;
        mind->home_y = mind->goal_y = py;
        mind->wait = 0;
        mind->blocked = 0;
        if (p->mafia.stuck > 20) // Fennakadt: hazafelé mindig odaér
            mind->state = MOB_RETURN;
    }
    if (p->mafia.stuck > 20)
        p->mafia.stuck = 0;
}

// Akit szeretnek, azt nem hagyják egyedül verekedni.
static void assist(NetParty *p)
{
    const MafiaView *v = &p->view.live.mafia;
    int family = mafia_route(v->gang - 1)->family;
    int m = v->first + p->mafia.shot++ % GANG_SIZE;
    const ArenaMob *me = &p->view.mobs[m];
    for (int j = 0; alive(p, m) && j < CAMP_SLOTS; j++)
    {
        int i = p->target[j];
        const ArenaMob *foe = &p->view.mobs[j];
        if ((j >= v->first && j < v->first + GANG_SIZE) || !alive(p, j) || p->minds[j].state != MOB_HUNT || mob_peaceful(foe->kind)
            || i >= NET_MAX_PLAYERS || !outside(p, i) || !(v->ties[i] >> (3 + family) & 1)
            || distance2(me->x, me->y, foe->x, foe->y) > HELP * HELP)
            continue;
        party_harm(p, i, j, 55);
        return;
    }
}

static void second(NetParty *p)
{
    MafiaView *v = &p->view.live.mafia;
    MafiaBrain *b = &p->mafia;
    for (int g = 0; g < GANGS && mafia_route(g); g++)
    {
        if (b->rest[g])
            b->rest[g]--;
        if (v->gang != g + 1)
            stroll(p, g);
    }
    // Mindenki sorra kerül a térképen. Ritkábban vált, mint ahogy a csomagok mennek.
    v->show = (v->show + 1) % GANGS;
    v->at = b->done[v->show] | (b->rest[v->show] ? 0x8000 : 0);
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (!p->view.players[i].id)
            v->ties[i] = 0;
    if (!v->gang)
    {
        wake(p);
        return;
    }
    if (v->state == GANG_BEATEN)
    {
        if (++b->over > 6)
            send_home(p);
        return;
    }
    if (!living(p))
    {
        v->state = GANG_BEATEN;
        v->serial++;
        b->rest[v->gang - 1] = COOL;
        b->over = 0;
        return;
    }
    int lead = v->first, who = 0;
    while (!alive(p, lead))
        lead++;
    const ArenaMob *m = &p->view.mobs[lead];
    if (nearest(p, m->x, m->y, &who) > SLEEP * SLEEP)
    {
        send_home(p);
        return;
    }
    if (v->state == GANG_FIGHT)
    {
        // Ha mindegyik hazafordult, vége a verekedésnek. Az élők közben meggyógyulnak.
        bool busy = false;
        for (int k = v->first; k < v->first + GANG_SIZE; k++)
            busy |= alive(p, k) && p->minds[k].state != MOB_PATROL;
        b->over = busy ? 0 : b->over + 1;
        if (b->over > 5)
        {
            v->state = GANG_CALM;
            v->foes = 0;
            v->serial++;
        }
        return;
    }
    int family = mafia_route(v->gang - 1)->family;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &p->view.players[i];
        if (outside(p, i) && v->ties[i] >> family & 1 && fighter_alive(&p->heroes[i]) && !party_aloft(p, i)
            && distance2(a->x, a->y, m->x, m->y) < ANGER * ANGER && !sanctuary(habitat(a->x / 16, a->y / 16))
            && !party_in_fight(p, i)) // Aki már harcol, abba nem kötnek bele
        {
            mafia_provoke(p, i);
            return;
        }
    }
    guide(p);
}

void mafia_tick(NetParty *p)
{
    if (!baked()->route_count)
        return;
    const MafiaView *v = &p->view.live.mafia;
    if (++p->mafia.clock >= COMBAT_FPS)
    {
        p->mafia.clock = 0;
        second(p);
    }
    if (v->gang && v->state == GANG_CALM && p->mafia.clock % HELP_WAIT == 7)
        assist(p);
}
