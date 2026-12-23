#include "roulette.h"

#include <string.h>

#include "net_party.h"

static const uint8_t wheel[37] = { 0, 32, 15, 19, 4, 21, 2, 25, 17, 34, 6, 27, 13, 36, 11, 30, 8, 23, 10,
                                   5, 24, 16, 33, 1, 20, 14, 31, 9, 22, 18, 29, 7, 28, 12, 35, 3, 26 };

int roulette_wheel(int place) { return wheel[(unsigned)place % 37]; }

int roulette_place(int number)
{
    for (int i = 0; i < 37; i++)
        if (wheel[i] == number)
            return i;
    return 0;
}

bool roulette_red(int n)
{
    // Az első tízben és a húszas elején a páratlan piros, a többiben a páros.
    if (n < 1 || n > 36)
        return false;
    bool odd = n & 1;
    return n <= 10 || (n >= 19 && n <= 28) ? odd : !odd;
}

bool roulette_covers(int spot, int n)
{
    int row = (n - 1) / 3, column = (n - 1) % 3; // A 0 nem tartozik egyikbe sem
    if (spot < SPOT_SPLIT_H)
        return spot == n;
    if (spot < SPOT_SPLIT_V)
        return n && (n == spot - SPOT_SPLIT_H + 1 || n == spot - SPOT_SPLIT_H + 4);
    if (spot < SPOT_ZERO)
    {
        int k = spot - SPOT_SPLIT_V;
        return n && row == k / 2 && (column == k % 2 || column == k % 2 + 1);
    }
    if (spot < SPOT_TRIO)
        return !n || n == spot - SPOT_ZERO + 1;
    if (spot < SPOT_STREET)
        return !n || n == spot - SPOT_TRIO + 1 || n == spot - SPOT_TRIO + 2;
    if (spot < SPOT_FIRST)
        return n && row == spot - SPOT_STREET;
    if (spot == SPOT_FIRST)
        return n <= 3;
    if (spot < SPOT_SIX)
    {
        int k = spot - SPOT_CORNER;
        return n && (row == k / 2 || row == k / 2 + 1) && (column == k % 2 || column == k % 2 + 1);
    }
    if (spot < SPOT_DOZEN)
        return n && (row == spot - SPOT_SIX || row == spot - SPOT_SIX + 1);
    if (!n)
        return false;
    if (spot < SPOT_COLUMN)
        return (n - 1) / 12 == spot - SPOT_DOZEN;
    if (spot < SPOT_LOW)
        return column == spot - SPOT_COLUMN;
    switch (spot)
    {
        case SPOT_LOW:   return n <= 18;
        case SPOT_HIGH:  return n > 18;
        case SPOT_EVEN:  return !(n & 1);
        case SPOT_ODD:   return n & 1;
        case SPOT_RED:   return roulette_red(n);
        case SPOT_BLACK: return !roulette_red(n);
        default:         return false;
    }
}

int roulette_odds(int spot)
{
    return spot < SPOT_SPLIT_H ? 35 : spot < SPOT_TRIO ? 17 : spot < SPOT_FIRST ? 11 : spot < SPOT_SIX ? 8
         : spot < SPOT_DOZEN ? 5 : spot < SPOT_LOW ? 2 : 1;
}

int roulette_back(const RouletteView *v, int i)
{
    int back = 0;
    for (int k = 0; k < ROULETTE_SPOTS; k++)
        if (v->sum[i][k] && roulette_covers(v->spot[i][k], v->result))
            back += v->sum[i][k] * (roulette_odds(v->spot[i][k]) + 1);
    return back;
}

static void wipe(RouletteView *v, int i)
{
    memset(v->spot[i], 0, sizeof(v->spot[i]));
    memset(v->sum[i], 0, sizeof(v->sum[i]));
}

static bool betting(const RouletteView *v, int i)
{
    for (int k = 0; k < ROULETTE_SPOTS; k++)
        if (v->sum[i][k])
            return true;
    return false;
}

void roulette_stand(NetParty *p, int i)
{
    RouletteView *v = &p->view.casino.roulette;
    if (v->phase != RT_BET)
        return; // Már gurul a golyó: a tétje bent marad, és ha nyer, megkapja
    for (int k = 0; k < ROULETTE_SPOTS; k++)
        casino_give(p, i, v->sum[i][k] * CHIP);
    wipe(v, i);
    v->ready &= ~(1 << i);
}

void roulette_bid(NetParty *p, int i, const Bid *bid)
{
    RouletteView *v = &p->view.casino.roulette;
    int sum = bid_sum(bid);
    if (v->phase != RT_BET)
        return;
    if (bid->op == BID_READY)
        v->ready |= 1 << i;
    else if (bid->op == BID_CLEAR)
        roulette_stand(p, i);
    else if (bid->op == BID_PLACE && bid->a < SPOTS && sum > 0)
    {
        int k = 0, free = -1;
        while (k < ROULETTE_SPOTS && !(v->sum[i][k] && v->spot[i][k] == bid->a))
        {
            if (!v->sum[i][k] && free < 0)
                free = k;
            k++;
        }
        if (k == ROULETTE_SPOTS)
            k = free;
        if (k < 0)
            return;
        if (sum > BET_MAX - v->sum[i][k])
            sum = BET_MAX - v->sum[i][k];
        if (!sum || !casino_take(p, i, sum * CHIP))
            return;
        v->spot[i][k] = bid->a;
        v->sum[i][k] += sum;
        v->ready &= ~(1 << i);
    }
}

void roulette_tick(NetParty *p)
{
    static const uint16_t times[] = { RT_BET_TIME, RT_SPIN_TIME, RT_PAY_TIME };
    CasinoView *c = &p->view.casino;
    RouletteView *v = &c->roulette;
    uint16_t *clock = &p->casino.clock[TABLE_ROULETTE];
    int seats = c->seats[TABLE_ROULETTE], bets = 0;
    for (int i = 0; i < PUNTERS; i++)
        bets |= betting(v, i) << i;
    if (!seats && !bets)
    {
        v->phase = RT_BET;
        v->ready = v->left = *clock = 0;
        return;
    }
    // Üres asztalon nem ketyeg az óra: az első tét indítja.
    if (v->phase == RT_BET && !bets)
        *clock = 0;
    else
        ++*clock;
    int all = times[v->phase];
    if (v->phase == RT_BET && bets && (v->ready & seats) == seats && *clock < all - 1)
        *clock = all;
    v->left = *clock >= all ? 0 : (all - *clock + 7) / 8;
    if (*clock < all)
        return;
    *clock = 0;
    if (v->phase == RT_BET)
    {
        v->result = rng_range(&p->rng, 0, 36);
        v->phase = RT_SPIN;
    }
    else if (v->phase == RT_SPIN)
    {
        for (int i = 0; i < PUNTERS; i++)
            casino_give(p, i, (int64_t)roulette_back(v, i) * CHIP);
        memmove(v->history + 1, v->history, sizeof(v->history) - 1);
        v->history[0] = v->result;
        v->phase = RT_PAY;
    }
    else
    {
        for (int i = 0; i < PUNTERS; i++)
            wipe(v, i);
        v->ready = 0;
        v->phase = RT_BET;
    }
    v->left = (times[v->phase] + 7) / 8;
}
