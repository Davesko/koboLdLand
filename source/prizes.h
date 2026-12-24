// A küldetések jutalma. Ugyanazt számolja ki a gazda és a játékos gépe, így a leadás
// előtt látszik, mit lehet választani.

#ifndef PRIZES_H
#define PRIZES_H

#include "journal.h"
#include "loot.h"

#define PRIZE_ITEMS 3
int prize_xp(const Quest *q);
int prize_garas(const Quest *q);
int prize_drinks(const Quest *q);
// A k. választható tárgy, az első mindig a kasztnak való. Hamis: nincs ilyen.
bool prize_item(const Quest *q, int class_id, int k, Item *out);

struct NetParty;
// A QUEST művelet: arg a sorszám alja, arg2: a teteje, + a választott tárgy * 2, vagy PRIZE_HELP.
#define PRIZE_HELP 128 // Közeli társ segített, nem ő adta le
#define PRIZE_HALL 64 // A nap első győzelme egy dungeonben, arg: a csarnok
#define PRIZE_DAILY 32 // Napi küldetés, a választott tárgy helyén a hírnév foka 0-3
#define PRIZE_LAND 16 // Kész egy egész vidék, arg: a vidék
int prize_hall_xp(int hall, int level);
int prize_daily_garas(int rank);
int prize_land_garas(int land);
bool prize_land_item(int land, int class_id, Item *out);
void prize_pay(struct NetParty *p, int player, int arg, int arg2);

#endif
