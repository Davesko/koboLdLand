#include "corpses.h"

#include "drop_table.h"
#include "net_party.h"

static int far2(int x, int y, int a, int b)
{
    return (x - a) * (x - a) + (y - b) * (y - b);
}

static bool useful(int kind)
{
    int n;
    const Drop *d = drop_rows(kind, &n);
    for (int i = 0; i < n; i++)
        if (d[i].type == DROP_SKIN)
            return true;
    return false;
}

void corpse_add(NetParty *p, int mob)
{
    const ArenaMob *m = &p->view.mobs[mob];
    int slot = 0;
    if (!useful(m->kind))
        return;
    for (int i = 1; i < CORPSE_MAX; i++) // Üres hely, vagy a legrégebbi
        if (p->corpse_left[i] < p->corpse_left[slot])
            slot = i;
    Corpse *c = &p->view.corpses[slot];
    *c = (Corpse){ m->x, m->y, m->kind, (c->serial + 1) & 63 };
    p->corpse_left[slot] = CORPSE_STAY;
}

void corpse_tick(NetParty *p)
{
    for (int i = 0; i < CORPSE_MAX; i++)
        if (p->corpse_left[i] && --p->corpse_left[i] == 0)
            p->view.corpses[i].kind = 0;
}

int corpse_near(const Corpse corpses[CORPSE_MAX], int x, int y)
{
    int best = CORPSE_REACH * CORPSE_REACH + 1, found = -1;
    for (int i = 0; i < CORPSE_MAX; i++)
    {
        int d = far2(x, y, corpses[i].x, corpses[i].y);
        if (corpses[i].kind && d < best)
        {
            best = d;
            found = i;
        }
    }
    return found;
}

void corpse_skin(NetParty *p, int i, int index, int serial, int hits)
{
    const PlayerPacket *a = &p->view.players[i];
    if (index < 0 || index >= CORPSE_MAX)
        return;
    Corpse *c = &p->view.corpses[index];
    if (!c->kind || c->serial != serial)
    {
        craft_haul(p, i, HAUL_GONE, 1); // Más gyorsabb volt
        return;
    }
    if (far2(a->x, a->y, c->x, c->y) > 48 * 48)
        return;
    int n, got = 0, prof = a->craft & 15;
    const Drop *d = drop_rows(c->kind, &n);
    for (int k = 0; k < n; k++)
    {
        if (d[k].type != DROP_SKIN || !rng_chance(&p->rng, drop_pct(&d[k], a->class_id, prof), 100))
            continue;
        bool mine = craft_master_of(prof, craft_material(d[k].what)->group);
        craft_haul(p, i, d[k].what, mine ? 1 + (hits > 2 ? 2 : hits > 0) : 1);
        got++;
    }
    if (!got)
        craft_haul(p, i, HAUL_NOTHING, 1);
    c->kind = 0;
    p->corpse_left[index] = 0;
}
