#include "poker.h"

#include <string.h>

#include "net_party.h"

#define WAIT_TIME (3 * 60)
#define SHOW_TIME (8 * 60)
#define RUN_TIME  80 // Ha már senki sem licitálhat, ennyi idő egy utca
#define TRIES     40

int poker_blind(int k) { return k == 1 ? 10 : k == 2 ? 50 : 2; }
int poker_entry(int k) { return poker_blind(k) * 50; }

const char *poker_name(int rank)
{
    static const char *const names[POKER_RANKS] = { "Magas lap", "Pár", "Két pár", "Drill", "Sor", "Flöss", "Full", "Póker", "Színsor" };
    return (unsigned)rank < POKER_RANKS ? names[rank] : "";
}

int poker_pot(const PokerView *v)
{
    int pot = 0;
    for (int i = 0; i < PUNTERS; i++)
        pot += v->total[i];
    return pot;
}

int poker_high(const PokerView *v)
{
    int high = 0;
    for (int i = 0; i < PUNTERS; i++)
        high = v->bet[i] > high ? v->bet[i] : high;
    return high;
}

// --- Kezek ---------------------------------------------------------------------

// A sor legmagasabb lapja + 1 a bitekből, vagy 0. Az ász alul is lehet.
static int straight(int mask)
{
    mask = mask << 1 | (mask >> 12 & 1);
    for (int top = 13; top >= 4; top--)
        if ((mask >> (top - 4) & 31) == 31)
            return top;
    return 0;
}

static uint32_t best_five(int mask, int skip, int count)
{
    uint32_t out = 0;
    for (int rank = 12; rank >= 0 && count; rank--)
        if (mask >> rank & 1 && !(skip >> rank & 1))
        {
            out = out << 4 | rank;
            count--;
        }
    return out;
}

uint32_t poker_score(const uint8_t *cards, int n)
{
    uint8_t count[13] = { 0 }, suits[4] = { 0 };
    uint16_t of_suit[4] = { 0 };
    int mask = 0;
    for (int i = 0; i < n; i++)
    {
        int rank = card_rank(cards[i]), suit = card_suit(cards[i]);
        count[rank]++;
        suits[suit]++;
        of_suit[suit] |= 1 << rank;
        mask |= 1 << rank;
    }
    int flush = -1;
    for (int s = 0; s < 4; s++)
        if (suits[s] >= 5)
            flush = s;
    if (flush >= 0 && straight(of_suit[flush]))
        return POKER_ROYAL << 20 | straight(of_suit[flush]);
    int four = -1, three = -1, pair = -1, second = -1;
    for (int r = 12; r >= 0; r--)
    {
        if (count[r] == 4 && four < 0)
            four = r;
        else if (count[r] == 3 && three < 0)
            three = r;
        else if (count[r] >= 2) // A második drill is párnak számít
        {
            if (pair < 0)
                pair = r;
            else if (second < 0)
                second = r;
        }
    }
    if (four >= 0)
        return POKER_FOUR << 20 | four << 4 | best_five(mask, 1 << four, 1);
    if (three >= 0 && pair >= 0)
        return POKER_HOUSE << 20 | three << 4 | pair;
    if (flush >= 0)
        return POKER_FLUSH << 20 | best_five(of_suit[flush], 0, 5);
    if (straight(mask))
        return POKER_STRAIGHT << 20 | straight(mask);
    if (three >= 0)
        return POKER_THREE << 20 | three << 8 | best_five(mask, 1 << three, 2);
    if (second >= 0)
        return POKER_TWO << 20 | pair << 8 | second << 4 | best_five(mask, 1 << pair | 1 << second, 1);
    if (pair >= 0)
        return POKER_PAIR << 20 | pair << 12 | best_five(mask, 1 << pair, 3);
    return best_five(mask, 0, 5);
}

int poker_chance(Rng *rng, const uint8_t hole[2], const uint8_t *board, int shown, int rivals, int tries)
{
    int won = 0;
    for (int t = 0; t < tries; t++)
    {
        uint64_t used = 1ull << hole[0] | 1ull << hole[1];
        uint8_t mine[7] = { hole[0], hole[1] }, his[7];
        for (int k = 0; k < 5; k++)
        {
            int card = k < shown ? board[k] : 0;
            while (k >= shown && used >> (card = rng_range(rng, 0, 51)) & 1) {}
            used |= 1ull << card;
            mine[2 + k] = his[2 + k] = card;
        }
        uint32_t score = poker_score(mine, 7);
        int share = 2;
        for (int r = 0; r < rivals && share; r++)
        {
            for (int k = 0; k < 2; k++)
            {
                int card;
                while (used >> (card = rng_range(rng, 0, 51)) & 1) {}
                used |= 1ull << card;
                his[k] = card;
            }
            uint32_t other = poker_score(his, 7);
            share = other > score ? 0 : other == score ? 1 : share;
        }
        won += share;
    }
    return won * 500 / tries;
}

// --- Az asztal -------------------------------------------------------------------

static PokerView *table(NetParty *p) { return &p->view.casino.poker; }
static bool human(const PokerView *v, int i) { return v->humans >> i & 1; }
static bool in_hand(const PokerView *v, int i) { return v->state[i] == SEAT_LIVE || v->state[i] == SEAT_ALL_IN; }

static int count(const PokerView *v, int state)
{
    int n = 0;
    for (int i = 0; i < PUNTERS; i++)
        n += v->state[i] == state;
    return n;
}

static int alive(const PokerView *v) { return count(v, SEAT_LIVE) + count(v, SEAT_ALL_IN); }

static void restart_clock(NetParty *p) { p->casino.clock[TABLE_POKER] = 0; }

static int shown(const PokerView *v)
{
    static const uint8_t cards[] = { 0, 0, 3, 4, 5, 5 };
    return cards[v->phase];
}

static int deal(NetParty *p) { return p->casino.deck[p->casino.dealt++]; }

static void put_in(NetParty *p, int i, int sum)
{
    PokerView *v = table(p);
    if (sum >= v->stack[i])
    {
        sum = v->stack[i];
        v->state[i] = SEAT_ALL_IN;
    }
    v->stack[i] -= sum;
    v->bet[i] += sum;
    v->total[i] += sum;
}

static void award(NetParty *p, int i, int sum)
{
    PokerView *v = table(p);
    v->won[i] += sum;
    v->winners |= 1 << i;
    if (p->casino.ghosts >> i & 1)
        casino_give(p, i, sum * CHIP); // Közben felállt
    else
        v->stack[i] = v->stack[i] + sum > 65000 ? 65000 : v->stack[i] + sum;
}

static void show(NetParty *p)
{
    PokerView *v = table(p);
    uint32_t score[PUNTERS] = { 0 };
    bool contest = alive(v) > 1;
    for (int i = 0; i < PUNTERS; i++)
        if (in_hand(v, i) && contest)
        {
            uint8_t cards[7];
            memcpy(cards, v->hole[i], 2);
            memcpy(cards + 2, v->board, 5);
            score[i] = 1 + poker_score(cards, 7);
            v->rank[i] = (score[i] - 1) >> 20;
        }
        else
            score[i] = in_hand(v, i);
    // Rétegenként: aki kevesebbet tett be, csak a maga részéig nyerhet.
    int paid = 0, carry = 0, pot = poker_pot(v);
    int cut = v->board[0] != NO_CARD && contest ? pot / 20 : 0;
    if (cut > poker_blind(v->blind) * 3)
        cut = poker_blind(v->blind) * 3;
    while (paid < 0x10000)
    {
        int level = 0x10000, layer = 0, best = 0;
        for (int i = 0; i < PUNTERS; i++)
            if (v->total[i] > paid && v->total[i] < level)
                level = v->total[i];
        if (level == 0x10000)
            break;
        for (int i = 0; i < PUNTERS; i++)
            layer += v->total[i] > paid ? level - paid : 0;
        uint32_t top = 0;
        for (int i = 0; i < PUNTERS; i++)
            if (in_hand(v, i) && v->total[i] >= level && score[i] >= top)
            {
                best = score[i] > top ? 1 << i : best | 1 << i;
                top = score[i];
            }
        paid = level;
        layer += carry;
        carry = 0;
        if (!best)
        {
            carry = layer; // Csak eldobott lapok pénze: a következőé, vagy a végén a nyertesé
            continue;
        }
        int take = cut < layer ? cut : layer;
        layer -= take;
        cut -= take;
        int parts = 0;
        for (int i = 0; i < PUNTERS; i++)
            parts += best >> i & 1;
        int odd = layer % parts;
        for (int k = 1; k <= PUNTERS; k++)
        {
            int i = (v->button + k) % PUNTERS;
            if (best >> i & 1)
                award(p, i, layer / parts + (odd-- > 0));
        }
    }
    for (int i = 0; i < PUNTERS && carry; i++)
        if (v->winners >> i & 1)
        {
            award(p, i, carry);
            carry = 0;
        }
    v->phase = PK_SHOW;
    v->turn = NO_CARD;
    restart_clock(p);
}

static void street(NetParty *p)
{
    PokerView *v = table(p);
    memset(v->bet, 0, sizeof(v->bet));
    p->casino.acted = 0;
    v->raise = poker_blind(v->blind);
    if (v->phase == PK_RIVER)
    {
        show(p);
        return;
    }
    v->phase++;
    for (int k = v->phase == PK_FLOP ? 0 : shown(v) - 1; k < shown(v); k++)
        v->board[k] = deal(p);
    for (int i = 0; i < PUNTERS; i++)
        if (v->state[i] == SEAT_LIVE)
            v->did[i] = DID_NOTHING;
    v->turn = NO_CARD;
    restart_clock(p);
}

// A from utáni, aki még dönthet, vagy vége a körnek.
static void pass_turn(NetParty *p, int from)
{
    PokerView *v = table(p);
    int high = poker_high(v), live = count(v, SEAT_LIVE);
    restart_clock(p);
    if (alive(v) < 2)
    {
        show(p);
        return;
    }
    for (int k = 1; k <= PUNTERS; k++)
    {
        int i = (from + k) % PUNTERS;
        if (v->state[i] != SEAT_LIVE || (p->casino.acted >> i & 1 && v->bet[i] >= high))
            continue;
        if (live == 1 && v->bet[i] >= high)
            continue; // Nincs kivel tovább licitálni
        v->turn = i;
        return;
    }
    if (live < 2)
        v->turn = NO_CARD; // A lapok maguktól jönnek, lásd poker_tick
    else
        street(p);
}

static void begin(NetParty *p)
{
    PokerView *v = table(p);
    CasinoBrain *b = &p->casino;
    int big = poker_blind(v->blind);
    v->winners = b->acted = b->ghosts = b->dealt = 0;
    memset(v->board, NO_CARD, sizeof(v->board));
    memset(v->total, 0, sizeof(v->total));
    memset(v->bet, 0, sizeof(v->bet));
    memset(v->won, 0, sizeof(v->won));
    memset(v->did, 0, sizeof(v->did));
    memset(v->rank, 0, sizeof(v->rank));
    for (int i = 0; i < 52; i++)
        b->deck[i] = i;
    for (int i = 51; i > 0; i--)
    {
        int k = rng_range(&p->rng, 0, i), was = b->deck[i];
        b->deck[i] = b->deck[k];
        b->deck[k] = was;
    }
    for (int i = 0; i < PUNTERS; i++)
    {
        v->state[i] = v->state[i] == SEAT_SITTING ? SEAT_LIVE : SEAT_EMPTY;
        for (int k = 0; k < 2; k++)
            v->hole[i][k] = v->state[i] == SEAT_LIVE ? deal(p) : NO_CARD;
    }
    do
        v->button = (v->button + 1) % PUNTERS;
    while (v->state[v->button] != SEAT_LIVE);
    // Kettesben az osztógomb a kisvak.
    int at = v->button, post = count(v, SEAT_LIVE) == 2 ? 0 : 1;
    for (int k = 0; k < 2; k++, post = 1)
    {
        for (int step = 0; step < post; step++)
            do
                at = (at + 1) % PUNTERS;
            while (v->state[at] == SEAT_EMPTY);
        put_in(p, at, k ? big : big / 2);
        v->did[at] = DID_BLIND;
    }
    v->raise = big;
    v->phase = PK_PREFLOP;
    pass_turn(p, at);
}

// Új leosztás előtt: ki ül le, ki áll fel, hová jön gép.
static void arrange(NetParty *p)
{
    CasinoView *c = &p->view.casino;
    PokerView *v = &c->poker;
    int entry = poker_entry(v->blind), big = poker_blind(v->blind);
    for (int i = 0; i < PUNTERS; i++)
    {
        if (human(v, i) && v->stack[i] < big)
            casino_give(p, i, v->stack[i] * CHIP), v->stack[i] = 0, v->humans &= ~(1 << i), c->seats[TABLE_POKER] &= ~(1 << i);
        else if (casino_seated(c, TABLE_POKER, i) && !human(v, i))
        {
            if (casino_take(p, i, entry * CHIP))
                v->humans |= 1 << i, v->stack[i] = entry;
            else
                c->seats[TABLE_POKER] &= ~(1 << i);
        }
        if (!human(v, i))
            v->stack[i] = !v->bots ? 0 : v->stack[i] < big || v->stack[i] > entry * 6 ? entry : v->stack[i];
        v->state[i] = v->stack[i] ? SEAT_SITTING : SEAT_EMPTY;
        v->hole[i][0] = v->hole[i][1] = NO_CARD;
    }
}

static void move(NetParty *p, int i, int what, int to)
{
    PokerView *v = table(p);
    int high = poker_high(v), need = high - v->bet[i];
    if (what == PK_FOLD && need > 0)
    {
        v->state[i] = SEAT_FOLDED;
        v->did[i] = DID_FOLD;
    }
    else if (what == PK_RAISE && v->stack[i] > need)
    {
        // Legalább egy teljes emelés, vagy minden.
        int least = high + v->raise, most = v->bet[i] + v->stack[i];
        to = to < least ? least : to;
        to = to > most ? most : to;
        if (to - high >= v->raise)
        {
            v->raise = to - high;
            p->casino.acted = 0;
        }
        put_in(p, i, to - v->bet[i]);
        v->did[i] = v->state[i] == SEAT_ALL_IN ? DID_ALL_IN : DID_RAISE;
    }
    else
    {
        v->did[i] = need > 0 ? DID_CALL : DID_CHECK;
        if (need > 0)
            put_in(p, i, need);
        if (v->state[i] == SEAT_ALL_IN)
            v->did[i] = DID_ALL_IN;
    }
    p->casino.acted |= 1 << i;
    pass_turn(p, i);
}

// A gépek természete helyenként más: óvatos, mindenevő, erőszakos, sunyi.
static void think(NetParty *p, int i)
{
    static const struct { int8_t loose, bold, bluff; } minds[PUNTERS] = { { -40, 0, 3 }, { 70, -60, 2 }, { 20, 90, 14 }, { 0, 20, 8 } };
    PokerView *v = table(p);
    int rivals = alive(v) - 1, high = poker_high(v), need = high - v->bet[i], pot = poker_pot(v);
    int chance = poker_chance(&p->rng, v->hole[i], v->board, shown(v), rivals, TRIES);
    if (need > v->stack[i])
        need = v->stack[i];
    int price = need * 1000 / (pot + need);
    int fair = 1000 / (rivals + 1);
    bool bluff = rng_chance(&p->rng, minds[i].bluff, 100);
    bool strong = chance + minds[i].bold > fair + 180 + rng_range(&p->rng, 0, 120);
    if ((strong || (bluff && need < pot / 2)) && v->raise < pot * 2 + 4)
    {
        int size = pot * rng_range(&p->rng, 40, 90) / 100;
        if (chance > 850 && rng_chance(&p->rng, 1, 5))
            size = v->stack[i];
        move(p, i, PK_RAISE, high + size);
    }
    // Nagy tétre jobb lap kell, mint amit a puszta esély indokol.
    else if (need == 0 || chance + minds[i].loose > price + need * 120 / (v->stack[i] + need))
        move(p, i, PK_CALL, 0);
    else
        move(p, i, PK_FOLD, 0);
}

void poker_stand(NetParty *p, int i)
{
    PokerView *v = table(p);
    if (!human(v, i))
        return;
    casino_give(p, i, v->stack[i] * CHIP);
    v->stack[i] = 0;
    v->humans &= ~(1 << i);
    if (v->state[i] == SEAT_ALL_IN && v->phase != PK_SHOW)
        p->casino.ghosts |= 1 << i;
    else if (v->state[i] == SEAT_LIVE)
    {
        v->state[i] = SEAT_FOLDED;
        v->did[i] = DID_FOLD;
        if (v->phase != PK_SHOW && v->phase != PK_WAIT && (v->turn == i || alive(v) < 2))
            pass_turn(p, i);
    }
    else if (v->phase == PK_WAIT)
        v->state[i] = SEAT_EMPTY;
}

void poker_bid(NetParty *p, int i, const Bid *bid)
{
    PokerView *v = table(p);
    if (bid->op == BID_BOTS)
        v->bots = bid->a != 0;
    else if (bid->op == BID_POKER && v->turn == i && human(v, i) && bid->a <= PK_RAISE)
        move(p, i, bid->a, bid_sum(bid));
}

void poker_tick(NetParty *p)
{
    CasinoView *c = &p->view.casino;
    PokerView *v = &c->poker;
    uint16_t *clock = &p->casino.clock[TABLE_POKER];
    if (!c->seats[TABLE_POKER] && !p->casino.ghosts)
    {
        *v = (PokerView){ .bots = 1, .blind = v->blind, .turn = NO_CARD };
        *clock = 0;
        return;
    }
    ++*clock;
    if (v->phase == PK_WAIT)
    {
        if (*clock == 1)
            arrange(p);
        v->left = *clock >= WAIT_TIME ? 0 : (WAIT_TIME - *clock + 7) / 8;
        if (*clock < WAIT_TIME)
            return;
        *clock = 0;
        arrange(p); // Közben is ülhettek le
        if (count(v, SEAT_SITTING) > 1)
            begin(p);
        return;
    }
    if (v->phase == PK_SHOW)
    {
        v->left = *clock >= SHOW_TIME ? 0 : (SHOW_TIME - *clock + 7) / 8;
        if (*clock < SHOW_TIME)
            return;
        *clock = p->casino.ghosts = 0;
        v->phase = PK_WAIT;
        return;
    }
    if (v->turn == NO_CARD)
    {
        v->left = 0;
        if (*clock >= RUN_TIME)
        {
            street(p);
            if (v->phase != PK_SHOW)
                pass_turn(p, v->button);
        }
        return;
    }
    bool mine = human(v, v->turn);
    int all = mine ? PK_TURN_TIME : 60 + v->turn * 17;
    v->left = *clock >= all ? 0 : (all - *clock + 7) / 8;
    if (*clock < all)
        return;
    if (mine)
        move(p, v->turn, PK_FOLD, 0); // Ha ingyen van, passz lesz belőle
    else
        think(p, v->turn);
}
