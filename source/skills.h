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
#define SKILL_NODES    (SKILL_BRANCHES * SKILL_TIERS) // Egy kaszt képességei: ág * 3 + fok

// A képességfa egy ága: három képesség (S) és tíz passzív hely (lásd
// content/talents.def). Az A és a B közül csak az egyik vehető fel.
enum
{
    SPOT_S1, SPOT_P1, SPOT_P2, SPOT_S2, SPOT_A1, SPOT_B1, SPOT_P3,
    SPOT_S3, SPOT_P4, SPOT_A2, SPOT_B2, SPOT_P5, SPOT_M,
    TREE_SPOTS
};
#define TREE_NODES  (SKILL_BRANCHES * TREE_SPOTS) // Hely a fán: ág * TREE_SPOTS + SPOT_
#define BRANCH_MAX  30 // Ennyi pont egy teljes ág
#define SIDE_MAX    15 // A mellékágakba legfeljebb ennyi mehet

// A képességfára költött pontok, ágonként három bájtba csomagolva: így megy a
// mentésbe és a rádióra. Csupa nulla: üres. Olvasni a tree_rank, írni a tree_set tudja.
typedef struct
{
    uint8_t rank[SKILL_NODES];
} SkillBook;

int tree_rank(const SkillBook *book, int node);
void tree_set(SkillBook *book, int node, int rank);
int tree_rank_max(int node);
int tree_gate(int node); // Ennyi pont kell előtte az ágba
int tree_twin(int node); // Amelyikkel együtt nem vehető fel, vagy -1
int tree_spent(const SkillBook *book, int branch);
int tree_main(const SkillBook *book); // A fő ág, vagy -1. Csak ez mehet SIDE_MAX fölé
bool tree_valid(const SkillBook *book, const Progress *progress);
const SkillDef *tree_skill(int class_id, int node); // NULL, ha a hely passzív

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
// A node itt hely a fán. Van rá pont, elég az ágba tett pont, és nem zárja ki más.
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
