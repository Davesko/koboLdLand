#include "corpses.h"

#include "knacks.h"
#include "drop_table.h"
#include "fx.h"
#include "net_party.h"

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
        int d = fx_span2(x, y, corpses[i].x, corpses[i].y);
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
    if (fx_span2(a->x, a->y, c->x, c->y) > 48 * 48)
        return;
    int n, got = 0, prof = badge_prof(a->craft);
    const Drop *d = drop_rows(c->kind, &n);
    for (int k = 0; k < n; k++)
    {
        int group = d[k].type == DROP_SKIN ? craft_material(d[k].what)->group : 0;
        prof = craft_master_of(badge_side(a->craft), group) ? badge_side(a->craft) : badge_prof(a->craft);
        if (d[k].type != DROP_SKIN || !rng_chance(&p->rng, drop_pct(&d[k], a->class_id, prof), 100))
            continue;
        bool mine = craft_master_of(prof, group);
        craft_haul(p, i, d[k].what, knacks_haul(p, i, mine ? 1 + (hits > 2 ? 2 : hits > 0) : 1));
        got++;
    }
    if (!got)
        craft_haul(p, i, HAUL_NOTHING, 1);
    c->kind = 0;
    p->corpse_left[index] = 0;
}
