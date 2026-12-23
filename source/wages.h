// A vállalt munkák bére a gazda oldalán. A munka a játékos gépén készül el (jobs.h).

#ifndef WAGES_H
#define WAGES_H

typedef enum { WAGE_STEP, WAGE_CHAIN, WAGE_FAMILY } WageKind; // Egy lépés, a lánc vége, a maffiáé

// Az ERRAND művelet arg értéke. extra: láncnál a lépések száma, a családnál a bizalom
static inline int wage_arg(WageKind kind, int extra) { return kind | (extra < 0 ? 0 : extra > 63 ? 63 : extra) << 2; }
int wage_garas(int arg, int level);

struct NetParty;
void errand_pay(struct NetParty *p, int player, int arg);

#endif
