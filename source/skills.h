// Képességek: a négy felszerelt hely, töltési idő, manaköltség és hatás.
//
// Használat: skill_start() ellenőriz és fizet, majd a világ a SkillDef célzása,
// hatótávja és sugara szerint kiválasztja a célpontokat, és mindegyikre
// meghívja a skill_apply()-t. Célpontot igénylő képességnél a hatótávot a
// skill_start() előtt kell megnézni, különben a mana kárba vész.

#ifndef SKILLS_H
#define SKILLS_H

#include "combat.h"
#include "content.h"
#include "rng.h"
#include "stats.h"

#define SKILL_SLOTS    4
#define SKILL_BRANCHES 3
#define SKILL_TIERS    3
#define SKILL_NODES    (SKILL_BRANCHES * SKILL_TIERS) // Hely a fán: ág * 3 + fok
#define SKILL_RANK_MAX 5

// A képességfára költött pontok: rang helyenként, 0: nincs megtanulva.
typedef struct
{
    uint8_t rank[SKILL_NODES];
} SkillBook;

typedef struct
{
    uint16_t id[SKILL_SLOTS]; // 0: üres hely
    uint16_t cooldown[SKILL_SLOTS]; // Hátralévő képkockák
} SkillBar;

typedef enum
{
    SKILL_OK,
    SKILL_EMPTY,
    SKILL_CANNOT_ACT,
    SKILL_COOLDOWN,
    SKILL_NO_MANA
} SkillResult;

typedef struct
{
    Hit hit;
    int healed;
} SkillEffect;

// A kaszt képessége a fa egy helyén, vagy NULL.
const SkillDef *skill_at(int class_id, int node);
int skill_node(const SkillDef *skill);
const char *skill_branch(int class_id, int branch); // Az ág neve

int skill_rank(const SkillBook *book, const SkillDef *skill);
int skill_points_left(const Progress *progress, const SkillBook *book);
// Van rá pont, elég a szint, és megvan az ág előző foka.
bool skill_can_learn(const SkillBook *book, const Progress *progress, int node);
bool skill_learn(SkillBook *book, const Progress *progress, int node);
// Kezdő kiosztás: négy képesség a gombokon, a többi pont szabad.
void skill_defaults(SkillBook *book, SkillBar *bar, const Progress *progress);

// Hamis, ha nincs megtanulva, vagy valamelyik érintett hely még töltődik.
// Ha máshol már fent van, a két hely helyet cserél. 0: üres.
bool skillbar_equip(SkillBar *bar, const SkillBook *book, int class_id, int slot, int skill_id);
void skillbar_update(SkillBar *bar); // Képkockánként egyszer

int skill_mana_cost(const SkillDef *skill, const Fighter *caster);
SkillResult skill_start(SkillBar *bar, int slot, Fighter *caster);
SkillEffect skill_apply(Rng *rng, const SkillDef *skill, int rank,
                        const Fighter *caster, Fighter *target);

#endif
