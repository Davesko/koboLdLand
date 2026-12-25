#include "waves.h"

#include "fx.h"
#include "regions.h"
#include "net_party.h"
#include "packs.h"
#include "world.h"

#define STRAY (20 * 16) // Aki ennyire lemaradt, azt a játékos sem látja már
#define LOST (30 * 16) // Ha mindenki ennyire messze van, hazamennek

void waves_reset(NetParty *p) { p->waves = (WaveBrain){ 0 }; }

static bool there(const NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    return a->id && a->zone == p->view.zone && fighter_alive(&p->heroes[i]);
}

// Szárazon ide tud-e jönni onnan, és ott megállhat-e.
static bool clear_way(int x, int z, int dx, int dz)
{
    for (int k = 1; k <= 10; k++)
    {
        GroundId g = world_ground(x + dx * k / 10, z + dz * k / 10);
        if (g == GROUND_WATER || g == GROUND_LAVA)
            return false;
    }
    return world_prop(x + dx, z + dz) == PROP_NONE;
}

// Honnan rohanjon a játékosra: tíz mezőről, ha onnan ide is ér, szűk helyen közelebbről.
static void from_where(const PlayerPacket *a, int side, int *x, int *y)
{
    static const int8_t sides[8][2] = { { 0, -10 }, { 7, -7 }, { 10, 0 }, { 7, 7 }, { 0, 10 }, { -7, 7 }, { -10, 0 }, { -7, -7 } };
    *x = a->x;
    *y = a->y;
    for (int turn = 0; turn < 24; turn++)
    {
        const int8_t *way = sides[(side + turn * 3) & 7];
        int far = 3 - turn / 8;
        if (!clear_way(a->x / 16, a->y / 16, way[0] * far / 3, way[1] * far / 3))
            continue;
        *x = a->x + way[0] * far / 3 * 16;
        *y = a->y + way[1] * far / 3 * 16;
        return;
    }
}

void waves_call(NetParty *p, int i, int kind, int arg2)
{
    WaveBrain *w = &p->waves;
    int count = arg2 & 7;
    const PlayerPacket *a = &p->view.players[i];
    if (w->count || !there(p, i) || !count || count > WAVE_MAX || !content_mob(kind) || boss_kind(kind) || indoor(a->y / 16))
        return;
    // Ha egy esemény, egy banda és a társak dungeonje mindent lefoglal, kevesebben jönnek,
    // de jönnek: aki védekezik, az nem várhat hiába.
    int first = 0;
    while (count && !(first = camps_take(p, count)))
        count--;
    if (!first)
        return;
    *w = (WaveBrain){ .first = first, .count = count, .who = i };
    int side = rng_range(&p->rng, 0, 7), level = fx_clamp(p->view.rewards[i].progress.level - (arg2 >> 3 & 15) * WAVE_EASE, 1, 255);
    for (int k = 0; k < count; k++)
    {
        int x, y;
        from_where(a, side + k, &x, &y);
        party_add_mob(p, first + k, kind, level, x, y);
        if (arg2 & WAVE_ELITE)
            party_elite(p, first + k);
        MobBrain *mind = &p->minds[first + k];
        mind->leashed = false; // Hívásra jött: nem adja fel, és nem megy haza
        mind->state = MOB_HUNT;
        mind->home_x = mind->goal_x = a->x;
        mind->home_y = mind->goal_y = a->y;
        p->target[first + k] = i;
    }
}

// Aki elakadt vagy lemaradt, az másfelől jön újra: a hullám nem fogyhat el félúton.
static void rejoin(NetParty *p, int m, int who)
{
    ArenaMob *mob = &p->view.mobs[m];
    MobBrain *mind = &p->minds[m];
    const PlayerPacket *a = &p->view.players[who];
    if (!there(p, who))
        return;
    int far = fx_span2(a->x, a->y, mob->x, mob->y);
    if (mind->state != MOB_HUNT)
        mind->state = MOB_HUNT;
    if (far >= LOST * LOST || (far < STRAY * STRAY && mind->blocked < 120 && mind->tries < 8))
        return;
    int x, y;
    from_where(a, m + p->view.sequence, &x, &y);
    mob->x = x;
    mob->y = y;
    mind->blocked = mind->tries = mind->detour = 0;
}

void waves_tick(NetParty *p)
{
    WaveBrain *w = &p->waves;
    if (!w->count)
        return;
    int living = 0;
    bool seen = false;
    for (int m = w->first; m < w->first + w->count; m++)
    {
        const ArenaMob *mob = &p->view.mobs[m];
        if (!mob->hp)
            continue;
        living++;
        rejoin(p, m, w->who);
        for (int i = 0; i < NET_MAX_PLAYERS; i++)
            seen |= there(p, i) && fx_span2(p->view.players[i].x, p->view.players[i].y, mob->x, mob->y) < LOST * LOST;
    }
    if (living && seen)
    {
        w->rest = 90;
        return;
    }
    if (living)
        for (int m = w->first; m < w->first + w->count; m++)
        {
            party_remove_mob(p, m);
            p->view.mobs[m].state = MOB_LEAVING;
        }
    else if (w->rest && --w->rest)
        return;
    camps_return(p, w->first, w->count);
    waves_reset(p);
}
