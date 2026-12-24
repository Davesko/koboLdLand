#include "shops.h"

#include "look.h"

static const struct { const char *name; uint8_t ware, low, high; } shops[] = {
#define SHOP(id, key, name, ware, low, high) { name, WARE_##ware, low, high },
#include "shops.def"
#undef SHOP
};

const char *shop_name(int shop) { return shops[shop].name; }
int shop_ware(int shop) { return shop >= 0 && shop < SHOP_COUNT ? shops[shop].ware : WARE_ALL; }

static bool sells(int ware, const ItemDef *item)
{
    #define KINDS(...) (kinds & (__VA_ARGS__))
    #define K(name) (1u << KIND_##name)
    uint32_t kinds = 1u << item->kind;
    bool jewel = item->slot == SLOT_RING || item->slot == SLOT_AMULET;
    if (item_unique(item->id) || item->id > ITEM_SUN_SHIELD) // Az egyedi munkák nem eladók
        return false;
    switch (ware)
    {
        case WARE_SMITH: return KINDS(K(SWORD) | K(AXE) | K(MACE) | K(SPEAR) | K(HAMMER) | K(SHIELD) | K(PLATE) | K(MAIL));
        case WARE_BOWS:  return KINDS(K(BOW) | K(CROSSBOW) | K(DAGGER) | K(CHAKRAM) | K(LEATHER));
        case WARE_CLOTH: return KINDS(K(CLOTH) | K(LEATHER));
        case WARE_MAGIC: return KINDS(K(STAFF) | K(WAND) | K(ORB) | K(TOTEM)) || item->id == ITEM_TALISMAN;
        case WARE_JEWEL: return jewel || item->id == ITEM_TALISMAN;
        case WARE_TEMPLE: return jewel || KINDS(K(MACE) | K(TOTEM) | K(CLOTH));
        default: return true;
    }
    #undef K
    #undef KINDS
}

Item shop_item(int shop, int slot)
{
    Item out = { 0 };
    if (shop < 0 || shop >= SHOP_COUNT || slot < 0 || slot >= SHOP_SLOTS)
        return out;
    int level = shops[shop].low + (shops[shop].high - shops[shop].low) * slot / (SHOP_SLOTS - 1);
    int n = 0;
    for (int i = 0; i < content_item_count; i++)
        if (sells(shops[shop].ware, &content_items[i]) && content_items[i].min_level <= level)
            ++n;
    if (!n)
        return out;
    Rng rng;
    rng_init(&rng, 7001 + shop * 131 + slot * 17);
    // Hetes lépésekkel jár körbe, így egy boltban nem ismétlődik a kínálat.
    int step = n % 7 ? 7 : 5;
    int pick = (shop * 3 + slot * step) % n;
    for (int i = 0; i < content_item_count; i++)
    {
        const ItemDef *item = &content_items[i];
        if (item->min_level <= level && sells(shops[shop].ware, item) && pick-- == 0)
        {
            item_make(&rng, item->id, slot % 3 == 2 ? RARITY_FINE : RARITY_COMMON, level, &out);
            break;
        }
    }
    return out;
}

int shop_price(const Item *item)
{
    const ItemDef *def = content_item(item->base_id);
    int price = 12 + item->level * 7 + (def && def->slot == SLOT_WEAPON ? item->level * 5 : 0);
    return price * (item->rarity == RARITY_COMMON ? 1 : 2);
}

int shop_kin(int shop)
{
    return shop <= SHOP_CATHEDRAL ? BREED_EARED : shop == SHOP_HUT ? BREED_SHAGGY : shop == SHOP_HART ? BREED_HORNED : -1;
}

int shop_cost(int shop, int breed, int rank, const Item *item)
{
    static const uint8_t off[SHOP_RANKS] = { 0, 0, 5, 10, 15 };
    int cut = (shop_kin(shop) == breed ? 20 : 0) + off[rank < 0 || rank >= SHOP_RANKS ? 0 : rank];
    return shop_price(item) * (100 - cut) / 100;
}
