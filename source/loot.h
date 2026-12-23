// Tárgyak és loot. Tárgy = alaptípus + ritkaság + véletlen tulajdonságok.

#ifndef LOOT_H
#define LOOT_H

#include "content.h"
#include "rng.h"
#include "stats.h"

#define ITEM_AFFIX_MAX 4

typedef struct
{
    uint8_t id;     // 0: üres hely
    uint8_t extra;  // Az EXTRA_ helyeken rúna vagy kő: G_ azonosító a goods.def-ből
    uint16_t value; // A már kisorsolt, szinthez igazított érték
} ItemAffix;

// Mentésbe és hálózatra is így mehet: nincs benne mutató, sem kitöltő bájt.
typedef struct
{
    uint16_t base_id; // 0: nincs tárgy
    uint8_t rarity;
    uint8_t level;
    ItemAffix affixes[ITEM_AFFIX_MAX];
} Item;

_Static_assert(sizeof(Item) == 20, "Az Item mérete a mentés része");

void item_make(Rng *rng, int base_id, int rarity, int level, Item *out);

// Melyik tulajdonság extra mezőjében mi van.
enum { EXTRA_RUNE, EXTRA_GEM };
// Újrakovácsolt tárgy megtartja a régi rúnáját és kövét.
void item_keep_extras(Item *item, const Item *old);
// A craft modul adja: hamis, ha ez nem rúna és nem kő.
bool item_extra(int good, int *stat, int *value, bool *scales);

// Mentésből vagy hálózatról jött tárgy ellenőrzése.
bool item_valid(const Item *item);

// Hozzáadja a tárgy értékeit. Üres vagy érvénytelen tárgynál nem csinál semmit.
void item_add_stats(const Item *item, Stats *stats);

// Egy játékos saját lootja egy megölt mobból. Játékosonként egyszer hívd.
// Hamis, ha nem esett semmi. Csak a kaszt által használható tárgy eshet.
bool loot_roll(Rng *rng, const MobDef *mob, int mob_level, int class_id,
               Item *out);

#endif
