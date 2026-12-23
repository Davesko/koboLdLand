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
    KIND_CLOTH,
    KIND_SPEAR, KIND_CROSSBOW, KIND_ORB, KIND_TOTEM, KIND_CHAKRAM, KIND_HAMMER
} KindId;

// Ideiglenes harci hatások.
typedef enum
{
    STATUS_NONE,
    STATUS_STUN,      // Nem mozog és nem támad
    STATUS_SLOW,      // Lassabb mozgás
    STATUS_POISON,    // Sebzés másodpercenként
    STATUS_REGEN,     // Gyógyulás másodpercenként
    STATUS_ATTACK_UP, // Nagyobb támadás
    STATUS_GUARD,     // Kevesebb kapott sebzés
    STATUS_MARK,      // Több kapott sebzés, bárkitől
    STATUS_COUNT
} StatusId;

typedef enum
{
    TARGET_ENEMY,
    TARGET_ENEMY_AREA,
    TARGET_AROUND,
    TARGET_GROUND, // A térképen kijelölt hely
    TARGET_SELF,
    TARGET_ALLY,
    TARGET_PARTY
} TargetId;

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
#define SKILL(id, key, ...) SKILL_##key = id,
#include "skills.def"
#undef SKILL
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

// Fegyverhatások, lásd a content/perks.def fejlécét.
typedef enum
{
    PERK_NONE, PERK_SLOW, PERK_EXECUTE, PERK_POISON, PERK_LEECH, PERK_MANA, PERK_COMBO, PERK_STUN,
    PERK_FAR, PERK_TRIPLE, PERK_MANA3, PERK_HEAL3, PERK_GUARD, PERK_WAVE, PERK_BRAND, PERK_DRAIN, PERK_CHILL
} PerkId;

typedef struct
{
    int item;
    PerkId perk;
    int value;
    const char *text;
} Perk;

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

typedef struct
{
    int id;
    const char *name;
    int class_id;
    int level;        // Ettől a szinttől tanulható
    int branch, tier; // Helye a képességfán, 0-2
    TargetId target;
    int range;        // 16 egység = egy karakter szélessége
    int radius;
    int cooldown;     // Tizedmásodperc
    int mana_pct;
    int damage_pct;
    int heal_pct;
    StatusId status;
    int status_value;
    int status_time;  // Tizedmásodperc
    StatusId combo;   // Ezt használja el a célponton
    int combo_pct;    // Ennyivel nagyobb sebzésért
} SkillDef;

extern const ClassDef content_classes[];
extern const ItemDef content_items[];
extern const AffixDef content_affixes[];
extern const RarityDef content_rarities[];
extern const MobDef content_mobs[];
extern const SkillDef content_skills[];

extern const Perk content_perks[];
extern const int content_perk_count;
extern const int content_class_count;
extern const int content_item_count;
extern const int content_affix_count;
extern const int content_rarity_count;
extern const int content_mob_count;
extern const int content_skill_count;

// Ismeretlen azonosítóra NULL (például más verzióból jövő mentésnél).
const ClassDef *content_class(int id);
int weapon_family(int id); // A hét alapfegyver egyike: ikon, hang és kombó
const Perk *weapon_perk(int id); // Sosem NULL: hatás nélkül PERK_NONE
bool item_unique(int id);
bool item_calling(int id);            // Kasztküldetés jutalma: csak onnan, csak a kasztjának
bool item_plain(int id);              // Sima zsákmány: nem ereklye, nem egyedi, nem készlet
const ItemDef *content_item(int id);
const AffixDef *content_affix(int id);
const RarityDef *content_rarity(int id);
const MobDef *content_mob(int id);
const SkillDef *content_skill(int id);

bool class_can_use(const ClassDef *cls, const ItemDef *item);

#endif
