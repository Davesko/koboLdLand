// Amit a gazda számol, de a karakteré: szint, garas, képességfa, fajta. Ez megy a
// mentésbe, és ezt viszi magával a kobold, ha egy társ játékához csatlakozik.
// Csatlakozáskor a PlayerPacket három bájtos darabjaiban utazik.

#ifndef CARRY_H
#define CARRY_H

#include "den.h"
#include "look.h"
#include "loot.h"
#include "skills.h"

typedef struct
{
    uint32_t xp;
    uint16_t garas, bond;
    uint8_t class_id, level, potions, kills;
    uint8_t bar[SKILL_SLOTS], rank[SKILL_NODES];
    uint8_t breed;    // BREED_
    uint8_t grade;    // A legjobb teljesített csarnokfokozat, lásd grades.h
    uint8_t spare[11];
} Carry;

_Static_assert(sizeof(Carry) == 40, "A Carry mérete a mentés és a protokoll része");

#define GARAS_MAX  65000
#define START_GARAS 60000 // Új koboldé. Próbaérték, hogy mindent ki lehessen próbálni
#define BOND_MAX   999
#define CARRY_POTIONS 9

Carry carry_new(int class_id, int level); // Alap képességekkel
// Mentésből vagy hálózatról jött adat rendbe tétele. Sosem utasít el.
void carry_clean(Carry *carry, int class_id);

#define OUTFIT_QUESTS 16 // LOG_ROOM
#define OUTFIT_READY 0x8000
#define OUTFIT_ID 0x1ff // A sorszám. Az első helyen a 9. bittől a viselt cím, lásd renown.h
#define OUTFIT_TITLE(outfit) ((outfit)->quests[0] >> 9 & 31)
// Ami a társakból látszik. A faces a festett oldalak maszkja, lásd a net modult.
typedef struct
{
    KoboldLook look;
    Item worn[SLOT_COUNT]; // Csak típus, ritkaság és külső, a fegyvernek csak a külseje
    uint32_t faces;
    DenLook den; // Az odúja berendezése
    uint16_t quests[OUTFIT_QUESTS]; // A naplója: sorszám, a kész felső bittel. A közös küldetésekhez,
                                    // külön lapon utazik, lásd net.c
} Outfit;

// A darabok száma prím, így akkor is mind odaér, ha a gazda csak minden n.
// csomagot kapja el.
#define PIECE      4
#define PIECES     29
#define PIECE_WORN 11 // Innen a külseje, ezt a társak is olvassák

typedef struct
{
    uint64_t have; // Melyik darab van meg
    uint8_t data[PIECE * PIECES];
} PieceBox;

// A chips a kaszinó zsetonja, a Carry üres tartalékának helyén utazik.
void carry_pack(const Carry *carry, uint32_t chips, const Outfit *outfit, uint8_t out[PIECE * PIECES]);
void piece_add(PieceBox *box, int part, const uint8_t bytes[PIECE]);
// Igaz, ha mind megjött és ép. Hibásnál elölről kezdi a gyűjtést.
bool piece_carry(PieceBox *box, Carry *out, uint32_t *chips);
bool piece_outfit(PieceBox *box, Outfit *outfit);

#endif
