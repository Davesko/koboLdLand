#include "prizes.h"

#include "hall.h"
#include "net_party.h"
#include "regions.h"

int prize_xp(const Quest *q)
{
    // A szint egy része, a többit a harc, a dungeonök és minden más adja.
    static const uint8_t pct[] = { 26, 28, 42, 50 };
    int level = q->level < LEVEL_MAX ? q->level : LEVEL_MAX - 1;
    return (int)xp_to_next(level) * (pct[q->prize] + (q->group ? 12 : 0)) / 100;
}

int prize_garas(const Quest *q) { return (20 + q->level * 8) * (q->prize == PRIZE_GIFT ? 4 : q->prize == PRIZE_CHOICE ? 2 : 1); }
int prize_drinks(const Quest *q) { return q->prize == PRIZE_DRINKS ? 2 : 0; }

bool prize_item(const Quest *q, int class_id, int k, Item *out)
{
    // Kasztfegyver vagy a fő páncélja, aztán egy másik helyre való, végül ékszer.
    const ClassDef *cls = content_class(class_id);
    if (q->prize == PRIZE_GIFT && !k && cls && quest_class(q->id) == class_id)
    {
        // A történet vége a legendás fegyver, a közepe az ékszer.
        bool last = (q->id - QUEST_CLASSES) % CLASS_STEPS == CLASS_STEPS - 1;
        Rng rng;
        rng_init(&rng, q->id * 7919u);
        item_make(&rng, (last ? ITEM_CALL_WARRIOR : ITEM_CALL_WARRIOR_JEWEL) + class_id - 1,
                  last ? RARITY_LEGENDARY : RARITY_HEROIC, q->level, out);
        return true;
    }
    if (q->prize != PRIZE_CHOICE || (unsigned)k >= PRIZE_ITEMS || !cls)
        return false;
    Rng rng;
    rng_init(&rng, q->id * 7919u + class_id * 131 + k * 17);
    int first = !k ? (q->id & 1 ? SLOT_WEAPON : SLOT_BODY) : -1, best = 0, found = 0, top = 0;
    for (int turn = 0; turn < 2 && !best; turn++)
        for (int i = 0; i < content_item_count; i++)
        {
            const ItemDef *item = &content_items[i];
            bool jewel = item->slot == SLOT_RING || item->slot == SLOT_AMULET;
            bool fits = turn ? true : first >= 0 ? (int)item->slot == first
                        : k == 1 ? !jewel && item->slot != SLOT_WEAPON && item->slot != SLOT_BODY : jewel;
            if (!fits || !item_plain(item->id) || item->min_level > q->level + 1 || !class_can_use(cls, item))
                continue;
            if (item->min_level > top)
                top = item->min_level, found = 0;
            if (item->min_level == top && !rng_range(&rng, 0, found++))
                best = item->id;
        }
    if (!best)
        return false;
    item_make(&rng, best, quest_region(q->id) == REGIO_GROUP ? RARITY_LEGENDARY : q->level >= 25 ? RARITY_HEROIC : RARITY_RARE, q->level, out);
    return true;
}

int prize_daily_garas(int rank) { return 300 + 100 * rank; }

static int land_level(int land)
{
    int top = 1;
    for (int i = 0; i < quest_count; i++)
        if (quest_region(quest_at(i)->id) == land && quest_at(i)->level > top)
            top = quest_at(i)->level;
    return top;
}

int prize_land_garas(int land) { return 500 + 40 * land_level(land); }

// A vidék szintjéhez illő, a kasztnak való tárgy, a legnehezebb vidékeken legendás.
bool prize_land_item(int land, int class_id, Item *out)
{
    Quest whole = { .id = land * QUEST_BLOCK + 1, .level = land_level(land), .prize = PRIZE_CHOICE };
    if (whole.level > 48)
        whole.id = QUEST_GROUPS;
    return prize_item(&whole, class_id, land % PRIZE_ITEMS, out);
}

// Nagy bónusz, de az alacsony szintű dungeon magas szinten keveset ér.
int prize_hall_xp(int hall, int level)
{
    int top = hall_level(hall) + 6;
    level = level < LEVEL_MAX ? level : LEVEL_MAX - 1;
    return (int)xp_to_next(level < top ? level : top) * 45 / 100;
}

void prize_pay(NetParty *p, int i, int arg, int arg2)
{
    NetReward *r = &p->view.rewards[i];
    if (arg2 & PRIZE_HALL)
    {
        if (arg < HALL_COUNT)
            party_gain(p, i, prize_hall_xp(arg, r->progress.level), 60 + 12 * hall_level(arg));
        return;
    }
    if (arg2 & PRIZE_LAND)
    {
        Item gift;
        if (arg >= REGIO_HALLS)
            return;
        party_gain(p, i, xp_to_next(r->progress.level) / 4, prize_land_garas(arg));
        if (prize_land_item(arg, r->progress.class_id, &gift))
            party_give(p, i, &gift);
        return;
    }
    const Quest *q = quest_def(arg | (arg2 & 1) << 8);
    if (!q)
        return;
    if (arg2 & PRIZE_DAILY)
    {
        party_gain(p, i, prize_xp(q), prize_daily_garas(arg2 >> 1 & 3));
        return;
    }
    if (arg2 & PRIZE_HELP)
    {
        party_gain(p, i, prize_xp(q) / 8, 10 + 2 * q->level);
        party_event(p, i, EVENT_HELP);
        return;
    }
    party_gain(p, i, prize_xp(q), prize_garas(q));
    r->potions = r->potions + prize_drinks(q) > DRINK_MAX ? DRINK_MAX : r->potions + prize_drinks(q);
    Item item;
    if (prize_item(q, r->progress.class_id, arg2 >> 1 & 3, &item))
        party_give(p, i, &item);
}
