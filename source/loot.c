#include "loot.h"

#include <string.h>

#include "parts.h"

void item_set_seed(Item *item, uint32_t mix)
{
    mix = (mix ^ mix >> 15) * 0x2c1b3c6du;
    item->affixes[EXTRA_SEED].extra = SEED_FIRST + (mix >> 8) % (256 - SEED_FIRST);
}

void item_make(Rng *rng, int base_id, int rarity, int level, Item *out)
{
    memset(out, 0, sizeof(*out));

    const RarityDef *rar = content_rarity(rarity);
    if (!content_item(base_id) || !rar || level < 1 || level > LEVEL_MAX)
        return;

    out->base_id = base_id;
    out->rarity = rarity;
    out->level = level;
    // Csak belenéz a sorozatba: a külső nem változtat azon, mi esik legközelebb.
    item_set_seed(out, rng->state + base_id * 977);

    // Sorban végigmegyünk a tulajdonságokon, és mindegyiket akkora eséllyel
    // vesszük fel, hogy pont elég legyen. Így egyik sem szerepelhet kétszer.
    int needed = rar->affixes;
    int count = 0;
    for (int i = 0; i < content_affix_count && needed > 0; i++)
    {
        const AffixDef *affix = &content_affixes[i];
        if (!rng_chance(rng, needed, content_affix_count - i))
            continue;

        int value = rng_range(rng, affix->min, affix->max);
        if (affix->scales)
            value = scale_by_level(value, level);
        out->affixes[count].id = affix->id;
        out->affixes[count].value = value;
        count++;
        needed--;
    }
}

bool item_valid(const Item *item)
{
    const RarityDef *rar = content_rarity(item->rarity);
    if (!content_item(item->base_id) || !rar)
        return false;
    if (item->level < 1 || item->level > LEVEL_MAX)
        return false;
    if (item_crafted(item) && !parts_valid(item))
        return false;

    for (int i = 0; i < ITEM_AFFIX_MAX; i++)
    {
        const ItemAffix *affix = &item->affixes[i];
        if (i == ITEM_AFFIX_MAX - 1 && item_crafted(item))
            ;
        else if (i >= rar->affixes ? affix->id != 0 : !content_affix(affix->id))
            return false;
        int stat, value;
        bool scales;
        if (i == EXTRA_SEED || !affix->extra)
            continue;
        if (i == EXTRA_PAINT ? affix->extra > ITEM_ART_MAX : !item_extra(affix->extra, &stat, &value, &scales))
            return false;
    }
    return true;
}

void item_keep_extras(Item *item, const Item *old)
{
    for (int i = 0; i < ITEM_AFFIX_MAX; i++)
        item->affixes[i].extra = old->affixes[i].extra;
    Parts parts;
    if (parts_of(old, &parts))
        parts_apply(item, &parts);
}

void item_add_stats(const Item *item, Stats *stats)
{
    if (!item_valid(item))
        return;

    const ItemDef *base = content_item(item->base_id);
    int pct = content_rarity(item->rarity)->power_pct;
    stats->value[STAT_ATTACK] += scale_by_level(base->attack, item->level) * pct / 100;
    stats->value[STAT_ARMOR] += scale_by_level(base->armor, item->level) * pct / 100;

    for (int i = 0; i < ITEM_AFFIX_MAX; i++)
    {
        const AffixDef *affix = content_affix(item->affixes[i].id);
        if (affix)
            stats->value[affix->stat] += item->affixes[i].value;
        int stat, value;
        bool scales;
        if (i <= EXTRA_GEM && item_extra(item->affixes[i].extra, &stat, &value, &scales))
            stats->value[stat] += scales ? scale_by_level(value, item->level) : value;
    }
    int stat, value;
    bool scales;
    for (int k = 1; k < KNACK_COUNT; k++)
        if (item_knacks(item) & KNACK_BIT(k) && knack_stat(k, &stat, &value, &scales))
            stats->value[stat] += scales ? scale_by_level(value, item->level) : value;
}

int loot_rarity(Rng *rng, int min_rarity)
{
    int total = 0;
    for (int i = min_rarity; i < content_rarity_count; i++)
        total += content_rarities[i].weight;

    int roll = rng_range(rng, 1, total);
    int i = min_rarity;
    while (roll > content_rarities[i].weight)
        roll -= content_rarities[i++].weight;
    return content_rarities[i].id;
}

static bool can_drop(const ItemDef *item, const ClassDef *cls, int level)
{
    return item_plain(item->id) && item->min_level <= level && class_can_use(cls, item);
}

bool loot_roll(Rng *rng, const MobDef *mob, int mob_level, int class_id,
               Item *out)
{
    memset(out, 0, sizeof(*out));

    const ClassDef *cls = content_class(class_id);
    if (!cls || !rng_chance(rng, mob->drop_pct, 100))
        return false;

    // Előbb a hely, aztán a tárgy: a sokféle fegyver így nem szorítja ki a többit.
    int per_slot[SLOT_COUNT] = { 0 };
    int slots = 0;
    for (int i = 0; i < content_item_count; i++)
    {
        const ItemDef *item = &content_items[i];
        if (can_drop(item, cls, mob_level) && per_slot[item->slot]++ == 0)
            slots++;
    }
    if (slots == 0)
        return false;

    int slot = 0;
    for (int skip = rng_range(rng, 0, slots - 1); per_slot[slot] == 0 || skip-- > 0;)
        slot++;

    int pick = rng_range(rng, 0, per_slot[slot] - 1);
    for (int i = 0; i < content_item_count; i++)
    {
        const ItemDef *item = &content_items[i];
        if ((int)item->slot != slot || !can_drop(item, cls, mob_level))
            continue;
        if (pick-- == 0)
        {
            item_make(rng, item->id, loot_rarity(rng, mob->min_rarity),
                      mob_level, out);
            return true;
        }
    }
    return false;
}
