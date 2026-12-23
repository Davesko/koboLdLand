#include "wages.h"

#include "net_party.h"

int wage_garas(int arg, int level)
{
    int extra = arg >> 2;
    switch (arg & 3)
    {
        case WAGE_STEP: return 40 + level * 6;
        case WAGE_CHAIN: return (30 + level * 4) * extra;
        case WAGE_FAMILY: return (80 + level * 12) * (100 + extra) / 100; // extra: a bizalom fele
        default: return 0;
    }
}

void errand_pay(NetParty *p, int i, int arg)
{
    static const uint8_t pct[4] = { 7, 18, 9, 0 };
    NetReward *r = &p->view.rewards[i];
    int level = r->progress.level;
    party_gain(p, i, xp_to_next(level) * pct[arg & 3] / 100, wage_garas(arg, level));
    Item item;
    if ((arg & 3) == WAGE_CHAIN && loot_roll(&p->rng, content_mob(MOB_MINE_BRUTE), level, r->progress.class_id, &item))
        party_give(p, i, &item);
}
