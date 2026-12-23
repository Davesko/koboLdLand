// Hogy állok a három családdal. A mentés része; a szabályok a mafia modulban.

#ifndef MAFIA_TIES_H
#define MAFIA_TIES_H

#include <stdint.h>

typedef enum { FAMILY_HAND, FAMILY_SPOON, FAMILY_SOCK, FAMILIES } FamilyId;

typedef struct
{
    int8_t trust[4];  // -100: vadásznak rám, 100: családtag. A negyedik tartalék
    uint8_t job;      // A vállalt munka sorszáma + 1, 0: nincs
    uint8_t job_of;   // Melyik családnak
    uint8_t job_got;  // Ennyi van meg belőle
    uint8_t jobs;     // Eddig ennyit végeztem el
    uint16_t guard;   // Védelem: ennyi perc van hátra belőle
    uint8_t guard_of, spare[5];
} MafiaTies;
_Static_assert(sizeof(MafiaTies) == 16, "A MafiaTies mérete a mentés része");

extern MafiaTies ties_mine;
void ties_clean(MafiaTies *t); // Sérült vagy régi mentés után is érvényes legyen

#endif
