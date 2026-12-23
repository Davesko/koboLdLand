#include "stash.h"

#include "craft_work.h"
#include "pocket.h"
#include "ui.h"

int stash_stuff(int kind)
{
    return kind >= JUNK_BASE ? pocket_mine[kind - JUNK_BASE] : craft_have(&craft_mine, kind);
}

int stash_list(const Hero *hero, uint16_t entries[STASH_MAX])
{
    int n = 0;
    for (int i = 0; i < hero->bag_size; i++)
        if (hero->bag[i].base_id)
            entries[n++] = i;
    for (int id = 1; id < MAT_END; id++)
        if (craft_material(id) && stash_stuff(id))
            entries[n++] = STASH_STUFF + id;
    for (int id = 1; id < GOOD_END; id++)
        if (craft_good(id) && stash_stuff(GOOD_BASE + id))
            entries[n++] = STASH_STUFF + GOOD_BASE + id;
    for (int id = 1; id < JUNK_END; id++)
        if (junk_def(id) && pocket_mine[id])
            entries[n++] = STASH_STUFF + JUNK_BASE + id;
    return n;
}

int stash_count(const Hero *hero, int entry)
{
    return entry >= STASH_STUFF ? stash_stuff(entry - STASH_STUFF) : !!hero->bag[entry].base_id;
}

const char *stash_name(const Hero *hero, int entry)
{
    int kind = entry - STASH_STUFF;
    return kind < 0 ? ui_name(content_item(hero->bag[entry].base_id)->name)
           : kind >= JUNK_BASE ? junk_def(kind - JUNK_BASE)->name : craft_kind_name(kind);
}

int stash_worth(int kind)
{
    const MaterialDef *mat = craft_material(kind);
    const GoodDef *good = craft_good(kind - GOOD_BASE);
    if (kind >= JUNK_BASE)
        return junk_def(kind - JUNK_BASE) ? junk_def(kind - JUNK_BASE)->price : 0;
    if (mat)
    {
        static const uint8_t tiers[TIERS + 1] = { 6, 3, 6, 11, 18 };
        return kind == MAT_BOSSHEART ? 120 : kind == MAT_SCROLL ? 60 : kind == MAT_NOTE ? 30
               : kind >= MAT_GOLDNUGGET && kind <= MAT_ANGELHAIR ? 70 : tiers[mat->tier];
    }
    if (!good)
        return 0;
    static const uint8_t kinds[] = {
        [GOOD_HEAL] = 14, [GOOD_SMOKE] = 14, [GOOD_BREW] = 22, [GOOD_MEAL] = 20, [GOOD_TRIP] = 18, [GOOD_OIL] = 20,
        [GOOD_BOMB] = 18, [GOOD_GADGET] = 24, [GOOD_MAGIC] = 200, [GOOD_GEM] = 40, [GOOD_RUNE] = 40,
    };
    return kinds[good->kind];
}

int stash_price(const Hero *hero, int entry)
{
    if (entry >= STASH_STUFF)
        return stash_worth(entry - STASH_STUFF);
    int price = hero->bag[entry].base_id ? item_value(&hero->bag[entry]) : 0;
    return price ? price : !!hero->bag[entry].base_id;
}

bool stash_precious(const Hero *hero, int entry)
{
    int kind = entry - STASH_STUFF;
    if (kind < 0)
        return hero->bag[entry].rarity >= RARITY_RARE;
    const GoodDef *good = craft_good(kind - GOOD_BASE);
    return kind == MAT_BOSSHEART || kind == MAT_SCROLL || kind == MAT_NOTE || (good && good->kind >= GOOD_MAGIC);
}

void stash_remove(Hero *hero, int entry, int count)
{
    int kind = entry - STASH_STUFF;
    if (kind < 0)
        hero_drop(hero, entry);
    else if (kind >= JUNK_BASE)
        pocket_mine[kind - JUNK_BASE] -= count < pocket_mine[kind - JUNK_BASE] ? count : pocket_mine[kind - JUNK_BASE];
    else
        craft_take(&craft_mine, kind, count);
}
