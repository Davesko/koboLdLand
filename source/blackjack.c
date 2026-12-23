#include "blackjack.h"

#include <string.h>

#include "net_party.h"

#define ASK_TIME    (10 * 60)
#define DEALER_TIME 50 // Laponként
#define PAY_TIME    (6 * 60)

int blackjack_total(const uint8_t *cards, int n, bool *soft)
{
    int total = 0, aces = 0;
    for (int i = 0; i < n; i++)
    {
        int rank = card_rank(cards[i]);
        if (cards[i] == NO_CARD)
            continue;
        aces += rank == 12;
        total += rank == 12 ? 1 : rank >= 8 ? 10 : rank + 2;
    }
    bool high = aces && total <= 11;
    if (soft)
        *soft = high;
    return total + (high ? 10 : 0);
}

static int draw(NetParty *p)
{
    CasinoBrain *b = &p->casino;
    int size = sizeof(b->shoe);
    if (!b->next || b->next >= size)
    {
        for (int i = 0; i < size; i++)
            b->shoe[i] = i % 52;
        for (int i = size - 1; i > 0; i--)
        {
            int k = rng_range(&p->rng, 0, i), was = b->shoe[i];
            b->shoe[i] = b->shoe[k];
            b->shoe[k] = was;
        }
        b->next = 0;
    }
    return b->shoe[b->next++];
}

static void phase(NetParty *p, int next)
{
    p->view.casino.blackjack.phase = next;
    p->casino.clock[TABLE_BLACKJACK] = 0;
}

static void give(NetParty *p, BlackjackSeat *s, int hand)
{
    s->card[hand][s->n[hand]++] = draw(p);
    int total = blackjack_total(s->card[hand], s->n[hand], NULL);
    if (total > 21)
        s->state[hand] = HAND_BUST;
    else if (total == 21 || s->n[hand] == BJ_CARDS)
        s->state[hand] = HAND_STOOD;
}

// A következő nyitott kéz jön, vagy az osztó.
static void next_turn(NetParty *p)
{
    BlackjackView *v = &p->view.casino.blackjack;
    for (int k = 0; k < PUNTERS * BJ_HANDS; k++)
        if (v->seats[k / BJ_HANDS].state[k % BJ_HANDS] == HAND_OPEN)
        {
            if (v->turn != k)
                p->casino.clock[TABLE_BLACKJACK] = 0;
            v->turn = k;
            v->phase = BJ_PLAY;
            return;
        }
    v->turn = NO_CARD;
    phase(p, BJ_DEALER);
}

bool blackjack_can(const CasinoView *c, int i, int move)
{
    const BlackjackView *v = &c->blackjack;
    const BlackjackSeat *s = &v->seats[i];
    if (move == BJ_INSURE || move == BJ_DECLINE)
        return v->phase == BJ_INSURANCE && s->bet[0] && !s->insured && (move == BJ_DECLINE || c->chips[i] >= s->bet[0] * CHIP / 2u);
    if (v->phase != BJ_PLAY || v->turn == NO_CARD || v->turn / BJ_HANDS != i)
        return false;
    int h = v->turn % BJ_HANDS;
    bool rich = s->n[h] == 2 && c->chips[i] >= s->bet[h] * (unsigned)CHIP;
    if (move == BJ_DOUBLE)
        return rich;
    if (move == BJ_SPLIT)
        return rich && !s->n[1] && blackjack_total(&s->card[0][0], 1, NULL) == blackjack_total(&s->card[0][1], 1, NULL);
    return move == BJ_HIT || move == BJ_STAND;
}

static bool natural(const NetParty *p)
{
    const uint8_t two[2] = { p->view.casino.blackjack.dealer[0], p->casino.hidden };
    return blackjack_total(two, 2, NULL) == 21;
}

static void open_table(NetParty *p)
{
    BlackjackView *v = &p->view.casino.blackjack;
    v->turn = NO_CARD;
    if (natural(p))
        phase(p, BJ_DEALER); // Ásza van alatta tízessel: senki sem játszik tovább
    else
        next_turn(p);
}

static void deal(NetParty *p)
{
    BlackjackView *v = &p->view.casino.blackjack;
    if (p->casino.next > sizeof(p->casino.shoe) - 78)
        p->casino.next = 0; // Negyed cipő maradt: keverés
    for (int i = 0; i < PUNTERS; i++)
    {
        BlackjackSeat *s = &v->seats[i];
        if (!s->bet[0])
            continue;
        s->state[0] = HAND_OPEN;
        give(p, s, 0);
        give(p, s, 0);
        if (s->state[0] == HAND_STOOD)
            s->state[0] = HAND_NATURAL;
    }
    v->dealer[0] = draw(p);
    v->dealer[1] = NO_CARD;
    v->n = 2;
    p->casino.hidden = draw(p);
    v->ready = 0;
    if (card_rank(v->dealer[0]) == 12)
        phase(p, BJ_INSURANCE);
    else
        open_table(p);
}

static void pay(NetParty *p)
{
    BlackjackView *v = &p->view.casino.blackjack;
    int bank = blackjack_total(v->dealer, v->n, NULL);
    bool ace = bank == 21 && v->n == 2;
    for (int i = 0; i < PUNTERS; i++)
    {
        BlackjackSeat *s = &v->seats[i];
        int back = 0; // Fél egységekben
        for (int h = 0; h < BJ_HANDS; h++)
        {
            int mine = blackjack_total(s->card[h], s->n[h], NULL), bet = s->bet[h];
            if (!bet || s->state[h] == HAND_BUST)
                continue;
            if (s->state[h] == HAND_NATURAL)
                back += ace ? bet * 2 : bet * 5;
            else if (!ace && (bank > 21 || mine > bank))
                back += bet * 4;
            else if (!ace && mine == bank)
                back += bet * 2;
        }
        if (s->insured == 1 && ace)
            back += s->bet[0] * 3; // A biztosítás fele tét, 2:1-et fizet
        s->back = back;
        casino_give(p, i, back * CHIP / 2);
    }
    phase(p, BJ_PAY);
}

void blackjack_stand(NetParty *p, int i)
{
    BlackjackView *v = &p->view.casino.blackjack;
    BlackjackSeat *s = &v->seats[i];
    v->ready &= ~(1 << i);
    if (v->phase == BJ_BET)
    {
        casino_give(p, i, s->bet[0] * CHIP);
        *s = (BlackjackSeat){ 0 };
        return;
    }
    // Menet közben állt fel: a kezei megállnak, ha nyernek, megkapja.
    for (int h = 0; h < BJ_HANDS; h++)
        if (s->state[h] == HAND_OPEN)
            s->state[h] = HAND_STOOD;
    if (!s->insured)
        s->insured = 2;
    if (v->phase == BJ_PLAY)
        next_turn(p);
}

void blackjack_bid(NetParty *p, int i, const Bid *bid)
{
    CasinoView *c = &p->view.casino;
    BlackjackView *v = &c->blackjack;
    BlackjackSeat *s = &v->seats[i];
    int sum = bid_sum(bid);
    if (v->phase == BJ_BET)
    {
        if (bid->op == BID_READY && s->bet[0])
            v->ready |= 1 << i;
        if (bid->op != BID_STAKE || sum > BET_MAX)
            return;
        casino_give(p, i, s->bet[0] * CHIP);
        s->bet[0] = casino_take(p, i, sum * CHIP) ? sum : 0;
        v->ready &= ~(1 << i);
        return;
    }
    if (bid->op != BID_CARD || !blackjack_can(c, i, bid->a))
        return;
    int h = v->turn % BJ_HANDS;
    p->casino.clock[TABLE_BLACKJACK] = 0;
    switch (bid->a)
    {
        case BJ_INSURE:
            s->insured = casino_take(p, i, s->bet[0] * CHIP / 2) ? 1 : 2;
            return;
        case BJ_DECLINE: s->insured = 2; return;
        case BJ_HIT: give(p, s, h); break;
        case BJ_STAND: s->state[h] = HAND_STOOD; break;
        case BJ_DOUBLE:
            if (!casino_take(p, i, s->bet[h] * CHIP))
                return;
            s->bet[h] *= 2;
            give(p, s, h);
            if (s->state[h] == HAND_OPEN)
                s->state[h] = HAND_STOOD;
            break;
        case BJ_SPLIT:
        {
            if (!casino_take(p, i, s->bet[0] * CHIP))
                return;
            bool aces = card_rank(s->card[0][0]) == 12;
            s->bet[1] = s->bet[0];
            s->card[1][0] = s->card[0][1];
            s->n[0] = s->n[1] = 1;
            s->state[1] = HAND_OPEN;
            give(p, s, 0);
            give(p, s, 1);
            for (int k = 0; k < BJ_HANDS && aces; k++) // Ászokra csak egy-egy lap jár
                s->state[k] = HAND_STOOD;
            break;
        }
    }
    next_turn(p);
}

void blackjack_tick(NetParty *p)
{
    CasinoView *c = &p->view.casino;
    BlackjackView *v = &c->blackjack;
    uint16_t *clock = &p->casino.clock[TABLE_BLACKJACK];
    int seats = c->seats[TABLE_BLACKJACK], bets = 0, asked = 0;
    for (int i = 0; i < PUNTERS; i++)
    {
        bets |= (v->seats[i].bet[0] != 0) << i;
        asked |= (v->seats[i].bet[0] && !v->seats[i].insured) << i;
    }
    if (!seats && !bets)
    {
        *v = (BlackjackView){ .turn = NO_CARD };
        *clock = 0;
        return;
    }
    if (v->phase == BJ_BET && !bets)
        *clock = 0;
    else
        ++*clock;
    int all = v->phase == BJ_BET ? BJ_BET_TIME : v->phase == BJ_INSURANCE ? ASK_TIME : v->phase == BJ_PLAY ? BJ_TURN_TIME
            : v->phase == BJ_DEALER ? DEALER_TIME : PAY_TIME;
    if ((v->phase == BJ_BET && bets && (v->ready & seats) == seats) || (v->phase == BJ_INSURANCE && !asked))
        *clock = all;
    v->left = *clock >= all ? 0 : (all - *clock + 7) / 8;
    if (*clock < all)
        return;
    *clock = 0;
    switch (v->phase)
    {
        case BJ_BET: deal(p); break;
        case BJ_INSURANCE: open_table(p); break;
        case BJ_PLAY: // Elaludt
            v->seats[v->turn / BJ_HANDS].state[v->turn % BJ_HANDS] = HAND_STOOD;
            next_turn(p);
            break;
        case BJ_DEALER:
        {
            if (v->dealer[1] == NO_CARD)
            {
                v->dealer[1] = p->casino.hidden;
                break;
            }
            bool contest = false; // Ha mindenki besokallt vagy blackjackje van, nem húz
            for (int k = 0; k < PUNTERS * BJ_HANDS; k++)
                contest |= v->seats[k / BJ_HANDS].state[k % BJ_HANDS] == HAND_STOOD;
            if (contest && blackjack_total(v->dealer, v->n, NULL) < 17 && v->n < (int)sizeof(v->dealer))
                v->dealer[v->n++] = draw(p);
            else
                pay(p);
            break;
        }
        default: *v = (BlackjackView){ .turn = NO_CARD }; break;
    }
}
