// Amit a gazda számol, de a karakteré: szint, garas, képességfa, napló. Ez megy a
// mentésbe, és ezt viszi magával a kobold, ha egy társ játékához csatlakozik.
// Csatlakozáskor a PlayerPacket három bájtos darabjaiban utazik.

#ifndef CARRY_H
#define CARRY_H

#include "journal.h"
#include "loot.h"
#include "skills.h"

typedef struct
{
    uint32_t xp;
    uint16_t garas, bond;
    uint8_t class_id, level, potions, kills;
    uint8_t bar[SKILL_SLOTS], rank[SKILL_NODES];
    Journal journal;
    uint8_t spare[2];
} Carry;

_Static_assert(sizeof(Carry) == 40, "A Carry mérete a mentés és a protokoll része");

#define GARAS_MAX  65000
#define START_GARAS 60000 // Új koboldé. Próbaérték, hogy mindent ki lehessen próbálni
#define BOND_MAX   999
#define CARRY_POTIONS 9

Carry carry_new(int class_id, int level); // Alap képességekkel
// Mentésből vagy hálózatról jött adat rendbe tétele. Sosem utasít el.
void carry_clean(Carry *carry, int class_id);

// A darabok száma prím, így akkor is mind odaér, ha a gazda csak minden n.
// csomagot kapja el.
#define PIECE      3
#define PIECES     19
#define PIECE_WORN 14 // Innen a viselt tárgyak képe, ezt a társak is olvassák

typedef struct
{
    uint32_t have; // Melyik darab van meg
    uint8_t data[PIECE * PIECES];
} PieceBox;

void carry_pack(const Carry *carry, const Item worn[SLOT_COUNT], uint8_t out[PIECE * PIECES]);
void piece_add(PieceBox *box, int part, const uint8_t bytes[PIECE]);
// Igaz, ha mind megjött és ép. Hibásnál elölről kezdi a gyűjtést.
bool piece_carry(PieceBox *box, Carry *out);
bool piece_worn(PieceBox *box, Item worn[SLOT_COUNT]); // Csak típus és ritkaság, fegyver nélkül

#endif
