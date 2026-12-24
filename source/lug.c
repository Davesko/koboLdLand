#include "lug.h"

#include <stddef.h>

static int load = -1; // Akit viszek

static int dist2(const PlayerPacket *a, const PlayerPacket *b)
{
    int x = a->x - b->x, z = a->y - b->y;
    // A világ két vége közt a négyzet túlcsordulna.
    return x > 4000 || x < -4000 || z > 4000 || z < -4000 ? 1 << 30 : x * x + z * z;
}

static bool here(const HostPacket *v, int i)
{
    return v->players[i].id && v->players[i].zone == v->zone && v->rewards[i].progress.level;
}

bool lug_fallen(const HostPacket *v, int i) { return here(v, i) && !v->rewards[i].hp; }

int lug_carrier(const HostPacket *v, int i)
{
    if (!lug_fallen(v, i))
        return -1;
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
        if (k != i && here(v, k) && v->rewards[k].hp && (v->players[k].work & WORK_MASK) == WORK_LUG + i
            && dist2(&v->players[k], &v->players[i]) <= LUG_LEASH * LUG_LEASH)
            return k;
    return -1;
}

int lug_reach(const HostPacket *v, int local)
{
    int found = -1, best = LUG_REACH * LUG_REACH + 1;
    if (!here(v, local) || !v->rewards[local].hp || v->trial.captive == local + 1)
        return -1;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        int d = dist2(&v->players[i], &v->players[local]);
        if (i != local && lug_fallen(v, i) && lug_carrier(v, i) < 0 && d < best)
        {
            best = d;
            found = i;
        }
    }
    return found;
}

void lug_update(const HostPacket *v, int local, bool busy)
{
    if (load < 0)
        return;
    int other = lug_carrier(v, load);
    if (!lug_fallen(v, load) || !here(v, local) || !v->rewards[local].hp || v->trial.captive == local + 1
        || (other >= 0 && other < local) // Ketten kapták fel egyszerre
        || busy || dist2(&v->players[load], &v->players[local]) > LUG_LEASH * LUG_LEASH)
        load = -1;
}

void lug_toggle(const HostPacket *v, int local) { load = load >= 0 ? -1 : lug_reach(v, local); }

int lug_work(void) { return load >= 0 ? WORK_LUG + load : WORK_NONE; }

const char *lug_hint(const HostPacket *v, int local)
{
    return load >= 0 ? "Bökj ide: leteszed" : lug_reach(v, local) >= 0 ? "Bökj ide: felkapod" : NULL;
}
