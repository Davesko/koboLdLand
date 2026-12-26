// Hogy állok a három családdal, és mit vállaltam nekik. A mentés része, a játékos gépén
// él; a bandák mozgását és harcát a gazda számolja (mafia.h).

#ifndef MAFIA_TIES_H
#define MAFIA_TIES_H

#include <stdbool.h>
#include <stdint.h>

#include "jobs.h"

typedef enum { FAMILY_HAND, FAMILY_SPOON, FAMILY_SOCK, FAMILIES } FamilyId;

typedef struct
{
    int8_t trust[FAMILIES]; // -100: vadásznak rám, 100: családtag
    uint8_t job_of;         // Kinek dolgozom, ha a job.type nem 0
    uint16_t guard;         // Védelem: ennyi perc van hátra
    uint8_t guard_of;
    uint8_t jobs;           // Eddig ennyi munkát végeztem el
    Job job;
} MafiaTies;
_Static_assert(sizeof(MafiaTies) == 16, "A MafiaTies mérete a mentés része");

#define TRUST_FEUD   (-30) // Innen lefelé rám támadnak
#define TRUST_FRIEND 50    // Innen felfelé besegítenek a harcban
#define GUARD_MINUTES 20

extern MafiaTies ties_mine;
void ties_clean(MafiaTies *t); // Sérült vagy régi mentés után is érvényes legyen
const char *family_name(int family);
const char *family_rank(int trust); // "Ellenség" ... "Családtag"
int ties_rival(int family);         // Akikkel a legrosszabbul van
void ties_shift(MafiaTies *t, int family, int by); // A riválisuk a felét fordítva kapja
void ties_join(MafiaTies *t, int family); // Az eskü után: ők családnak néznek, a riválisuk ellenségnek
// A gazdának: alsó három bit, kikkel vagyok haragban, felette, kik segítenek.
uint8_t ties_bits(const MafiaTies *t);

// Árak és bérek garasban
int ties_guard_price(int level);
int ties_peace_price(const MafiaTies *t, int family, int level);
int ties_gift_price(int level);

#endif
