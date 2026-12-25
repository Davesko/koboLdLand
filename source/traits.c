#include "traits.h"

#include "fx.h"
#include "net_party.h"

TraitId trait_of(const ArenaMob *m)
{
    int level = mob_level(m);
    if (!mob_elite(m) || level < TRAIT_LEVEL || boss_kind(m->kind))
        return TRAIT_NONE;
    return 1 + (m->kind * 7 + level * 5) % (TRAITS - 1);
}

static const char *const names[TRAITS][2] = {
    { "", "" },
    { "Tüskés", "Visszaszúr: képesség, nagy ütés!" },
    { "Vérszívó", "Az ütése gyógyítja: gurulj el!" },
    { "Puskaporos", "Halálakor robban: fuss!" },
    { "Falkavezér", "Erősíti a társait: őt előbb!" },
    { "Burkos", "Burka van: reakció vagy villanás!" },
    { "Viharos", "A lábad alá csap: ne állj meg!" },
};

const char *trait_name(int t) { return names[t > 0 && t < TRAITS ? t : 0][0]; }
const char *trait_hint(int t) { return names[t > 0 && t < TRAITS ? t : 0][1]; }

static bool led(const NetParty *p, int j)
{
    const ArenaMob *m = &p->view.mobs[j];
    for (int k = 0; k < BOSS; k++)
    {
        const ArenaMob *a = &p->view.mobs[k];
        if (k != j && a->hp && trait_of(a) == TRAIT_LEADER && a->kind == m->kind
            && fx_span2(a->x, a->y, m->x, m->y) <= LEADER_NEAR * LEADER_NEAR)
            return true;
    }
    return false;
}

void trait_crack(NetParty *p, int i, int j)
{
    if (trait_of(&p->view.mobs[j]) != TRAIT_SHELL || p->traits.open[j])
        return;
    p->traits.open[j] = SHELL_DOWN;
    zone_add(p, ZONE_SHOCK, p->view.mobs[j].x, p->view.mobs[j].y, 20, 24, i);
}

int trait_guard(NetParty *p, int i, int j, bool skill, bool mighty)
{
    const ArenaMob *m = &p->view.mobs[j];
    const PlayerPacket *a = &p->view.players[i];
    int pct = p->traits.fear[j] ? FEAR_HURT : led(p, j) ? 70 : 100;
    switch (trait_of(m))
    {
        case TRAIT_THORNS:
            if (!skill && !mighty && fx_span2(a->x, a->y, m->x, m->y) <= 36 * 36)
            {
                Fighter *hero = &p->heroes[i];
                int hurt = hero->stats.value[STAT_HP] / 40 + 1;
                hero->hp = hero->hp > hurt ? hero->hp - hurt : hero->hp > 0; // Magától a tüskétől nem hal meg
            }
            break;
        case TRAIT_SHELL:
            if (mighty)
                trait_crack(p, i, j);
            if (!p->traits.open[j])
                pct = pct * 45 / 100;
            break;
        default:
            break;
    }
    return pct;
}

int trait_fierce(const NetParty *p, int j) { return led(p, j) ? 120 : 100; }

void trait_struck(NetParty *p, int j)
{
    if (trait_of(&p->view.mobs[j]) == TRAIT_LEECH)
        fighter_heal(&p->enemy[j], p->enemy[j].stats.value[STAT_HP] / 12 + 1);
}

void trait_death(NetParty *p, int j)
{
    const ArenaMob *m = &p->view.mobs[j];
    if (trait_of(m) == TRAIT_VOLATILE)
        zone_add(p, ZONE_FUSE, m->x, m->y, 38, 75, p->hitter[j]);
    int camp = j < CAMP_SLOTS ? p->camps.camp[j] : -1;
    if (camp < 0 || !mob_elite(m))
        return;
    bool any = false;
    for (int k = 0; k < CAMP_SLOTS; k++)
        if (k != j && p->camps.camp[k] == camp && fighter_alive(&p->enemy[k]) && p->minds[k].state == MOB_HUNT)
        {
            p->traits.fear[k] = FEAR_FRAMES;
            p->view.mobs[k].warning = 0;
            any = true;
        }
    if (any)
        party_event(p, p->hitter[j], EVENT_ROUT);
}

bool trait_fear(const NetParty *p, int j) { return p->traits.fear[j]; }

void traits_tick(NetParty *p)
{
    for (int j = 0; j < BOSS; j++)
    {
        const ArenaMob *m = &p->view.mobs[j];
        p->traits.open[j] -= p->traits.open[j] > 0;
        p->traits.fear[j] -= p->traits.fear[j] > 0;
        if (!m->hp || p->minds[j].state != MOB_HUNT || trait_of(m) != TRAIT_STORMY)
        {
            p->traits.wait[j] = STORMY_WAIT / 2;
            continue;
        }
        if (!--p->traits.wait[j])
        {
            const PlayerPacket *a = &p->view.players[p->target[j]];
            p->traits.wait[j] = STORMY_WAIT;
            if (fx_span2(a->x, a->y, m->x, m->y) < 160 * 160)
                zone_add(p, ZONE_FUSE, a->x, a->y, 28, 64, p->target[j]);
        }
    }
}
