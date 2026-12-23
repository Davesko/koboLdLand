#include "pocket.h"

#include <string.h>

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

int pocket_count(void)
{
    int n = 0;
    for (int i = 0; i < JUNK_END; i++)
        n += pocket_mine[i];
    return n;
}

int pocket_value(void)
{
    int sum = 0;
    for (int i = 0; i < JUNK_END; i++)
        if (junk_def(i))
            sum += pocket_mine[i] * junk_def(i)->price;
    return sum;
}

void pocket_empty(void) { memset(pocket_mine, 0, sizeof(pocket_mine)); }

int item_value(const Item *item)
{
    int price = shop_price(item) / 4;
    for (int r = RARITY_RARE; r <= item->rarity; r++)
        price += price / 2;
    return price;
}
