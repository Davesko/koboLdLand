#include "grudge.h"

#include <stddef.h>

#include "drop_table.h"
#include "fx.h"
#include "net_party.h"
#include "packs.h"

static Grudge *find(NetParty *p, int camp, int member)
{
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        Grudge *g = &p->view.live.grudges[i];
        if (g->camp == camp + 1 && g->member == member)
            return g;
    }
    return NULL;
}

const char *grudge_name(const Grudge *g)
{
    static const char *const names[] = {
        "Harapós Huba", "Vérszagú Vendel", "Sunyi Szeverin", "Kegyetlen Kelemen", "Agyaras Ágoston", "Morcos Mátyás",
        "Karmos Kázmér", "Undok Uzor", "Lompos Lázár", "Rúgós Rókus", "Fogas Fábián", "Zord Zebulon",
    };
    return names[(g->camp * 31u + g->member * 7u) % (sizeof(names) / sizeof(names[0]))];
}

const Grudge *grudge_on(const HostPacket *v, int m)
{
    if (m < 0 || m >= CAMP_SLOTS || !v->camps.camp[m] || !v->mobs[m].hp)
        return NULL;
    int member = v->camps.member[m / 2] >> m % 2 * 4 & 15;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (v->live.grudges[i].camp == v->camps.camp[m] && v->live.grudges[i].member == member)
            return &v->live.grudges[i];
    return NULL;
}

int grudge_level(const NetParty *p, int camp, int member)
{
    const Grudge *g = find((NetParty *)p, camp, member);
    return !g ? 0 : g->wins < GRUDGE_MAX ? g->wins : GRUDGE_MAX;
}

void grudge_wake(NetParty *p, int m)
{
    int wins = grudge_level(p, p->camps.camp[m], p->camps.member[m]);
    p->vengeful[m] = wins;
    if (wins && mob_level(&p->view.mobs[m]) >= GRUDGE_ELITE)
        party_elite(p, m);
}

void grudge_fell(NetParty *p, int i, int m)
{
    int camp = m < CAMP_SLOTS ? p->camps.camp[m] : -1;
    int kind = p->view.mobs[m].kind;
    if (camp < 0 || p->camps.member[m] == CAMP_CALLED || mob_rare(kind) || boss_kind(kind) || giant_kind(kind))
        return;
    Grudge *g = find(p, camp, p->camps.member[m]);
    if (g)
        g->wins += g->wins < 99;
    else
        p->view.live.grudges[i] = (Grudge){ .camp = camp + 1, .member = p->camps.member[m], .wins = 1 };
    party_event(p, i, EVENT_GRUDGE);
}

void grudge_killed(NetParty *p, int m)
{
    int camp = m < CAMP_SLOTS ? p->camps.camp[m] : -1;
    Grudge *g = camp < 0 ? NULL : find(p, camp, p->camps.member[m]);
    if (!g)
        return;
    const ArenaMob *mob = &p->view.mobs[m];
    int level = mob_level(mob), wins = p->vengeful[m];
    *g = (Grudge){ 0 };
    if (!wins)
        return; // Rögtön leütötték, még nem erősödött meg: ezért nem jár jutalom
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &p->view.players[i];
        if (!a->id || a->zone != p->view.zone || fx_span2(a->x, a->y, mob->x, mob->y) > 400 * 400)
            continue;
        party_gain(p, i, xp_for_kill(content_mob(mob->kind), level, p->view.rewards[i].progress.level) * (1 + wins),
                   (5 + level * 2) * wins);
        Item item;
        Drop drop = { .type = rng_chance(&p->rng, 1, 3) ? DROP_WEAPON : DROP_ARMOR };
        if (drop_item(&p->rng, &drop, wins >= GRUDGE_MAX ? RARITY_HEROIC : RARITY_RARE, level,
                      p->view.rewards[i].progress.class_id, &item))
            party_give(p, i, &item);
        party_event(p, i, EVENT_REVENGE);
    }
}
