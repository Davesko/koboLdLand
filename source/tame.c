#include "tame.h"

#include <stddef.h>

#include "fx.h"
#include "net_party.h"
#include "packs.h"

#define RARE_ONE_IN 50 // Ennyi táborból egyben van: a szelídített társ ritka kincs
#define TIRED_PCT   35
#define TIRED_TIME  18 // Másodperc
#define RARE_HP     130

static int distance2(int x, int y, int a, int b) { return fx_span2(x, y, a, b); }

void tame_wake(NetParty *p, int camp)
{
    TameView *t = &p->view.live.tame;
    if (t->slot || rng_range(&p->rng, 1, RARE_ONE_IN) != 1)
        return;
    int j = -1, n = 0;
    for (int m = 0; m < CAMP_SLOTS; m++)
        if (p->camps.camp[m] == camp && rng_range(&p->rng, 0, n++) == 0)
            j = m;
    if (j < 0 || !p->view.mobs[j].hp || !beast_skill(p->view.mobs[j].kind))
        return;
    t->slot = j + 1;
    t->hue = rng_range(&p->rng, 1, TAME_HUES);
    t->tired = 0;
    Fighter *f = &p->enemy[j];
    f->stats.value[STAT_HP] = f->hp = f->hp * RARE_HP / 100;
    p->view.mobs[j].hp = p->view.mobs[j].max_hp = f->hp;
    p->rare_kind = p->view.mobs[j].kind;
}

static void vanish(NetParty *p, int j)
{
    camps_killed(p, j);
    party_remove_mob(p, j);
    p->view.mobs[j].state = MOB_LEAVING; // Nem zsákmány
    p->view.live.tame.slot = p->view.live.tame.tired = 0;
}

void tame_guard(NetParty *p)
{
    TameView *t = &p->view.live.tame;
    if (!t->slot)
        return;
    int j = t->slot - 1;
    ArenaMob *m = &p->view.mobs[j];
    Fighter *f = &p->enemy[j];
    // A táborral együtt elaludt, vagy mást tettek a helyére.
    if (!m->hp || m->kind != p->rare_kind)
    {
        t->slot = t->tired = 0;
        return;
    }
    int floor = m->max_hp * TIRED_PCT / 100;
    if (!t->tired && f->hp < floor)
    {
        t->tired = TIRED_TIME;
        p->tame_clock = 0;
    }
    if (!t->tired)
        return;
    // Elfáradt: ül, nem üt, és baja sem eshet.
    f->hp = floor;
    m->warning = 0;
    f->statuses[STATUS_STUN] = (StatusEffect){ 0, 4 };
    if (++p->tame_clock < COMBAT_FPS)
        return;
    p->tame_clock = 0;
    if (!--t->tired)
        vanish(p, j);
}

void tame_killed(NetParty *p, int j)
{
    const ArenaMob *m = &p->view.mobs[j];
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &p->view.players[i];
        if (a->id && a->zone == p->view.zone && distance2(a->x, a->y, m->x, m->y) <= 400 * 400)
            p->view.live.tame.hunts[i] += j == BOSS || boss_kind(m->kind) ? 25 : mini_kind(m->kind) ? 12 : giant_kind(m->kind) ? 5 : 1;
    }
}

void tame_catch(NetParty *p, int i)
{
    TameView *t = &p->view.live.tame;
    const PlayerPacket *a = &p->view.players[i];
    if (!t->slot || !t->tired || !fighter_alive(&p->heroes[i]))
        return;
    const ArenaMob *m = &p->view.mobs[t->slot - 1];
    if (distance2(a->x, a->y, m->x, m->y) > TAME_RANGE * TAME_RANGE)
        return;
    t->who = i;
    t->species = m->kind;
    t->got = t->hue;
    t->level = fx_clamp(p->view.rewards[i].progress.level / 3, 1, 12);
    t->caught++;
    zone_add(p, ZONE_SOUL, m->x, m->y, 24, 24, i);
    vanish(p, t->slot - 1);
}

// A gazdája legközelebbi, már harcoló ellenfele.
static int prey(const NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    int best = 110 * 110, found = -1;
    for (int j = 0; j < MOB_COUNT; j++)
    {
        const ArenaMob *m = &p->view.mobs[j];
        int d = distance2(a->x, a->y, m->x, m->y);
        if (m->hp && d < best && !mafia_peace(&p->view.live.mafia, j) && (m->state & MOB_ANGRY || a->lock == j + 1)
            && !(p->view.live.tame.tired && p->view.live.tame.slot == j + 1))
        {
            best = d;
            found = j;
        }
    }
    return found;
}

static void help(NetParty *p, int i, BeastSkill skill, int level)
{
    Fighter *hero = &p->heroes[i];
    if (skill == BEAST_GUARD)
        fighter_add_status(hero, STATUS_GUARD, 18 + level / 2, 4 * COMBAT_FPS);
    else
        fighter_heal(hero, hero->stats.value[STAT_HP] * (4 + level / 6) / 100);
}

static void use(NetParty *p, int i, BeastSkill skill, int level, int target)
{
    const PlayerPacket *a = &p->view.players[i];
    int stage = beast_stage(level);
    if (skill == BEAST_GUARD || skill == BEAST_LIGHT)
    {
        help(p, i, skill, level);
        // Megnőve a közeli társakra is vigyáz.
        for (int k = 0; stage && k < NET_MAX_PLAYERS; k++)
        {
            const PlayerPacket *b = &p->view.players[k];
            if (k != i && b->id && b->zone == p->view.zone && distance2(a->x, a->y, b->x, b->y) <= 96 * 96)
                help(p, k, skill, level * 2 / 3);
        }
        return;
    }
    const ArenaMob *m = &p->view.mobs[target];
    int x = m->x, y = m->y;
    pal_bitten(p, i, target);
    int wide = stage ? 34 : 24; // Megnőve nagyobbat köp
    switch (skill)
    {
        case BEAST_FIRE:
            zone_add(p, ZONE_BOOM, x, y, wide, 24, i);
            party_blast(p, i, x, y, wide, 45 + level * 2, STATUS_NONE, 0, 0);
            break;
        case BEAST_FROST:
            zone_add(p, ZONE_BOLT, x, y, wide, 24, i);
            party_blast(p, i, x, y, wide, 30 + level * 2, STATUS_SLOW, 45, 2 * COMBAT_FPS);
            break;
        case BEAST_VENOM:
            zone_add(p, ZONE_VENOM, x, y, stage ? 28 : 12, 24, i);
            party_blast(p, i, x, y, stage ? 28 : 6, 25 + level, STATUS_POISON, 3 + level / 3, 4 * COMBAT_FPS);
            break;
        default:
            party_blast(p, i, x, y, 6, 65 + level * 3, stage ? STATUS_STUN : STATUS_NONE, 0, stage ? 18 : 0);
            break;
    }
}

void tame_tick(NetParty *p)
{
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &p->view.players[i];
        BeastSkill skill = a->id ? beast_skill(a->mate) : BEAST_NONE;
        if (!skill || !fighter_alive(&p->heroes[i]) || party_aloft(p, i) || !pal_up(p, i))
        {
            p->mate_clock[i] = 0;
            continue;
        }
        // A társ sem erősebb a gazdájánál, bármit állít a gépe.
        int level = fx_clamp(a->mate_level, 1, TAME_TOP);
        if (level > p->view.rewards[i].progress.level)
            level = p->view.rewards[i].progress.level;
        int rest = (skill == BEAST_GUARD || skill == BEAST_LIGHT ? 9 : 5) * COMBAT_FPS;
        if (beast_stage(level) == 2)
            rest = rest * 2 / 3;
        if (p->mate_clock[i] < rest)
        {
            p->mate_clock[i]++;
            continue;
        }
        int target = prey(p, i);
        if (target < 0) // Készen áll, várja a következőt
            continue;
        p->mate_clock[i] = 0;
        use(p, i, skill, level, target);
    }
}
