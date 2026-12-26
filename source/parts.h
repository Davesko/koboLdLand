// Alkatrészekből készült tárgyak. A fő anyag adja a szintet és a színt, a kötés egy
// tulajdonságot, a dísz egy fogást: olyan hatást, amit zsákmány nem tud. Mind a
// három a tárgy negyedik tulajdonságának helyén utazik, így a tárgy mérete nem nő.

#ifndef PARTS_H
#define PARTS_H

#include "loot.h"

typedef enum { PART_MAIN, PART_BIND, PART_DECO, PART_COUNT } PartId;

// A fogások. A sorrend a mentés és a protokoll része, a viselteké egy 16 bites maszk.
typedef enum
{
    KNACK_NONE,
    KNACK_FIRE, KNACK_FROST, KNACK_VENOM,       // Elemek
    KNACK_TWIN, KNACK_SPRING, KNACK_THORN, KNACK_SHELL, // Harci fogások
    KNACK_SWIFT, KNACK_GREED, KNACK_HARVEST, KNACK_NOSE, // Kényelem
    KNACK_TALK, KNACK_FUME, KNACK_BURP,         // Bolondságok
    KNACK_COUNT
} KnackId;
#define KNACK_BIT(knack) (1u << (knack))
_Static_assert(KNACK_COUNT <= 16, "A fogások maszkja 16 bites");

#define MAIN_COUNT 5  // Négy fok és a ritka
#define BIND_COUNT 11 // A 0. mindkettőnél: nincs
#define DECO_COUNT 11

typedef struct
{
    uint8_t group; // GROUP_: miből van a fő része
    uint8_t main, bind, deco;
    bool heart;    // Főnökszív van benne
} Parts;

int parts_material(const Parts *parts, PartId part); // MAT_, 0: nincs ilyen része
int parts_need(const Parts *parts, PartId part, int base_id); // Hány darab kell belőle
int parts_skill(const Parts *parts); // Ekkora mesterségszint kell az anyagaihoz
int parts_level(const Parts *parts); // Legfeljebb ekkora szintű lesz belőle a tárgy
const char *parts_name(PartId part, int base_id); // "Penge", "Markolat"...
int parts_group(int prof); // Ennek a mesterségnek mi a fő anyaga
#define HEART_SKILL 225 // Ettől tud a szívvel bánni

KnackId parts_knack(const Parts *parts, int base_id);
const char *knack_name(int knack);
const char *knack_text(int knack);
bool knack_stat(int knack, int *stat, int *value, bool *scales); // Egy kis ráadás, ha van

void parts_make(Rng *rng, int base_id, int rarity, int level, const Parts *parts, Item *out);
void parts_apply(Item *item, const Parts *parts); // Kész tárgyra: a részeiből jövő tulajdonságok
bool parts_of(const Item *item, Parts *out);      // Hamis: zsákmány, nem készített
bool parts_valid(const Item *item);
KnackId item_knack(const Item *item);
extern unsigned knack_mine; // A sajátjaim, a képernyőnek
unsigned parts_worn(const Item *worn); // SLOT_COUNT hely. A fogások maszkja

// A társak csak a tárgy magját látják: abból is kiderül, miből van.
int parts_seed(const Parts *parts);
void parts_from_seed(int seed, Parts *out); // Csak a kinézethez elég
void parts_show(Item *item);                // Magból: készített tárgynak látsszon

#endif
