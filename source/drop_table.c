#include "drop_table.h"

#include <stdio.h>

#include "craft.h"

static const Drop drops[] = {
#define DROP(mob, type, what, pct) { MOB_##mob, DROP_##type, what, pct },
#include "loot.def"
#undef DROP
};

#define COUNT ((int)(sizeof(drops) / sizeof(drops[0])))
#define OWN_KIND 75 // Ennyi % eséllyel a kasztnak való sima tárgy esik

static const JunkDef junk[JUNK_END] = {
#define JUNK(id, key, name, price) [id] = { name, price },
#include "junk.def"
#undef JUNK
};

const JunkDef *junk_def(int id)
{
    return id > 0 && id < JUNK_END && junk[id].name ? &junk[id] : NULL;
}

const Drop *drop_rows(int mob, int *count)
{
    int first = 0;
    while (first < COUNT && drops[first].mob != mob)
        first++;
    *count = 0;
    while (first + *count < COUNT && drops[first + *count].mob == mob)
        ++*count;
    return *count ? &drops[first] : NULL;
}

bool drop_named(const Drop *d) { return d->type == DROP_ITEM || d->type == DROP_MAT || d->type == DROP_WEAPON; }

int drop_pct(const Drop *d, int class_id, int prof)
{
    if (d->type == DROP_ITEM && !class_can_use(content_class(class_id), content_item(d->what)))
        return d->pct / 4 ? d->pct / 4 : 1;
    if (d->type == DROP_SKIN && !craft_master_of(prof, craft_material(d->what)->group))
        return d->pct * 3 / 10;
    return d->pct;
}

static bool fits(const ItemDef *item, int type, int kind, const ClassDef *cls, int level)
{
    if (item->id >= ITEM_ROOT || item->min_level > level)
        return false;
    bool jewel = item->slot == SLOT_RING || item->slot == SLOT_AMULET || item->id == ITEM_TALISMAN;
    if (type != (jewel ? DROP_JEWEL : item->slot == SLOT_WEAPON ? DROP_WEAPON : DROP_ARMOR))
        return false;
    return jewel || (kind ? (int)item->kind == kind : class_can_use(cls, item));
}

bool drop_item(Rng *rng, const Drop *d, int rarity, int level, int class_id, Item *out)
{
    const ClassDef *cls = content_class(class_id);
    *out = (Item){ 0 };
    if (!cls || level < 1)
        return false;
    if (level > LEVEL_MAX)
        level = LEVEL_MAX;
    if (d->type == DROP_ITEM)
    {
        item_make(rng, d->what, rarity < RARITY_RARE ? RARITY_RARE : rarity, level, out);
        return true;
    }
    if (d->type < DROP_ARMOR)
        return false;
    int kind = rng_chance(rng, OWN_KIND, 100) ? KIND_ANY : d->what, found = 0, id = 0;
    for (int i = 0; i < content_item_count; i++)
        if (fits(&content_items[i], d->type, kind, cls, level) && rng_range(rng, 0, found++) == 0)
            id = content_items[i].id; // Mindegyik egyforma eséllyel marad meg
    if (!id)
        return false;
    item_make(rng, id, loot_rarity(rng, rarity), level, out);
    return true;
}

void drop_name(const Drop *d, char *out, int size)
{
    static const char *kinds[] = {
        "", "kard", "balta", "pajzs", "íj", "tőr", "bot", "pálca", "buzogány", "lemez", "lánc", "bőr", "szövet",
        "lándzsa", "számszeríj", "gömb", "totem", "sarlókör", "kalapács",
    };
    switch (d->type)
    {
        case DROP_JUNK:   snprintf(out, size, "%s", junk_def(d->what)->name); break;
        case DROP_SKIN:
        case DROP_MAT:    snprintf(out, size, "%s", craft_material(d->what)->name); break;
        case DROP_ARMOR:  snprintf(out, size, "Páncél (%s is)", kinds[d->what]); break;
        case DROP_WEAPON: snprintf(out, size, "Fegyver (%s is)", kinds[d->what]); break;
        case DROP_JEWEL:  snprintf(out, size, "Ékszer"); break;
        default:          snprintf(out, size, "%s", content_item(d->what)->name); break;
    }
}
