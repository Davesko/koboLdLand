// Döntések: egyes küldetések után választani kell, és egy későbbi küldetésnél a
// választás visszaüt vagy megtérül. A mentés része, a játékos gépén él. A szövegek
// és a jutalmak: fate_table.c, az ablakok: fates_ui.c.

#ifndef FATES_H
#define FATES_H

#include <stdbool.h>
#include <stdint.h>

#include "loot.h"

// Amilyen ember a választásból látszik. Három egyforma után jár a rúnája.
typedef enum { SOUL_HEART, SOUL_PURSE, SOUL_TRICK, SOULS } SoulKind;
#define SOUL_NEEDS 3
#define SOUL_PURE  6 // Ennyi egyforma a véglet rúnájához

typedef struct
{
    uint8_t garas;  // A küldetés garasjutalmának %-a
    uint8_t mat, n; // MAT_ és darab
    int8_t family, trust; // FAMILY_, ha a trust nem 0
} FateGain;

typedef struct
{
    const char *label, *hint; // Amit választok, és amit sejteni lehet belőle
    uint8_t soul;
    uint8_t after, pick;      // Csak akkor választható, ha az after. döntésben a pick volt. pick 0: mindig
    FateGain now, later;
    uint16_t item;            // A későbbi jutalom ékszere, vagy 0
    const char *echo[3];      // Ami kiderül
    const char *greet[2];     // Így köszönt utána az, akit érintett
} FateOption;

#define FATE_OPTIONS 3
typedef struct
{
    uint16_t quest, echo; // Ennek a leadása után kérdez, annak a leadása után üt vissza
    const char *who, *title, *ask[2];
    FateOption options[FATE_OPTIONS]; // label nélkül nincs ilyen
} FateDef;

#define FATES 10
#define FATE_BITS 3 // Két bit a választás, egy, hogy a következménye megvolt-e
extern const FateDef fate_defs[FATES];
extern uint64_t fates_mine;

uint64_t fates_clean(uint64_t saved);
int fate_of(int quest);     // Melyik döntés jön e küldetés után, vagy -1
int fate_pick(int fate);    // 1-3, 0: még nem döntött
bool fate_paid(int fate);
const FateOption *fate_choice(int fate); // Amit választott, vagy NULL
bool fate_open(int fate, int pick);      // Választható-e
bool fate_decide(int fate, int pick);    // Hamis, ha már döntött, vagy ezt nem lehet
bool fate_settle(int fate);              // A következménye megvolt. Hamis, ha nem járt

int fate_soul(int soul);        // Hány ilyen döntése volt
bool fate_rune_ready(int rune);   // SOUL_ vagy a boons.h RUNE_ sorszáma
const char *soul_name(int soul);
int fates_soul(void);             // Az uralkodó jelleme, vagy FATES_NEW, FATES_MIXED
enum { FATES_NEW = -2, FATES_MIXED };
const char *fates_title(void);    // Ahogy a nép ismeri
const char *const *fate_greet(const char *npc); // Két sor, vagy NULL
bool fate_item(int fate, int level, Item *out); // Ékszer a következményhez
void fate_jewel(int id, int level, Item *out);

#endif
