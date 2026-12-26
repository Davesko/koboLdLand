#include "pocket.h"

#include "craft.h"
#include "shops.h"

uint8_t pocket_mine[JUNK_END];

int pocket_add(int id, int n)
{
    if (!junk_def(id))
        return 0;
    if (n > STACK_MAX - pocket_mine[id])
        n = STACK_MAX - pocket_mine[id];
    pocket_mine[id] += n;
    return n;
}

int item_value(const Item *item)
{
    int price = shop_price(item) / 4;
    for (int r = RARITY_RARE; r <= item->rarity; r++)
        price += price / 2;
    int made = craft_item_worth(item); // A készített a munkát éri meg, nem pénzverde
    return made && made < price ? made : price;
}
