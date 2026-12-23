// Blackjack hat paklival: lap, megállás, duplázás, szétosztás, biztosítás. A
// blackjack 3:2-t fizet, az osztó minden 17-nél megáll.

#ifndef BLACKJACK_H
#define BLACKJACK_H

#include "casino.h"

int blackjack_total(const uint8_t *cards, int n, bool *soft); // soft: ász tizenegynek számol. Lehet NULL
bool blackjack_can(const CasinoView *v, int i, int move);     // BJ_, a soron lévő kezével. A zsetont is nézi

#define BJ_BET_TIME  (25 * 60)
#define BJ_TURN_TIME (20 * 60)

struct NetParty;
void blackjack_bid(struct NetParty *p, int i, const Bid *bid);
void blackjack_stand(struct NetParty *p, int i);
void blackjack_tick(struct NetParty *p);

#endif
