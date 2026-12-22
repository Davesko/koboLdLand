#include "combat.h"

#include <string.h>

void fighter_init(Fighter *fighter, const Stats *stats, int level)
{
    memset(fighter, 0, sizeof(*fighter));
    fighter->stats = *stats;
    fighter->level = level;
    fighter->hp = stats->value[STAT_HP];
    fighter->mana = stats->value[STAT_MANA];
}

void fighter_set_stats(Fighter *fighter, const Stats *stats, int level)
{
    fighter->stats = *stats;
    fighter->level = level;
    if (fighter->hp > stats->value[STAT_HP])
        fighter->hp = stats->value[STAT_HP];
    if (fighter->mana > stats->value[STAT_MANA])
        fighter->mana = stats->value[STAT_MANA];
}

static int status_value(const Fighter *fighter, StatusId id)
{
    const StatusEffect *status = &fighter->statuses[id];
    return status->frames_left > 0 ? status->value : 0;
}

bool fighter_alive(const Fighter *fighter)
{
    return fighter->hp > 0;
}

bool fighter_can_act(const Fighter *fighter)
{
    return fighter_alive(fighter) && fighter->statuses[STATUS_STUN].frames_left == 0;
}

int fighter_speed_pct(const Fighter *fighter)
{
    return fighter_can_act(fighter) ? 100 - status_value(fighter, STATUS_SLOW) : 0;
}

int fighter_attack(const Fighter *fighter)
{
    int pct = 100 + status_value(fighter, STATUS_ATTACK_UP);
    return fighter->stats.value[STAT_ATTACK] * pct / 100;
}

static void take_damage(Fighter *fighter, int damage)
{
    fighter->hp -= damage;
    if (fighter->hp <= 0)
    {
        fighter->hp = 0;
        memset(fighter->statuses, 0, sizeof(fighter->statuses));
    }
}

int fighter_heal(Fighter *fighter, int amount)
{
    if (!fighter_alive(fighter))
        return 0;

    int missing = fighter->stats.value[STAT_HP] - fighter->hp;
    if (amount > missing)
        amount = missing;
    fighter->hp += amount;
    return amount;
}

void fighter_add_status(Fighter *fighter, StatusId id, int value, int frames)
{
    if (id == STATUS_NONE || !fighter_alive(fighter))
        return;

    StatusEffect *status = &fighter->statuses[id];
    if (status->frames_left > 0)
    {
        if (value < status->value)
            return;
        if (value == status->value && frames < status->frames_left)
            return;
    }
    status->value = value;
    status->frames_left = frames;
}

void fighter_update(Fighter *fighter)
{
    if (!fighter_alive(fighter))
        return;

    for (int id = STATUS_NONE + 1; id < STATUS_COUNT; id++)
    {
        StatusEffect *status = &fighter->statuses[id];
        if (status->frames_left == 0)
            continue;

        status->frames_left--;
        if (status->frames_left % COMBAT_FPS != 0)
            continue;

        if (id == STATUS_REGEN)
            fighter_heal(fighter, status->value);
        else if (id == STATUS_POISON)
        {
            take_damage(fighter, status->value);
            if (!fighter_alive(fighter))
                return;
        }
    }

    // Másodpercenként a teljes mana 2%-a, de legalább 1. A többit harccal kell
    // visszaszerezni: időzített ütéssel, kitéréssel, félbeszakítással.
    if (++fighter->frame >= COMBAT_FPS)
    {
        int max = fighter->stats.value[STAT_MANA];
        int regen = max * 2 / 100;
        fighter->frame = 0;
        fighter->mana += regen > 0 ? regen : 1;
        if (fighter->mana > max)
            fighter->mana = max;
    }
}

Hit fighter_hit(Rng *rng, const Fighter *attacker, Fighter *target, int skill_pct)
{
    Hit hit = { 0, false };
    if (!fighter_alive(target))
        return hit;

    Stats stats = attacker->stats;
    stats.value[STAT_ATTACK] = fighter_attack(attacker);
    hit = roll_hit(rng, &stats, attacker->level, &target->stats, skill_pct);

    hit.damage = hit.damage * (100 - status_value(target, STATUS_GUARD)) / 100;
    hit.damage = hit.damage * (100 + status_value(target, STATUS_MARK)) / 100;
    if (hit.damage < 1)
        hit.damage = 1;
    take_damage(target, hit.damage);
    return hit;
}
