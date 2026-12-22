#include "skills.h"

#include <stddef.h>

// A töltési idő tizedmásodpercben van a tartalomban.
#define FRAMES(tenths) ((tenths) * COMBAT_FPS / 10)

bool skill_unlocked(const Progress *progress, const SkillDef *skill)
{
    return skill->class_id == progress->class_id && progress->level >= skill->level;
}

static int find_entry(const SkillBook *book, int skill_id)
{
    for (int i = 0; i < SKILL_BOOK_SIZE; i++)
        if (book->entries[i].id == skill_id)
            return i;
    return -1;
}

int skill_rank(const SkillBook *book, int skill_id)
{
    int i = skill_id ? find_entry(book, skill_id) : -1;
    return i < 0 ? 1 : 1 + book->entries[i].extra;
}

int skill_points_left(const Progress *progress, const SkillBook *book)
{
    int left = progress_skill_points(progress);
    for (int i = 0; i < SKILL_BOOK_SIZE; i++)
        if (book->entries[i].id)
            left -= book->entries[i].extra;
    return left;
}

bool skill_rank_up(SkillBook *book, const Progress *progress, int skill_id)
{
    const SkillDef *skill = content_skill(skill_id);
    if (!skill || !skill_unlocked(progress, skill))
        return false;
    if (skill_points_left(progress, book) <= 0 || skill_rank(book, skill_id) >= SKILL_RANK_MAX)
        return false;

    int i = find_entry(book, skill_id);
    if (i < 0)
        i = find_entry(book, 0);
    if (i < 0)
        return false;

    if (book->entries[i].id == 0)
        book->entries[i].extra = 0;
    book->entries[i].id = skill_id;
    book->entries[i].extra++;
    return true;
}

bool skillbar_equip(SkillBar *bar, const Progress *progress, int slot, int skill_id)
{
    // Töltődő hely nem cserélhető, különben cserével nullázni lehetne az időt.
    if (slot < 0 || slot >= SKILL_SLOTS || bar->cooldown[slot] > 0)
        return false;

    if (skill_id != 0)
    {
        const SkillDef *skill = content_skill(skill_id);
        if (!skill || !skill_unlocked(progress, skill))
            return false;
        for (int i = 0; i < SKILL_SLOTS; i++)
            if (i != slot && bar->id[i] == skill_id)
                return false;
    }
    bar->id[slot] = skill_id;
    return true;
}

void skillbar_update(SkillBar *bar)
{
    for (int i = 0; i < SKILL_SLOTS; i++)
        if (bar->cooldown[i] > 0)
            bar->cooldown[i]--;
}

int skill_mana_cost(const SkillDef *skill, const Fighter *caster)
{
    return caster->stats.value[STAT_MANA] * skill->mana_pct / 100;
}

SkillResult skill_start(SkillBar *bar, int slot, Fighter *caster)
{
    const SkillDef *skill = NULL;
    if (slot >= 0 && slot < SKILL_SLOTS)
        skill = content_skill(bar->id[slot]);
    if (!skill)
        return SKILL_EMPTY;
    if (!fighter_can_act(caster))
        return SKILL_CANNOT_ACT;
    if (bar->cooldown[slot] > 0)
        return SKILL_COOLDOWN;

    int cost = skill_mana_cost(skill, caster);
    if (caster->mana < cost)
        return SKILL_NO_MANA;

    caster->mana -= cost;
    bar->cooldown[slot] = FRAMES(skill->cooldown);
    return SKILL_OK;
}

SkillEffect skill_apply(Rng *rng, const SkillDef *skill, int rank,
                        const Fighter *caster, Fighter *target)
{
    SkillEffect effect = { { 0, false }, 0 };
    if (!fighter_alive(target))
        return effect;

    // Rangonként +10% sebzés és gyógyítás. A többi hatás nem erősebb, hanem
    // ennyivel hosszabb lesz.
    int rank_pct = 100 + 10 * (rank - 1);
    int attack = fighter_attack(caster);

    if (skill->damage_pct)
        effect.hit = fighter_hit(rng, caster, target, skill->damage_pct * rank_pct / 100);
    if (skill->heal_pct)
        effect.healed = fighter_heal(target, attack * skill->heal_pct / 100 * rank_pct / 100);

    int value = skill->status_value;
    int frames = FRAMES(skill->status_time);
    if (skill->status == STATUS_POISON || skill->status == STATUS_REGEN)
    {
        value = attack * value / 100 * rank_pct / 100;
        if (value < 1)
            value = 1;
    }
    else
        frames = frames * rank_pct / 100;
    fighter_add_status(target, skill->status, value, frames);

    return effect;
}
