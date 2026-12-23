// A képességfa magyarázatai teljes mondatokban. A szöveg a content/ számaiból
// készül, így akkor is igaz marad, ha valaki átír egy értéket.

#ifndef SKILL_TEXT_H
#define SKILL_TEXT_H

#include "content.h"
#include "talents.h"

#define LESSON_SIZE 420

const char *skill_sort(const SkillDef *skill);  // "Elsüthető: támad" és társai
const char *skill_how(const SkillDef *skill);   // Hogyan kell használni, egy mondat
void skill_lesson(const SkillDef *skill, int rank, int max_mana, char *out, int size);

#define TALENT_SORT "Magától hat"
#define TALENT_HOW  "Erősítés: ha megtanultad, mindig működik. Nem kell megnyomni."
const char *talent_lesson(const Talent *talent); // Mit jelent a gyakorlatban

#endif
