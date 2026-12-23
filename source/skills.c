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

// --- A fa --------------------------------------------------------------------

static const struct { uint8_t max, gate; } spots[TREE_SPOTS] = {
    [SPOT_S1] = { 3, 0 },  [SPOT_P1] = { 3, 1 },  [SPOT_P2] = { 3, 1 },
    [SPOT_S2] = { 3, 5 },  [SPOT_A1] = { 2, 5 },  [SPOT_B1] = { 2, 5 },  [SPOT_P3] = { 3, 10 },
    [SPOT_S3] = { 3, 14 }, [SPOT_P4] = { 3, 14 }, // Innen csak a fő ágban
    [SPOT_A2] = { 2, 20 }, [SPOT_B2] = { 2, 20 }, [SPOT_P5] = { 4, 20 }, [SPOT_M] = { 1, 29 },
};
#define UPPER SPOT_S3 // Az első hely, ami csak a fő ágé
static const uint8_t skill_spots[SKILL_TIERS] = { SPOT_S1, SPOT_S2, SPOT_S3 };

int tree_rank_max(int node) { return spots[node % TREE_SPOTS].max; }
int tree_gate(int node) { return spots[node % TREE_SPOTS].gate; }

int tree_twin(int node)
{
    switch (node % TREE_SPOTS)
    {
        case SPOT_A1: case SPOT_A2: return node + 1;
        case SPOT_B1: case SPOT_B2: return node - 1;
        default: return -1;
    }
}

// Az ág 24 bitje. A felső kettő jelzi, hogy ez már az új fa: a régi mentésben
// itt 1-5 közötti rang volt, azt a tree_valid felismeri, és a pontok visszajárnak.
//   7 x 2 bit: S1 P1 P2 S2 P3 S3 P4, 1 bit: M, 7 bit: első választás (0, A 1-2,
//   B 1-2) + 5 * második választás + 25 * P5
#define USED 0xc00000u
static const uint8_t pairs[7] = { SPOT_S1, SPOT_P1, SPOT_P2, SPOT_S2, SPOT_P3, SPOT_S3, SPOT_P4 };

static uint32_t bits_of(const SkillBook *book, int branch)
{
    const uint8_t *b = &book->rank[branch * 3];
    return (uint32_t)b[0] << 16 | b[1] << 8 | b[2];
}

static int unpack(uint32_t bits, int spot)
{
    if ((bits & USED) != USED)
        return 0;
    int rest = bits & 127, first = rest % 5, second = rest / 5 % 5;
    switch (spot)
    {
        case SPOT_A1: return first <= 2 ? first : 0;
        case SPOT_B1: return first > 2 ? first - 2 : 0;
        case SPOT_A2: return second <= 2 ? second : 0;
        case SPOT_B2: return second > 2 ? second - 2 : 0;
        case SPOT_P5: return rest / 25;
        case SPOT_M:  return bits >> 7 & 1;
    }
    for (int k = 0; k < 7; k++)
        if (pairs[k] == spot)
            return bits >> (8 + 2 * k) & 3;
    return 0;
}

int tree_rank(const SkillBook *book, int node)
{
    if (node < 0 || node >= TREE_NODES)
        return 0;
    return unpack(bits_of(book, node / TREE_SPOTS), node % TREE_SPOTS);
}

void tree_set(SkillBook *book, int node, int rank)
{
    int branch = node / TREE_SPOTS, r[TREE_SPOTS], sum = 0;
    for (int k = 0; k < TREE_SPOTS; k++)
        r[k] = tree_rank(book, branch * TREE_SPOTS + k);
    r[node % TREE_SPOTS] = rank;
    if (rank && tree_twin(node) >= 0)
        r[tree_twin(node) % TREE_SPOTS] = 0;
    uint32_t bits = USED | r[SPOT_M] << 7;
    for (int k = 0; k < 7; k++)
        bits |= (uint32_t)r[pairs[k]] << (8 + 2 * k);
    bits += (r[SPOT_B1] ? r[SPOT_B1] + 2 : r[SPOT_A1]) + 5 * (r[SPOT_B2] ? r[SPOT_B2] + 2 : r[SPOT_A2])
            + 25 * r[SPOT_P5];
    for (int k = 0; k < TREE_SPOTS; k++)
        sum += r[k];
    if (!sum)
        bits = 0;
    book->rank[branch * 3] = bits >> 16;
    book->rank[branch * 3 + 1] = bits >> 8;
    book->rank[branch * 3 + 2] = bits;
}

int tree_spent(const SkillBook *book, int branch)
{
    uint32_t bits = bits_of(book, branch);
    int sum = 0;
    for (int k = 0; bits && k < TREE_SPOTS; k++)
        sum += unpack(bits, k);
    return sum;
}

static bool upper(const SkillBook *book, int branch)
{
    for (int k = UPPER; k < TREE_SPOTS; k++)
        if (tree_rank(book, branch * TREE_SPOTS + k))
            return true;
    return false;
}

int tree_main(const SkillBook *book)
{
    int full = -1, fulls = 0;
    for (int b = 0; b < SKILL_BRANCHES; b++)
    {
        if (upper(book, b) || tree_spent(book, b) > SIDE_MAX)
            return b;
        if (tree_spent(book, b) == SIDE_MAX)
        {
            full = b;
            fulls++;
        }
    }
    // Ha kettő is a határon áll, a következő pont dönt.
    return fulls == 1 ? full : -1;
}

const SkillDef *tree_skill(int class_id, int node)
{
    for (int t = 0; t < SKILL_TIERS; t++)
        if (node >= 0 && node < TREE_NODES && node % TREE_SPOTS == skill_spots[t])
            return skill_at(class_id, node / TREE_SPOTS * SKILL_TIERS + t);
    return NULL;
}

bool tree_valid(const SkillBook *book, const Progress *progress)
{
    int mains = 0;
    for (int b = 0; b < SKILL_BRANCHES; b++)
    {
        uint32_t bits = bits_of(book, b);
        if (bits && ((bits & USED) != USED || (bits & 127) > 124))
            return false;
        mains += upper(book, b) || tree_spent(book, b) > SIDE_MAX;
        for (int k = 0; k < TREE_SPOTS; k++)
        {
            int below = 0;
            if (!unpack(bits, k))
                continue;
            for (int n = 0; n < TREE_SPOTS; n++)
                if (spots[n].gate < spots[k].gate)
                    below += unpack(bits, n);
            if (unpack(bits, k) > spots[k].max || below < spots[k].gate)
                return false;
        }
    }
    return mains <= 1 && skill_points_left(progress, book) >= 0;
}

int skill_rank(const SkillBook *book, const SkillDef *skill)
{
    return skill ? tree_rank(book, skill->branch * TREE_SPOTS + skill_spots[skill->tier]) : 0;
}

int skill_points_left(const Progress *progress, const SkillBook *book)
{
    int left = progress_skill_points(progress);
    for (int b = 0; b < SKILL_BRANCHES; b++)
        left -= tree_spent(book, b);
    return left;
}

bool skill_can_learn(const SkillBook *book, const Progress *progress, int node)
{
    if (node < 0 || node >= TREE_NODES || skill_points_left(progress, book) <= 0)
        return false;
    int branch = node / TREE_SPOTS, spot = node % TREE_SPOTS, spent = tree_spent(book, branch);
    int best = tree_main(book), twin = tree_twin(node);
    if (tree_rank(book, node) >= spots[spot].max || spent < spots[spot].gate
        || (twin >= 0 && tree_rank(book, twin)))
        return false;
    // A mellékágak a felénél megállnak.
    return (spot < UPPER && spent < SIDE_MAX) || (best >= 0 ? best == branch : spot >= UPPER);
}

bool skill_learn(SkillBook *book, const Progress *progress, int node)
{
    if (!skill_can_learn(book, progress, node))
        return false;
    tree_set(book, node, tree_rank(book, node) + 1);
    return true;
}

void skill_defaults(SkillBook *book, SkillBar *bar, const Progress *progress)
{
    // Minden ág első képessége, amennyire futja. A többi pont szabad.
    *book = (SkillBook){ { 0 } };
    *bar = (SkillBar){ { 0 }, { 0 } };
    for (int b = 0; b < SKILL_BRANCHES; b++)
        if (skill_learn(book, progress, b * TREE_SPOTS + SPOT_S1))
            bar->id[b] = skill_at(progress->class_id, b * SKILL_TIERS)->id;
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

    // Rangonként +15% sebzés és gyógyítás. A többi hatás nem erősebb, hanem
    // ennyivel hosszabb lesz.
    int rank_pct = 100 + 15 * (rank - 1);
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
