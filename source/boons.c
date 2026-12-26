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
#define LONE_PCT    18
#define WHOLE_PCT   15
#define PACK_RANGE  80
#define RICH_STEP   500 // Garas
#define RICH_MAX    15

static bool wears(const NetParty *p, int i, int item)
{
    const PlayerPacket *a = &p->view.players[i];
    return a->ring == item || a->amulet == item;
}

static bool carved(const NetParty *p, int i, int soul)
{
    return p->weapons[i].base_id && p->weapons[i].affixes[EXTRA_RUNE].extra == RUNE_SOUL + soul;
}

// Ő maga is a saját közelében van.
static bool near(const NetParty *p, int i, int k)
{
    const PlayerPacket *a = &p->view.players[i], *c = &p->view.players[k];
    return c->id && c->zone == p->view.zone && fighter_alive(&p->heroes[k])
           && fx_span2(a->x, a->y, c->x, c->y) <= MATE_RANGE * MATE_RANGE;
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
    if (wears(p, i, ITEM_FATE_FACE) && (j == BOSS || lord_kind(m->kind) || mob_elite(m)))
        pct += BIG_PCT;
    if (wears(p, i, ITEM_FATE_SMUDGE) && sick(enemy))
        pct += SICK_PCT;
    if (wears(p, i, ITEM_FATE_BEAN) && b->rush[i])
        pct += RUSH_PCT;
    if (wears(p, i, ITEM_FATE_CUP) && b->rolled[i])
        pct += ROLL_PCT;
    if (wears(p, i, ITEM_FATE_HAND) && !pack(p, i, j))
        pct += LONE_PCT;
    if (wears(p, i, ITEM_FATE_SOCK) && hero->hp * 10 > hero->stats.value[STAT_HP] * 9)
        pct += WHOLE_PCT;
    if (carved(p, i, RUNE_PURE_PURSE))
        pct += fx_clamp(p->view.rewards[i].garas / RICH_STEP, 0, RICH_MAX);
    b->rolled[i] = 0;
    if (carved(p, i, RUNE_PURE_TRICK) && ++b->seventh[i] >= 7)
    {
        b->seventh[i] = 0;
        pct *= 2;
    }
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
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
        if (near(p, i, k))
            fighter_add_status(&p->heroes[k], STATUS_GUARD, 20, 90);
}

void boons_evade(NetParty *p, int i)
{
    p->boons.rolled[i] = 90;
    if (carved(p, i, RUNE_LIE))
        fighter_add_status(&p->heroes[i], STATUS_GUARD, 25, 60);
}

void boons_kill(NetParty *p, int j)
{
    int i = p->hitter[j];
    const ArenaMob *m = &p->view.mobs[j];
    p->boons.rush[i] = 180;
    if (wears(p, i, ITEM_FATE_SPOON) && fighter_alive(&p->heroes[i]))
        fighter_add_status(&p->heroes[i], STATUS_GUARD, 20, 120);
    if (carved(p, i, RUNE_KIND))
        for (int k = 0; k < NET_MAX_PLAYERS; k++)
            if (near(p, i, k))
                party_mana(p, k, 5);
    if (carved(p, i, RUNE_CUT) && p->boons.ill >> j & 1) // Csak beteg szörnyről beteg szörnyre fut tovább
    {
        zone_add(p, ZONE_BOOM, m->x, m->y, 40, 24, i);
        party_blast(p, i, m->x, m->y, 40, 60, STATUS_NONE, 0, 0);
    }
}

void boons_tick(NetParty *p)
{
    _Static_assert(MOB_COUNT <= 16, "Az ill bitjei");
    p->boons.ill = 0;
    for (int j = 0; j < MOB_COUNT; j++)
        p->boons.ill |= (fighter_alive(&p->enemy[j]) && sick(&p->enemy[j])) << j;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        p->boons.rush[i] -= p->boons.rush[i] > 0;
        p->boons.rolled[i] -= p->boons.rolled[i] > 0;
        Fighter *hero = &p->heroes[i];
        if (carved(p, i, RUNE_PURE) && fighter_alive(hero) && hero->hp * 5 < hero->stats.value[STAT_HP])
            fighter_add_status(hero, STATUS_GUARD, 35, 10);
    }
}
