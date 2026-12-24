// A nagyobb városok mesterei naponta egy megrendelést adnak mindenkinek a saját
// mesterségéhez: készletet vagy anyagot kérnek, és XP-t, garast, mesterségszintet
// fizetnek érte. A játékos gépe vezeti, a bért a gazda adja (craft_net.c).

#ifndef ORDERS_H
#define ORDERS_H

#include "craft.h"

typedef struct
{
    int kind, count; // Közös számozás, lásd craft_kind_name. count 0: nincs mit kérnie
} Order;

// A mentés része.
typedef struct
{
    uint16_t day, done; // Melyik nap, és aznap mely városokban adtam már le: bitek
} Orders;

extern Orders orders_mine;

Order order_at(int city, int day, const Craft *craft); // Ugyanaznap mindig ugyanaz
bool order_done(int city, int day);
bool order_ready(int city, int day, const Craft *craft);
bool order_finish(int city, int day, Craft *craft);    // Elviszi az árut, ad egy mesterségszintet
int order_garas(int skill);
#define ORDER_XP 6 // A következő szinthez kellő XP százaléka

#endif
