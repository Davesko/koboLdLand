#include "stats.h"

#include <stddef.h>
#include <string.h>

int scale_by_level(int value, int level)
{
    return value * (level + 4) / 5;
}

void progress_init(Progress *progress, int class_id)
{
    progress->class_id = class_id;
    progress->level = 1;
    progress->xp = 0;
}

static uint32_t base_kill_xp(int level)
{
    return 20 + 5 * level;
}

uint32_t xp_to_next(int level)
{
    if (level >= LEVEL_MAX)
        return 0;

    // Azonos szintű mobból ennyi kell: az 1. szinten 10, a 49.-en 106.
    return base_kill_xp(level) * (8 + 2 * level);
}

int progress_add_xp(Progress *progress, uint32_t xp)
{
    int gained = 0;

    while (progress->level < LEVEL_MAX)
    {
        uint32_t missing = xp_to_next(progress->level) - progress->xp;
        if (xp < missing)
        {
            progress->xp += xp;
            return gained;
        }
        xp -= missing;
        progress->xp = 0;
        progress->level++;
        gained++;
    }
    return gained;
}

int progress_skill_points(const Progress *progress)
{
    return 1 + progress->level / 2; // Az első rögtön jár, hogy legyen mivel kezdeni
}

uint32_t xp_for_kill(const MobDef *mob, int mob_level, int player_level)
{
    // Erősebb mobért legfeljebb +25%. Három szinttel gyengébbig teljes XP jár,
    // utána szintenként 20%-kal kevesebb, hogy ne a kezdő mobokat érje meg irtani.
    int diff = mob_level - player_level;
    int pct = 100;
    if (diff > 0)
        pct += diff < 5 ? diff * 5 : 25;
    else if (diff < -3)
        pct += (diff + 3) * 20;
    if (pct <= 0)
        return 0;

    return base_kill_xp(mob_level) * mob->xp_pct / 100 * pct / 100;
}

void stats_for_player(const Progress *progress, const Stats *gear, Stats *out)
{
    if (gear)
        *out = *gear;
    else
        memset(out, 0, sizeof(*out));

    const ClassDef *cls = content_class(progress->class_id);
    if (!cls)
        return;

    int *v = out->value;
    for (int i = STAT_STR; i <= STAT_STA; i++)
        v[i] += cls->base[i] + cls->growth[i] * (progress->level - 1);

    v[STAT_ATTACK] += v[cls->main_stat];
    v[STAT_HP] += 50 + v[STAT_STA] * 10;
    v[STAT_MANA] += 20 + v[STAT_INT] * 5;
    v[STAT_CRIT] += 50 + v[STAT_AGI] / 2;
    if (v[STAT_CRIT] > CRIT_MAX)
        v[STAT_CRIT] = CRIT_MAX;
}

void stats_for_mob(const MobDef *mob, int level, Stats *out)
{
    memset(out, 0, sizeof(*out));
    out->value[STAT_HP] = scale_by_level(mob->hp, level);
    out->value[STAT_ATTACK] = scale_by_level(mob->attack, level);
    out->value[STAT_ARMOR] = scale_by_level(mob->armor, level);
    out->value[STAT_CRIT] = 50;
}

Hit roll_hit(Rng *rng, const Stats *attacker, int attacker_level,
             const Stats *target, int skill_pct)
{
    Hit hit;
    int damage = attacker->value[STAT_ATTACK] * skill_pct / 100;

    // A páncél egyre kevesebbet ér, soha nem ad teljes védelmet.
    int half = 50 + 10 * attacker_level;
    damage = damage * half / (half + target->value[STAT_ARMOR]);

    damage = damage * rng_range(rng, 90, 110) / 100;
    hit.crit = rng_chance(rng, attacker->value[STAT_CRIT], 1000);
    if (hit.crit)
        damage = damage * 3 / 2;

    hit.damage = damage > 0 ? damage : 1;
    return hit;
}
