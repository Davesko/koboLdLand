// A boltok kínálata. Minden gépen ugyanaz jön ki, ezért nem utazik a hálózaton.

#ifndef SHOPS_H
#define SHOPS_H

#include "loot.h"

#define SHOP_SLOTS 10

enum
{
#define SHOP(id, key, ...) SHOP_##key = id,
#include "shops.def"
#undef SHOP
    SHOP_COUNT
};

const char *shop_name(int shop);
Item shop_item(int shop, int slot);
int shop_price(const Item *item);

#endif
