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
    uint8_t extra;  // Rúna, kő, külső vagy festés, lásd az EXTRA_ listát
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
enum { EXTRA_RUNE, EXTRA_GEM, EXTRA_SEED, EXTRA_PAINT };

// A példány külseje ebből jön, lásd gear.h. 0: még nincs neki (régi mentés).
enum { SEED_RAG = 1, SEED_FIRST };
static inline int item_seed(const Item *item) { return item->affixes[EXTRA_SEED].extra; }
void item_set_seed(Item *item, uint32_t mix); // Tetszőleges számból SEED_FIRST-255

// Festett tárgynál a rajza helye + 1, lásd paint.h. A rajz a tárgy gazdájánál
// van, ezért ha a tárgy máshoz kerül, 0 lesz.
#define ITEM_ART_MAX 12
static inline int item_paint(const Item *item) { return item->affixes[EXTRA_PAINT].extra; }

// Alkatrészekből készült: a negyedik tulajdonság helyén a részei vannak, lásd parts.h.
#define ITEM_CRAFTED 64
static inline bool item_crafted(const Item *item) { return item->affixes[ITEM_AFFIX_MAX - 1].id >= ITEM_CRAFTED; }

// Újrakovácsolt tárgy megtartja a régi rúnáját, kövét és külsejét.
void item_keep_extras(Item *item, const Item *old);
// A craft modul adja: hamis, ha ez nem rúna és nem kő.
bool item_extra(int good, int *stat, int *value, bool *scales);

// Mentésből vagy hálózatról jött tárgy ellenőrzése.
bool item_valid(const Item *item);

// Hozzáadja a tárgy értékeit. Üres vagy érvénytelen tárgynál nem csinál semmit.
void item_add_stats(const Item *item, Stats *stats);

int loot_rarity(Rng *rng, int min_rarity); // Súlyok szerint, legalább ennyi

// Egy játékos saját lootja egy megölt mobból. Játékosonként egyszer hívd.
// Hamis, ha nem esett semmi. Csak a kaszt által használható tárgy eshet.
bool loot_roll(Rng *rng, const MobDef *mob, int mob_level, int class_id,
               Item *out);

#endif
