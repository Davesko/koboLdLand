#include "content.h"

#include <stddef.h>

#define COUNT(array) ((int)(sizeof(array) / sizeof((array)[0])))
#define KIND(kind) (1u << KIND_##kind)

const ClassDef content_classes[] = {
#define CLASS(id, key, name, main, s, a, i, t, gs, ga, gi, gt, kinds) \
    { id, name, main, { s, a, i, t }, { gs, ga, gi, gt }, kinds },
#include "classes.def"
#undef CLASS
};
const int content_class_count = COUNT(content_classes);

const ItemDef content_items[] = {
#define ITEM(id, key, name, slot, kind, level, attack, armor) \
    { id, name, SLOT_##slot, KIND_##kind, level, attack, armor },
#include "items.def"
#undef ITEM
};
const int content_item_count = COUNT(content_items);

const AffixDef content_affixes[] = {
#define AFFIX(id, key, name, stat, min, max, scales) \
    { id, name, stat, min, max, scales },
#include "affixes.def"
#undef AFFIX
};
const int content_affix_count = COUNT(content_affixes);

const RarityDef content_rarities[] = {
#define RARITY(id, key, name, weight, power, affixes) \
    { id, name, weight, power, affixes },
#include "rarities.def"
#undef RARITY
};
const int content_rarity_count = COUNT(content_rarities);

const MobDef content_mobs[] = {
#define MOB(id, key, name, lmin, lmax, hp, attack, armor, xp, drop, rarity) \
    { id, name, lmin, lmax, hp, attack, armor, xp, drop, rarity },
#include "mobs.def"
#undef MOB
};
const int content_mob_count = COUNT(content_mobs);

const SkillDef content_skills[] = {
#define SKILL(id, key, name, cls, level, branch, tier, target, range, radius, cooldown, mana, \
              damage, heal, status, value, time, combo, bonus) \
    { id, name, cls, level, branch, tier, TARGET_##target, range, radius, cooldown, mana, \
      damage, heal, STATUS_##status, value, time, STATUS_##combo, bonus },
#include "skills.def"
#undef SKILL
};
const int content_skill_count = COUNT(content_skills);

// Sorszámok a táblákban. A keresés ezért switch: a kétszer kiosztott
// azonosító így fordítási hiba, nem rejtett hiba.
enum
{
#define CLASS(id, key, ...) INDEX_CLASS_##key,
#include "classes.def"
#undef CLASS
};

enum
{
#define ITEM(id, key, ...) INDEX_ITEM_##key,
#include "items.def"
#undef ITEM
};

enum
{
#define AFFIX(id, key, ...) INDEX_AFFIX_##key,
#include "affixes.def"
#undef AFFIX
};

enum
{
#define RARITY(id, key, ...) INDEX_RARITY_##key,
#include "rarities.def"
#undef RARITY
};

enum
{
#define MOB(id, key, ...) INDEX_MOB_##key,
#include "mobs.def"
#undef MOB
};

enum
{
#define SKILL(id, key, ...) INDEX_SKILL_##key,
#include "skills.def"
#undef SKILL
};

const ClassDef *content_class(int id)
{
    switch (id)
    {
#define CLASS(id, key, ...) case id: return &content_classes[INDEX_CLASS_##key];
#include "classes.def"
#undef CLASS
    }
    return NULL;
}

const ItemDef *content_item(int id)
{
    switch (id)
    {
#define ITEM(id, key, ...) case id: return &content_items[INDEX_ITEM_##key];
#include "items.def"
#undef ITEM
    }
    return NULL;
}

const AffixDef *content_affix(int id)
{
    switch (id)
    {
#define AFFIX(id, key, ...) case id: return &content_affixes[INDEX_AFFIX_##key];
#include "affixes.def"
#undef AFFIX
    }
    return NULL;
}

const RarityDef *content_rarity(int id)
{
    switch (id)
    {
#define RARITY(id, key, ...) case id: return &content_rarities[INDEX_RARITY_##key];
#include "rarities.def"
#undef RARITY
    }
    return NULL;
}

const MobDef *content_mob(int id)
{
    switch (id)
    {
#define MOB(id, key, ...) case id: return &content_mobs[INDEX_MOB_##key];
#include "mobs.def"
#undef MOB
    }
    return NULL;
}

const SkillDef *content_skill(int id)
{
    switch (id)
    {
#define SKILL(id, key, ...) case id: return &content_skills[INDEX_SKILL_##key];
#include "skills.def"
#undef SKILL
    }
    return NULL;
}

bool class_can_use(const ClassDef *cls, const ItemDef *item)
{
    return item->kind == KIND_ANY || (cls->kinds & (1u << item->kind)) != 0;
}

int weapon_family(int id)
{
    static const int family[]={ITEM_SWORD,ITEM_BOW,ITEM_WAND,ITEM_STAFF,ITEM_DAGGER,ITEM_MACE};
    if(id>=ITEM_SPEAR && id<=ITEM_HAMMER) return family[id-ITEM_SPEAR];
    return id>=ITEM_RUNE_SWORD && id<=ITEM_RUNE_MACE ? ITEM_SWORD+id-ITEM_RUNE_SWORD : id;
}
