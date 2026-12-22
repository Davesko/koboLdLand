#include "skills.h"

#include <stddef.h>

// A töltési idő tizedmásodpercben van a tartalomban.
#define FRAMES(tenths) ((tenths) * COMBAT_FPS / 10)

const SkillDef *skill_at(int class_id, int node)
{
    for (int i = 0; i < content_skill_count; i++)
        if (content_skills[i].class_id == class_id && skill_node(&content_skills[i]) == node)
            return &content_skills[i];
    return NULL;
}

int skill_node(const SkillDef *skill)
{
    return skill->branch * SKILL_TIERS + skill->tier;
}

const char *skill_branch(int class_id, int branch)
{
    static const char *const names[][SKILL_BRANCHES] = {
        [CLASS_WARRIOR] = { "Pusztítás", "Pajzs", "Hadikürt" },
        [CLASS_HUNTER] = { "Íjászat", "Csapdák", "Vadászat" },
        [CLASS_MAGE] = { "Tűz", "Jég", "Arkán" },
        [CLASS_SHAMAN] = { "Vihar", "Víz", "Ősök" },
        [CLASS_ROGUE] = { "Méreg", "Árnyék", "Pengék" },
        [CLASS_WARDEN] = { "Rúna", "Bástya", "Föld" },
    };
    if (class_id < CLASS_WARRIOR || class_id > CLASS_WARDEN)
        return "";
    return names[class_id][branch];
}

int skill_rank(const SkillBook *book, const SkillDef *skill)
{
    return skill ? book->rank[skill_node(skill)] : 0;
}

int skill_points_left(const Progress *progress, const SkillBook *book)
{
    int left = progress_skill_points(progress);
    for (int i = 0; i < SKILL_NODES; i++)
        left -= book->rank[i];
    return left;
}

bool skill_can_learn(const SkillBook *book, const Progress *progress, int node)
{
    if (node < 0 || node >= SKILL_NODES)
        return false;
    const SkillDef *skill = skill_at(progress->class_id, node);
    return skill && progress->level >= skill->level && book->rank[node] < SKILL_RANK_MAX
           && skill_points_left(progress, book) > 0
           && (skill->tier == 0 || book->rank[node - 1] > 0);
}

bool skill_learn(SkillBook *book, const Progress *progress, int node)
{
    if (!skill_can_learn(book, progress, node))
        return false;
    book->rank[node]++;
    return true;
}

void skill_defaults(SkillBook *book, SkillBar *bar, const Progress *progress)
{
    static const uint8_t first[SKILL_SLOTS] = { 0, 1, 2, 3 }; // Egy teljes ág és a következő eleje
    *book = (SkillBook){ { 0 } };
    *bar = (SkillBar){ { 0 }, { 0 } };
    for (int i = 0; i < SKILL_SLOTS; i++)
        if (skill_learn(book, progress, first[i]))
            bar->id[i] = skill_at(progress->class_id, first[i])->id;
}

bool skillbar_equip(SkillBar *bar, const SkillBook *book, int class_id, int slot, int skill_id)
{
    // Töltődő hely nem cserélhető, különben cserével nullázni lehetne az időt.
    if (slot < 0 || slot >= SKILL_SLOTS || bar->cooldown[slot] > 0)
        return false;

    if (skill_id != 0)
    {
        const SkillDef *skill = content_skill(skill_id);
        if (!skill || skill->class_id != class_id || !skill_rank(book, skill))
            return false;
        for (int i = 0; i < SKILL_SLOTS; i++)
            if (i != slot && bar->id[i] == skill_id)
            {
                if (bar->cooldown[i] > 0)
                    return false;
                bar->id[i] = bar->id[slot];
            }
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
