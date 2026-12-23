// A kincses térképek menete a gazdánál, lásd maps.h.
#include "maps.h"

#include "craft_net.h"
#include "fx.h"
#include "net_party.h"
#include "packs.h"
#include "regions.h"

int map_boss(int seed) { return hall_boss(map_lord(seed)); }

int map_power(const GradeView *g)
{
    int over = map_level(g) - LEVEL_MAX;
    return over > 0 ? over : 0;
}

bool map_allowed(int player_level, int level)
{
    return player_level >= MAP_FIRST && level >= MAP_FIRST && level <= MAP_LAST && level <= player_level + MAP_REACH;
}

static int fighting_level(const NetParty *p, bool boss)
{
    int level = map_level(&p->view.live.grade);
    // Történet változatban, egyedül az úr is szelídebb, mint a mély csarnokokban.
    if (boss && p->view.trial.mode != TRIAL_GROUP && hall_present(p) < 2)
        level -= 8;
    return level > LEVEL_MAX ? LEVEL_MAX : level;
}

void maps_guard(NetParty *p, int slot, int x, int z)
{
    int seed = p->view.live.grade.rules[1];
    party_place_mob(p, slot, map_guard(seed, 0, 0), fighting_level(p, false), x, z);
}

void maps_place(NetParty *p, int wave, int x, int z)
{
    int seed = p->view.live.grade.rules[1];
    if (wave == 2)
    {
        // Bármelyik úr lehet, ezért a Szilánkúr életéhez igazítjuk mindet.
        int kind = map_boss(seed), base = p->view.trial.mode == TRIAL_GROUP ? 900 : 670;
        party_place_mob(p, 0, kind, fighting_level(p, true), x, z - 3 * 16);
        int hp = fx_clamp(p->enemy[0].hp * base / content_mob(kind)->hp, 1, 60000);
        p->enemy[0].stats.value[STAT_HP] = p->enemy[0].hp = hp;
        p->view.mobs[0].hp = p->view.mobs[0].max_hp = hp;
        return;
    }
    for (int m = 0; m < WAVE_COUNT; m++)
        party_place_mob(p, m, map_guard(seed, wave, m), fighting_level(p, false), x + 64 * (m - 1), z - 4 * 16);
}

void maps_loot(NetParty *p, int i, int j)
{
    const GradeView *g = &p->view.live.grade;
    NetReward *r = &p->view.rewards[i];
    int kind = p->view.mobs[j].kind, level = r->progress.level;
    if (p->area >= 0 && map_live(g))
    {
        if (!boss_kind(kind))
            return;
        int next = map_level(g) + rng_range(&p->rng, 0, 3), limit = fx_clamp(level + MAP_REACH, MAP_FIRST, MAP_LAST);
        craft_haul(p, i, HAUL_MAP, MAP_DONE | (next > limit ? limit : next));
        r->garas = fx_clamp(r->garas + 15 * map_level(g), 0, GARAS_MAX);
        Item item;
        if (!loot_roll(&p->rng, content_mob(MOB_MINE_BRUTE), p->view.mobs[j].level, r->progress.class_id, &item))
            return;
        // Legendás itt is csak csapatban jár.
        bool legend = p->view.trial.mode == TRIAL_GROUP && rng_chance(&p->rng, 10 + 2 * (map_level(g) - MAP_FIRST), 100);
        item_make(&p->rng, item.base_id, legend ? RARITY_LEGENDARY : RARITY_HEROIC, p->view.mobs[j].level, &item);
        party_give(p, i, &item);
        return;
    }
    // Az első lap: a mély csarnokok uraitól, a kincsvakondtól és a nevesítettektől.
    int pct = boss_kind(kind) ? 60 : kind == MOB_MOLE ? 40 : mob_rare(kind) ? 15 : 0;
    if (level >= MAP_FIRST && p->view.mobs[j].level >= 20 && pct && rng_chance(&p->rng, pct, 100))
        craft_haul(p, i, HAUL_MAP, fx_clamp(level, MAP_FIRST, LEVEL_MAX));
}
