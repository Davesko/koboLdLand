// Európai rulett: 37 szám. Egy tét helye egyetlen szám, a sarkok és élek is.
//
// 0-36 telitalálat, utána a kettes, hármas, négyes és hatos tétek, a tucatok, az
// oszlopok és az egyszerű esélyek.

#ifndef ROULETTE_H
#define ROULETTE_H

#include "casino.h"

enum
{
    SPOT_SPLIT_H = 37,              // Egymás melletti sorok: n és n + 3 (1-33)
    SPOT_SPLIT_V = SPOT_SPLIT_H + 33, // Egy soron belül: 24 pár
    SPOT_ZERO = SPOT_SPLIT_V + 24,  // 0-1, 0-2, 0-3
    SPOT_TRIO = SPOT_ZERO + 3,      // 0-1-2, 0-2-3
    SPOT_STREET = SPOT_TRIO + 2,    // 12 sor
    SPOT_FIRST = SPOT_STREET + 12,  // 0-1-2-3
    SPOT_CORNER,                    // 22 sarok
    SPOT_SIX = SPOT_CORNER + 22,    // 11 hatos
    SPOT_DOZEN = SPOT_SIX + 11,
    SPOT_COLUMN = SPOT_DOZEN + 3,
    SPOT_LOW = SPOT_COLUMN + 3, SPOT_EVEN, SPOT_RED, SPOT_BLACK, SPOT_ODD, SPOT_HIGH,
    SPOTS,
};

bool roulette_covers(int spot, int number);
int roulette_odds(int spot);   // Ennyiszeres a nyeremény a téten felül
bool roulette_red(int number);
int roulette_wheel(int place); // A kerék place. rekeszének száma, 0-36
int roulette_place(int number);
int roulette_back(const RouletteView *v, int i); // Ennyit kap vissza, 10 zsetonban

#define RT_BET_TIME  (25 * 60)
#define RT_SPIN_TIME (7 * 60)
#define RT_PAY_TIME  (5 * 60)

struct NetParty;
void roulette_bid(struct NetParty *p, int i, const Bid *bid);
void roulette_stand(struct NetParty *p, int i); // Visszaadja a tétjeit, ha még lehet
void roulette_tick(struct NetParty *p);

#endif
