// Texas Hold'em négy helyre: vakok, licitkörök, oldalkasszák. Az üres helyekre
// koboldok ülnek, ha a játékosok engedik. A flop utáni kasszákból a ház húsz garasból egyet elvesz.

#ifndef POKER_H
#define POKER_H

#include "casino.h"
#include "rng.h"

enum { POKER_HIGH, POKER_PAIR, POKER_TWO, POKER_THREE, POKER_STRAIGHT, POKER_FLUSH,
       POKER_HOUSE, POKER_FOUR, POKER_ROYAL, POKER_RANKS };

#define POKER_BLINDS 3
int poker_blind(int index);  // A nagyvak, 10 zsetonban
int poker_entry(int index);  // A beülő, 10 zsetonban
// A legjobb ötlapos kéz ereje: nagyobb a jobb. A POKER_ a >> 20.
uint32_t poker_score(const uint8_t *cards, int n);
const char *poker_name(int rank);
int poker_pot(const PokerView *v);
int poker_high(const PokerView *v);        // A kör legnagyobb tétje
int poker_chance(Rng *rng, const uint8_t hole[2], const uint8_t *board, int shown, int rivals, int tries); // Ezrelék

#define PK_TURN_TIME (30 * 60)

struct NetParty;
void poker_bid(struct NetParty *p, int i, const Bid *bid);
void poker_stand(struct NetParty *p, int i);
void poker_tick(struct NetParty *p);

#endif
