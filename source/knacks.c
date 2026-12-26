#include "knacks.h"

#include "elements.h"
#include "net_party.h"
#include "parts.h"

#define TWIN_ODDS   6  // Minden ennyiedik ütés dupla
#define SPRING_PCT  30
#define THORN_PCT   30
#define GREED_PCT   20
#define BURP_RANGE  48
#define SICK_FRAMES 150

static bool has(const NetParty *p, int i, KnackId knack) { return p->view.players[i].knacks & KNACK_BIT(knack); }

int knacks_before(NetParty *p, int i)
{
    int pct = 100;
    if (has(p, i, KNACK_SPRING) && p->boons.rolled[i])
        pct += SPRING_PCT;
    if (has(p, i, KNACK_TWIN) && rng_chance(&p->rng, 1, TWIN_ODDS))
        pct *= 2;
    return pct;
}

void knacks_after(NetParty *p, int i, int j, bool third)
{
    Fighter *enemy = &p->enemy[j];
    int level = p->view.rewards[i].progress.level;
    if (has(p, i, KNACK_VENOM))
        fighter_add_status(enemy, STATUS_POISON, 3 + level / 4, SICK_FRAMES);
    if (has(p, i, KNACK_FIRE))
        fighter_add_status(enemy, STATUS_POISON, 2 + level / 5, SICK_FRAMES);
    if (has(p, i, KNACK_FROST))
        fighter_add_status(enemy, STATUS_SLOW, 25, 90);
    if (!third)
        return;
    if (has(p, i, KNACK_FIRE))
        element_hit(p, i, j, EL_FIRE);
    if (has(p, i, KNACK_FROST))
        element_hit(p, i, j, EL_ICE);
}

void knacks_evade(NetParty *p, int i)
{
    if (has(p, i, KNACK_SHELL))
        fighter_add_status(&p->heroes[i], STATUS_GUARD, 20, 60);
}

void knacks_struck(NetParty *p, int i, int j)
{
    if (has(p, i, KNACK_THORN) && fighter_alive(&p->heroes[i]) && fighter_alive(&p->enemy[j]))
        party_harm(p, i, j, THORN_PCT);
}

void knacks_drink(NetParty *p, int i)
{
    if (has(p, i, KNACK_BURP))
        knacks_burp(p, i);
}

void knacks_burp(NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    party_blast(p, i, a->x, a->y, BURP_RANGE, 10, STATUS_SLOW, 35, 150);
}

int knacks_coins(const NetParty *p, int i, int garas)
{
    return has(p, i, KNACK_GREED) ? garas + (garas * GREED_PCT + 99) / 100 : garas;
}

int knacks_haul(NetParty *p, int i, int n)
{
    return n + (has(p, i, KNACK_HARVEST) && rng_chance(&p->rng, 1, 2));
}
