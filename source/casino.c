#include "casino.h"

#include <stddef.h>
#include <string.h>

#include "blackjack.h"
#include "net_party.h"
#include "poker.h"
#include "regions.h"
#include "roulette.h"
#include "slots.h"
#include "world.h"

_Static_assert(PUNTERS == NET_MAX_PLAYERS, "Egy hely egy játékos");
_Static_assert(SPOT_CASH == SPOT_SLOT + SLOTS, "Gépek");

bool casino_room(int room) { return room == ROOM_CASINO || room == ROOM_GOLDBUTT; }

int casino_cards(int x, int z)
{
    (void)z;
    return (x & 31) < 12 ? TABLE_BLACKJACK : TABLE_POKER;
}

int casino_machine(int x, int z)
{
    (void)z;
    return (x & 31) % SLOTS;
}

int casino_spot(int x, int z)
{
    if (!casino_room(room_index(x, z)))
        return -1;
    int best = -1, far = 99;
    for (int dz = -2; dz <= 2; dz++)
        for (int dx = -2; dx <= 2; dx++)
        {
            int d = dx * dx + dz * dz, prop = world_prop(x + dx, z + dz), what;
            if (prop == PROP_ROULETTE)
                what = TABLE_ROULETTE;
            else if (prop == PROP_TABLE)
                what = casino_cards(x + dx, z + dz);
            else if (prop == PROP_SLOTS && d <= 2)
                what = SPOT_SLOT + casino_machine(x + dx, z + dz);
            else if (prop == PROP_BAR && d <= 4)
                what = SPOT_CASH;
            else
                continue;
            if (d < far && d <= 5)
            {
                far = d;
                best = what;
            }
        }
    return best;
}

void casino_give(NetParty *p, int i, int64_t chips)
{
    uint32_t *mine = &p->view.casino.chips[i];
    int64_t sum = *mine + (chips > 0 ? chips : 0);
    *mine = sum > CHIPS_MAX ? CHIPS_MAX : sum;
}

bool casino_take(NetParty *p, int i, uint32_t chips)
{
    uint32_t *mine = &p->view.casino.chips[i];
    if (*mine < chips)
        return false;
    *mine -= chips;
    return true;
}

uint32_t casino_worth(const CasinoView *c, int i)
{
    int64_t sum = c->chips[i];
    if (c->roulette.phase == RT_BET)
        for (int k = 0; k < ROULETTE_SPOTS; k++)
            sum += c->roulette.sum[i][k] * CHIP;
    if (c->roulette.phase == RT_SPIN) // A szám már eldőlt
        sum += (int64_t)roulette_back(&c->roulette, i) * CHIP;
    if (c->blackjack.phase == BJ_BET)
        sum += c->blackjack.seats[i].bet[0] * CHIP;
    if (c->poker.humans >> i & 1)
        sum += c->poker.stack[i] * CHIP;
    return sum > CHIPS_MAX ? CHIPS_MAX : sum;
}

// --- Nyerőgépek --------------------------------------------------------------

static void pay(NetParty *p, int i, int stake, uint32_t win)
{
    casino_give(p, i, ((int64_t)stake * win + 50 / CHIP) / (100 / CHIP)); // Egész zsetonra kerekít
}

// Az i. játékos gépe lejátszik egy kört. rides: a beszállók új tétet tesznek.
static void spin(NetParty *p, int i, int mode, bool rides)
{
    CasinoView *c = &p->view.casino;
    CasinoBrain *b = &p->casino;
    SlotView *s = &c->slots[i];
    int bonus;
    s->seed = rng_next(&p->rng);
    s->mode = mode;
    ++s->count;
    uint32_t win = slot_run(s->machine - 1, mode, s->seed, &bonus);
    pay(p, i, s->stake, win);
    for (int k = 0; k < PUNTERS; k++)
    {
        SlotView *w = &c->slots[k];
        if (rides && k != i && w->watch == i + 1 && w->ride && !b->ride_on[k])
        {
            if (casino_take(p, k, w->ride * CHIP))
                b->ride_on[k] = i + 1, b->rides[k] = w->ride;
            else
                w->ride = 0;
        }
        if (b->ride_on[k] != i + 1)
            continue;
        pay(p, k, b->rides[k], win);
        if (!bonus)
            b->ride_on[k] = 0;
    }
    s->pending = bonus;
}

// A függő bónuszt lejátssza helyette, mielőtt otthagyja a gépet.
static void settle(NetParty *p, int i)
{
    SlotView *s = &p->view.casino.slots[i];
    for (int guard = 0; s->machine && s->pending && guard < 4; guard++)
        spin(p, i, s->machine - 1 == SLOT_OLYMPUS ? 1 + rng_range(&p->rng, 0, GODS - 1) : s->pending, false);
    s->pending = 0;
    s->machine = 0;
}

static void slot_bid(NetParty *p, int i, const Bid *bid)
{
    SlotView *s = &p->view.casino.slots[i];
    int sum = bid_sum(bid);
    switch (bid->op)
    {
        case BID_SLOT:
            settle(p, i);
            s->watch = s->ride = 0;
            s->machine = bid->a < SLOTS ? bid->a + 1 : 0;
            break;
        case BID_WATCH:
            if (bid->a && (bid->a > PUNTERS || bid->a == i + 1 || !p->view.casino.slots[bid->a - 1].machine))
                return;
            settle(p, i);
            s->watch = bid->a;
            s->ride = !bid->a ? 0 : sum > BET_MAX ? BET_MAX : sum;
            break;
        case BID_SPIN:
            if (s->machine && !s->pending && sum && sum <= BET_MAX && casino_take(p, i, sum * CHIP))
            {
                s->stake = sum;
                spin(p, i, 0, true);
            }
            break;
        case BID_BONUS:
            if (s->machine && s->pending)
                spin(p, i, s->machine - 1 == SLOT_OLYMPUS ? 1 + bid->a % GODS : s->pending, false);
            break;
        case BID_BONUS_BUY:
            if (s->machine && !s->pending && sum && sum <= BET_MAX && casino_take(p, i, sum * CHIP * SLOT_PRICE))
            {
                s->stake = sum;
                s->pending = slot_buy_mode(s->machine - 1);
            }
            break;
    }
}

// --- Játékosok ---------------------------------------------------------------

static void stand(NetParty *p, int i, int table)
{
    CasinoView *c = &p->view.casino;
    if (!casino_seated(c, table, i))
        return;
    c->seats[table] &= ~(1 << i);
    if (table == TABLE_ROULETTE) roulette_stand(p, i);
    if (table == TABLE_BLACKJACK) blackjack_stand(p, i);
    if (table == TABLE_POKER) poker_stand(p, i);
}

static void stand_all(NetParty *p, int i)
{
    for (int t = 0; t < TABLES; t++)
        stand(p, i, t);
    settle(p, i);
    p->view.casino.slots[i].watch = p->view.casino.slots[i].ride = 0;
}

void casino_leave(NetParty *p, int i)
{
    CasinoView *c = &p->view.casino;
    stand_all(p, i);
    // Ami még az asztalon van, a házé: a helyére más jöhet.
    memset(c->roulette.sum[i], 0, sizeof(c->roulette.sum[i]));
    if (c->blackjack.phase == BJ_BET || c->blackjack.phase == BJ_PAY)
        c->blackjack.seats[i] = (BlackjackSeat){ 0 };
    p->casino.ride_on[i] = 0;
    for (int k = 0; k < PUNTERS; k++)
    {
        if (c->slots[k].watch == i + 1)
            c->slots[k].watch = c->slots[k].ride = 0;
        if (p->casino.ride_on[k] == i + 1)
            p->casino.ride_on[k] = 0;
    }
    c->slots[i] = (SlotView){ 0 };
    c->chips[i] = 0;
    c->ack[i] = 0;
}

void casino_arrive(NetParty *p, int i, uint32_t chips, const Bid *bid)
{
    casino_leave(p, i);
    p->view.casino.chips[i] = chips > CHIPS_MAX ? CHIPS_MAX : chips;
    p->view.casino.ack[i] = bid->seq; // Amit még az előző gazdának szánt, azt nem hajtja végre
}

static void bank(NetParty *p, int i, const Bid *bid)
{
    CasinoView *c = &p->view.casino;
    NetReward *r = &p->view.rewards[i];
    int sum = bid_sum(bid);
    if (bid->op == BID_GIFT && casino_worth(c, i) < FREE_UNDER)
        casino_give(p, i, FREE_CHIPS);
    if (bid->op == BID_BUY && sum <= r->garas && c->chips[i] + sum <= CHIPS_MAX)
    {
        r->garas -= sum;
        casino_give(p, i, sum);
    }
    if (bid->op == BID_SELL && sum <= GARAS_MAX - r->garas && casino_take(p, i, sum))
        r->garas += sum;
}

static void obey(NetParty *p, int i, const Bid *bid)
{
    CasinoView *c = &p->view.casino;
    switch (bid->op)
    {
        case BID_BUY: case BID_SELL: case BID_GIFT: bank(p, i, bid); break;
        case BID_SIT:
            if (bid->a >= TABLES)
                return;
            for (int t = 0; t < TABLES; t++)
                if (t != bid->a)
                    stand(p, i, t); // Egyszerre csak egy helyen ülhet
            settle(p, i);
            c->slots[i].watch = c->slots[i].ride = 0;
            if (bid->a == TABLE_POKER && !(c->seats[TABLE_POKER] & ~(1 << i)) && !(c->poker.humans | p->casino.ghosts))
                c->poker.blind = bid->b % POKER_BLINDS;
            c->seats[bid->a] |= 1 << i;
            break;
        case BID_STAND: if (bid->a < TABLES) stand(p, i, bid->a); break;
        case BID_READY:
            if (bid->a == TABLE_BLACKJACK && casino_seated(c, TABLE_BLACKJACK, i)) blackjack_bid(p, i, bid);
            if (bid->a == TABLE_ROULETTE && casino_seated(c, TABLE_ROULETTE, i)) roulette_bid(p, i, bid);
            break;
        case BID_PLACE: case BID_CLEAR: if (casino_seated(c, TABLE_ROULETTE, i)) roulette_bid(p, i, bid); break;
        case BID_STAKE: case BID_CARD: if (casino_seated(c, TABLE_BLACKJACK, i)) blackjack_bid(p, i, bid); break;
        case BID_POKER: case BID_BOTS: if (casino_seated(c, TABLE_POKER, i)) poker_bid(p, i, bid); break;
        default: slot_bid(p, i, bid); break;
    }
}

bool casino_inside(const HostPacket *v, int i)
{
    const PlayerPacket *a = &v->players[i];
    return a->id && casino_room(room_index(a->x / 16, a->y / 16));
}

void casino_tick(NetParty *p)
{
    HostPacket *v = &p->view;
    for (int i = 0; i < PUNTERS; i++)
    {
        const Bid *bid = &v->players[i].bid;
        if (!v->players[i].id)
            continue;
        bool inside = casino_inside(v, i);
        if (!inside)
            stand_all(p, i);
        if (bid->seq == v->casino.ack[i])
            continue;
        v->casino.ack[i] = bid->seq;
        if (inside)
            obey(p, i, bid);
    }
    roulette_tick(p);
    blackjack_tick(p);
    poker_tick(p);
}
