// A content/ mappa adatai: típusok, azonosítók és keresés azonosító alapján.

#ifndef CONTENT_H
#define CONTENT_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    STAT_STR,    // Erő
    STAT_AGI,    // Ügyesség
    STAT_INT,    // Értelem
    STAT_STA,    // Állóképesség
    STAT_ATTACK,
    STAT_ARMOR,
    STAT_CRIT,   // Kritikus esély, ezrelék
    STAT_HP,
    STAT_MANA,
    STAT_COUNT
} StatId;

// A sorrend a mentésbe kerül: új hely csak a végére jöhet.
typedef enum
{
    SLOT_WEAPON,
    SLOT_OFFHAND,
    SLOT_HEAD,
    SLOT_BODY,
    SLOT_HANDS,
    SLOT_LEGS,
    SLOT_RING,
    SLOT_AMULET,
    SLOT_COUNT
} SlotId;

typedef enum
{
    KIND_ANY,
    KIND_SWORD,
    KIND_AXE,
    KIND_SHIELD,
    KIND_BOW,
    KIND_DAGGER,
    KIND_STAFF,
    KIND_WAND,
    KIND_MACE,
    KIND_PLATE,
    KIND_MAIL,
    KIND_LEATHER,
    KIND_CLOTH
} KindId;

// Állandó azonosítók, például CLASS_WARRIOR, ITEM_SWORD, MOB_SLIME.
enum
{
#define CLASS(id, key, ...) CLASS_##key = id,
#include "classes.def"
#undef CLASS
#define ITEM(id, key, ...) ITEM_##key = id,
#include "items.def"
#undef ITEM
#define AFFIX(id, key, ...) AFFIX_##key = id,
#include "affixes.def"
#undef AFFIX
#define RARITY(id, key, ...) RARITY_##key = id,
#include "rarities.def"
#undef RARITY
#define MOB(id, key, ...) MOB_##key = id,
#include "mobs.def"
#undef MOB
};

typedef struct
{
    int id;
    const char *name;
    StatId main_stat;    // Ez növeli a támadást
    int base[4];         // STAT_STR..STAT_STA az 1. szinten
    int growth[4];       // Ugyanezek szintenként
    uint32_t kinds;      // Használható fajták bitjei
} ClassDef;

typedef struct
{
    int id;
    const char *name;
    SlotId slot;
    KindId kind;
    int min_level;
    int attack;
    int armor;
} ItemDef;

typedef struct
{
    int id;
    const char *name;
    StatId stat;
    int min;
    int max;
    bool scales;
} AffixDef;

typedef struct
{
    int id;
    const char *name;
    int weight;
    int power_pct;
    int affixes;
} RarityDef;

typedef struct
{
    int id;
    const char *name;
    int min_level;
    int max_level;
    int hp;
    int attack;
    int armor;
    int xp_pct;
    int drop_pct;
    int min_rarity;
} MobDef;

extern const ClassDef content_classes[];
extern const ItemDef content_items[];
extern const AffixDef content_affixes[];
extern const RarityDef content_rarities[];
extern const MobDef content_mobs[];

extern const int content_class_count;
extern const int content_item_count;
extern const int content_affix_count;
extern const int content_rarity_count;
extern const int content_mob_count;

// Ismeretlen azonosítóra NULL (például más verzióból jövő mentésnél).
const ClassDef *content_class(int id);
const ItemDef *content_item(int id);
const AffixDef *content_affix(int id);
const RarityDef *content_rarity(int id);
const MobDef *content_mob(int id);

bool class_can_use(const ClassDef *cls, const ItemDef *item);

#endif
