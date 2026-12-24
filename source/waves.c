#include "waves.h"

#include "fx.h"
#include "regions.h"
#include "net_party.h"
#include "packs.h"
#include "world.h"

#define LOST (30 * 16) // Ha mindenki ennyire messze van, hazamennek

void waves_reset(NetParty *p) { p->waves = (WaveBrain){ 0 }; }

static bool there(const NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    return a->id && a->zone == p->view.zone && fighter_alive(&p->heroes[i]);
}

void waves_call(NetParty *p, int i, int kind, int arg2)
{
    WaveBrain *w = &p->waves;
    int count = arg2 & 7;
    const PlayerPacket *a = &p->view.players[i];
    if (w->count || !there(p, i) || !count || count > WAVE_MAX || !content_mob(kind) || boss_kind(kind) || indoor(a->y / 16))
        return;
    int first = camps_lend(p, count);
    if (!first)
        return;
    *w = (WaveBrain){ .first = first, .count = count, .who = i };
    static const int8_t sides[8][2] = { { 0, -10 }, { 7, -7 }, { 10, 0 }, { 7, 7 }, { 0, 10 }, { -7, 7 }, { -10, 0 }, { -7, -7 } };
    int side = rng_range(&p->rng, 0, 7), level = p->view.rewards[i].progress.level;
    for (int k = 0; k < count; k++)
    {
        int x = a->x, y = a->y;
        for (int turn = 0; turn < 8; turn++)
        {
            const int8_t *way = sides[(side + k + turn * 3) & 7];
            GroundId g = world_ground(a->x / 16 + way[0], a->y / 16 + way[1]);
            if (g == GROUND_WATER || g == GROUND_LAVA || world_prop(a->x / 16 + way[0], a->y / 16 + way[1]) != PROP_NONE)
                continue;
            x = a->x + way[0] * 16;
            y = a->y + way[1] * 16;
            break;
        }
        party_add_mob(p, first + k, kind, level, x, y);
        if (arg2 & WAVE_ELITE)
            party_elite(p, first + k);
        MobBrain *mind = &p->minds[first + k];
        mind->leashed = true;
        mind->state = MOB_HUNT;
        mind->home_x = mind->goal_x = a->x;
        mind->home_y = mind->goal_y = a->y;
        p->target[first + k] = i;
    }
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
