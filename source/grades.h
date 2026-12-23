// Végjáték: az 50. szinttől a csarnokoknak fokozatai vannak. Magasabb fokozat:
// erősebb ellenfelek, hetente váltó különös szabályok, jobb zsákmány.
// A legjobb teljesített fokozat a karakterrel utazik (Carry.grade).

#ifndef GRADES_H
#define GRADES_H

#include <stdbool.h>
#include <stdint.h>

#include "loot.h"

#define GRADE_MAX   10
#define GRADE_LEVEL LEVEL_MAX // Ettől a szinttől választható
#define GRADE_TWICE 5         // Ettől a fokozattól két szabály él egyszerre

typedef enum
{
    RULE_NONE,
    RULE_BURST,   // Aki elesik, az felrobban
    RULE_RAGE,    // Harmad élet alatt gyorsabban ütnek
    RULE_VAMPIRE, // Az ütésük gyógyítja őket
    RULE_SWIFT,   // Mind gyors
    RULE_RAIN,    // Időnként a talpatok alá csap valami
    RULE_TRICKS,  // A főellenség kétszer annyit trükközik
    RULE_COUNT,
} RuleId;

typedef struct
{
    uint8_t grade;    // 0: rendes csarnok, MAP_LIVE bittel egy kincses térkép szintje
    uint8_t rules[2]; // A hét szabályai, fokozat nélkül is látszanak. Térképnél a szabály és a mag
} GradeView;

struct NetParty;

void grades_week(struct NetParty *p, uint32_t week); // A gazda órája szerinti hét
void grades_ask(struct NetParty *p, int i, int grade);
void grades_ask_map(struct NetParty *p, int i, int level, int seed); // Lásd maps.h
void grades_enter(struct NetParty *p); // Egy csapat belépett
void grades_leave(struct NetParty *p);
bool grade_rule(const struct NetParty *p, RuleId rule); // Most, ebben a csarnokban él-e
void grades_mob(struct NetParty *p, int slot);          // Felerősíti a frissen termett szörnyet
void grades_kill(struct NetParty *p, int j);
void grades_reward(struct NetParty *p, int i, int j);   // Az úr halálakor, játékosonként
void grades_tick(struct NetParty *p);                   // Amíg valaki csarnokban van
const char *rule_text(int rule);

#endif
