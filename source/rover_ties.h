// Az állandó kalandorok: kik ők, és mire emlékeznek velem kapcsolatban. A mentés része, a
// játékos gépén él. Hogy éppen hol járnak és mit csinálnak, azt a gazda számolja (rovers.h).

#ifndef ROVER_TIES_H
#define ROVER_TIES_H

#include <stdbool.h>
#include <stdint.h>

#include "look.h"

#define ROVERS 16 // Új csak a végére kerülhet, és akkor a mentés is nő

typedef struct
{
    const char *name;
    uint8_t breed, class_id, soul; // BREED_, CLASS_, SOUL_
    uint8_t zeal;                  // A játékos szintjének ennyi %-án jár
} RoverDef;

typedef enum
{
    DEED_NONE,
    DEED_MET,      // Láttuk egymást
    DEED_AIDED,    // Együtt harcoltunk
    DEED_LIFTED,   // Felsegítettem
    DEED_LEFT,     // Otthagytam a földön
    DEED_LOOTED,   // Kiforgattam a zsebét, amíg feküdt
    DEED_INSULTED,
    DEED_SMOKED,
    DEED_LENT,     // Tartozik nekem
    DEED_REPAID,
    DEED_STOLEN,   // Ő lopott meg engem
    DEED_SETTLED,  // Visszakértem
    DEED_GIFT,     // Adott valamit
    DEEDS
} RoverDeed;

typedef struct
{
    int8_t bond;   // -100: ellenség, 100: cimbora
    uint8_t met;   // Hányszor futottunk össze
    uint8_t deed;  // DEED_: az utolsó emlékezetes dolog
    uint8_t level; // Amekkorának utoljára láttam
} RoverTie;

typedef struct { RoverTie tie[ROVERS]; } RoverTies;
_Static_assert(sizeof(RoverTies) == 64, "A RoverTies mérete a mentés része");

#define BOND_FOE    (-25)
#define BOND_FRIEND 30

extern RoverTies rovers_mine;

const RoverDef *rover_def(int who); // Vagy NULL
int rover_level(int who, int level); // Ekkora, ha a játékos szintje level
KoboldLook rover_look(int who);
int rover_weapon(int who, int level);        // ITEM_
int rover_armor(int who, int level, int slot); // ITEM_ vagy 0

void rover_ties_clean(RoverTies *t); // Sérült mentés után is érvényes legyen
void rover_meet(RoverTies *t, int who, int level);
void rover_deed(RoverTies *t, int who, int deed); // Megjegyzi, és a viszony is változik
int rover_mood(const RoverTies *t, int who, int soul); // A viszony a játékos jellemével együtt
const char *rover_bond_name(int bond);

// Garasban. A level a kalandoré.
int rover_loan(int level);
int rover_theft(int level);
int rover_purse(int level); // Ennyi van a zsebében
int rover_present(int level);

#endif
