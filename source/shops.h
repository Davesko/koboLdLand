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

enum { WARE_SMITH, WARE_BOWS, WARE_CLOTH, WARE_MAGIC, WARE_JEWEL, WARE_TEMPLE, WARE_ALL };

const char *shop_name(int shop);
int shop_ware(int shop); // WARE_: mit árul
Item shop_item(int shop, int slot);
int shop_price(const Item *item);
int shop_kin(int shop);                    // Melyik nép fővárosában van (BREED_), vagy -1
#define SHOP_RANKS 5 // A hírnév fokai, lásd renown.h
// Az otthoni boltban a nép tagjának olcsóbb, és ahol kedvelik, ott mindenkinek.
int shop_cost(int shop, int breed, int rank, const Item *item);

#endif
