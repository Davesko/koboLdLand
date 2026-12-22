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

#define SKILL_SLOTS     4  // X, Y, L, R
#define SKILL_BOOK_SIZE 12 // Kasztonként ennyi képesség lesz végül
#define SKILL_RANK_MAX  5

// A képességekre költött pontok. A mentés része, ezért azonosítót tárol.
typedef struct
{
    uint16_t id;    // 0: üres
    uint16_t extra; // Az 1. rangon felüli rangok
} SkillPoints;

typedef struct
{
    SkillPoints entries[SKILL_BOOK_SIZE];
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

// A kaszt képességei a megfelelő szinten, 1. rangon maguktól megnyílnak.
bool skill_unlocked(const Progress *progress, const SkillDef *skill);
int skill_rank(const SkillBook *book, int skill_id);
int skill_points_left(const Progress *progress, const SkillBook *book);
bool skill_rank_up(SkillBook *book, const Progress *progress, int skill_id);

// Hamis, ha nem használható, máshol már fent van, vagy a hely még töltődik.
bool skillbar_equip(SkillBar *bar, const Progress *progress, int slot, int skill_id);
void skillbar_update(SkillBar *bar); // Képkockánként egyszer

int skill_mana_cost(const SkillDef *skill, const Fighter *caster);
SkillResult skill_start(SkillBar *bar, int slot, Fighter *caster);
SkillEffect skill_apply(Rng *rng, const SkillDef *skill, int rank,
                        const Fighter *caster, Fighter *target);

#endif
