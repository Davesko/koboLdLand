#include "boons.h"

#include "fates.h"
#include "fx.h"
#include "net_party.h"

#define FULL_PCT    30
#define PACK_PCT    6
#define PACK_MAX    3
#define THIRD_PCT   25
#define LOW_PCT     25
#define AMBUSHES    30
#define HURT_PCT    25
#define BIG_PCT     12
#define SICK_PCT    15
#define RUSH_PCT    20
#define ROLL_PCT    25
#define PACK_RANGE  80

static bool wears(const NetParty *p, int i, int item)
{
    const PlayerPacket *a = &p->view.players[i];
    return a->ring == item || a->amulet == item;
}

static bool carved(const NetParty *p, int i, int soul)
{
    return p->weapons[i].base_id && p->weapons[i].affixes[EXTRA_RUNE].extra == RUNE_SOUL + soul;
}

// Hány másik dühös szörny áll a közelében.
static int pack(const NetParty *p, int i, int j)
{
    const PlayerPacket *a = &p->view.players[i];
    int n = 0;
    for (int k = 0; k < MOB_COUNT && n < PACK_MAX; k++)
    {
        const ArenaMob *m = &p->view.mobs[k];
        n += k != j && fighter_alive(&p->enemy[k]) && (k == BOSS ? boss_fighting(&p->view.boss) : m->state & MOB_ANGRY)
             && fx_span2(a->x, a->y, m->x, m->y) <= PACK_RANGE * PACK_RANGE;
    }
    return n;
}

static bool sick(const Fighter *enemy)
{
    static const uint8_t bad[] = { STATUS_POISON, STATUS_SLOW, STATUS_STUN, STATUS_MARK };
    for (unsigned k = 0; k < sizeof(bad); k++)
        if (enemy->statuses[bad[k]].frames_left)
            return true;
    return false;
}

int boons_before(NetParty *p, int i, int j, bool third, bool ambush)
{
    const ArenaMob *m = &p->view.mobs[j];
    const Fighter *hero = &p->heroes[i], *enemy = &p->enemy[j];
    BoonBrain *b = &p->boons;
    int pct = 100;
    if (wears(p, i, ITEM_FATE_NAP) && enemy->hp >= m->max_hp)
        pct += FULL_PCT;
    if (wears(p, i, ITEM_FATE_WHISTLE))
        pct += PACK_PCT * pack(p, i, j);
    if (wears(p, i, ITEM_FATE_CIRCLE) && third)
        pct += THIRD_PCT;
    if (wears(p, i, ITEM_FATE_BRANCH) && enemy->hp * 100 < m->max_hp * 35)
        pct += LOW_PCT;
    if (wears(p, i, ITEM_FATE_LENS) && ambush)
        pct += AMBUSHES;
    if (wears(p, i, ITEM_FATE_BELL) && hero->hp * 100 < hero->stats.value[STAT_HP] * 40)
        pct += HURT_PCT;
    if (wears(p, i, ITEM_FATE_FACE) && (j == BOSS || boss_kind(m->kind) || mob_elite(m)))
        pct += BIG_PCT;
    if (wears(p, i, ITEM_FATE_SMUDGE) && sick(enemy))
        pct += SICK_PCT;
    if (wears(p, i, ITEM_FATE_BEAN) && b->rush[i])
        pct += RUSH_PCT;
    if (wears(p, i, ITEM_FATE_CUP) && b->rolled[i])
        pct += ROLL_PCT;
    b->rolled[i] = 0;
    return pct;
}

void boons_after(NetParty *p, int i, int j, bool crit, bool perfect)
{
    if (crit && carved(p, i, SOUL_PURSE))
        party_mana(p, i, 3);
    if (!perfect)
        return;
    if (carved(p, i, SOUL_TRICK))
        party_blast(p, i, p->view.mobs[j].x, p->view.mobs[j].y, 2, 20, STATUS_POISON, 6, 180);
    if (!carved(p, i, SOUL_HEART))
        return;
    const PlayerPacket *a = &p->view.players[i];
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
    {
        const PlayerPacket *c = &p->view.players[k];
        if (c->id && c->zone == p->view.zone && fighter_alive(&p->heroes[k])
            && fx_span2(a->x, a->y, c->x, c->y) <= MATE_RANGE * MATE_RANGE)
            fighter_add_status(&p->heroes[k], STATUS_GUARD, 20, 90);
    }
}

void boons_evade(NetParty *p, int i) { p->boons.rolled[i] = 90; }

void boons_kill(NetParty *p, int j) { p->boons.rush[p->hitter[j]] = 180; }

void boons_tick(NetParty *p)
{
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        p->boons.rush[i] -= p->boons.rush[i] > 0;
        p->boons.rolled[i] -= p->boons.rolled[i] > 0;
    }
}
