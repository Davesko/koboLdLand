// A mesterségek küldetéssora: nyolc lépés a mesternél, rangokhoz kötve. A
// játékos gépe vezeti, a jutalmat a gazda adja, lásd craft_net.c.

#ifndef DUTIES_H
#define DUTIES_H

#include "craft.h"

#define DUTY_STEPS 8

typedef enum { DUTY_GATHER, DUTY_CRAFT, DUTY_KILL, DUTY_DELIVER } DutyType;

typedef struct
{
    uint8_t prof, type, what, count;
    const char *title, *story[2];
} DutyDef;

// A mentés része.
typedef struct
{
    uint8_t step;  // Ennyi van készen
    uint8_t taken; // 1: a következőt elvállalta
    uint8_t count;
    uint8_t spare;
} Duty;

extern Duty duty_mine;

const DutyDef *duty_def(int prof, int step); // NULL: nincs több
int duty_skill(int step);    // Ettől a szinttől kapható
int duty_garas(int step);
int duty_xp_pct(int step);   // A következő szinthez kellő XP százaléka
int duty_points(int step);   // Mesterségszint
int duty_recipe(int prof, int step); // Ezt a receptet adja, vagy -1
int duty_prize(int prof, int step);  // Ezt a tárgyat adja, vagy 0
int duty_rank_steps(int rank);       // Ennyi lépés után nyílik a rang

void duty_clean(Duty *duty, const Craft *craft);
void duty_note(const Craft *craft, int type, int what, int n); // Történt valami
int duty_progress(const Duty *duty, const Craft *craft);
bool duty_ready(const Duty *duty, const Craft *craft);
bool duty_offered(const Duty *duty, const Craft *craft); // Elvállalható
const char *duty_verb(const DutyDef *def);
const char *duty_target(const DutyDef *def); // A képernyőre ui_name() kell köré
void duty_reward(int prof, int step, char *out, int size);
void duty_finish(Duty *duty, Craft *craft); // Elviszi a leadottat, ad receptet és szintet

#endif
