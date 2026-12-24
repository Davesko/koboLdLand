// A kaszinó a gazdánál: zseton, asztalok, gépek, nézők. Futtatás: make test

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "blackjack.h"
#include "casino_felt.h"
#include "journal.h"
#include "land.h"
#include "net_party.h"
#include "nodes.h"
#include "poker.h"
#include "regions.h"
#include "roulette.h"
#include "slots.h"
#include "wire.h"
#include "world.h"

static NetParty party;
static PlayerPacket in[4];
static HostPacket *const v = &party.view;
static CasinoView *const c = &party.view.casino;

static void tick(int frames)
{
    while (frames-- > 0)
        party_tick(&party, in);
}

static void bid(int i, int op, int a, int b, int sum)
{
    in[i].bid = (Bid){ in[i].bid.seq + 1, op, a, b, sum, sum >> 8 };
    tick(1);
    assert(c->ack[i] == in[i].bid.seq);
}

static void go(int i, int room, int x, int z)
{
    in[i].x = (ROOM_LEFT(room) + x) * 16 + 8;
    in[i].y = (ROOM_NORTH(room) + z) * 16 + 8;
}

static void start(int players, uint32_t chips)
{
    party_init(&party, 99);
    memset(in, 0, sizeof(in));
    for (int i = 0; i < players; i++)
    {
        party_welcome(&party, i, &(Carry){ .level = 5, .garas = 1000, .potions = 5 });
        party.purse[i] = chips;
        in[i] = (PlayerPacket){ .id = i + 1, .class_id = CLASS_WARRIOR, .zone = 2, .weapon = ITEM_SWORD, .bid.seq = 7 };
        go(i, ROOM_GOLDBUTT, 11 + i, 12);
    }
    tick(1);
    for (int i = 0; i < players; i++)
        assert(v->players[i].id && c->chips[i] == chips && c->ack[i] == 7);
}

static int64_t all_chips(int players)
{
    int64_t sum = 0;
    for (int i = 0; i < players; i++)
        sum += casino_worth(c, i);
    return sum;
}

static void test_bank(void)
{
    start(1, 0);
    bid(0, BID_BUY, 0, 0, 400);
    assert(c->chips[0] == 400 && v->rewards[0].garas == 600);
    bid(0, BID_BUY, 0, 0, 601);
    assert(c->chips[0] == 400);
    bid(0, BID_SELL, 0, 0, 350);
    assert(c->chips[0] == 50 && v->rewards[0].garas == 950);
    bid(0, BID_GIFT, 0, 0, 0);
    assert(c->chips[0] == 250);
    bid(0, BID_GIFT, 0, 0, 0);
    assert(c->chips[0] == 250); // Van még miből játszania
    tick(50); // Ugyanaz a parancs nem fut le kétszer
    assert(c->chips[0] == 250);
    // Kaszinón kívül nem hajtja végre.
    go(0, ROOM_TAVERN, 8, 8);
    bid(0, BID_BUY, 0, 0, 100);
    assert(c->chips[0] == 250);
}

static void test_spots(void)
{
    int seen = 0;
    static const uint8_t rooms[] = { ROOM_CASINO, ROOM_GOLDBUTT };
    for (int r = 0; r < 2; r++)
    {
        seen = 0;
        for (int z = 0; z < 24; z++)
            for (int x = 0; x < 24; x++)
            {
                int wx = ROOM_LEFT(rooms[r]) + x, wz = ROOM_NORTH(rooms[r]) + z;
                int prop = world_prop(wx, wz), spot = prop == PROP_NONE || prop == PROP_RUG ? casino_spot(wx, wz) : -1;
                if (spot >= 0)
                    seen |= 1 << spot;
            }
        assert(seen == (1 << (SPOT_CASH + 1)) - 1); // Mindkét kaszinóban minden játék ott van
    }
    assert(casino_spot(ROOM_LEFT(ROOM_TAVERN) + 5, ROOM_NORTH(ROOM_TAVERN) + 8) < 0);
}

static void test_roulette(void)
{
    start(3, 10000);
    bid(0, BID_PLACE, SPOT_RED, 0, 10);
    assert(c->chips[0] == 10000); // Áll, nem játszik
    for (int i = 0; i < 2; i++)
        bid(i, BID_SIT, TABLE_ROULETTE, 0, 0);
    // Ugyanarra a helyre, egymás mellé.
    bid(0, BID_PLACE, SPOT_RED, 0, 10);
    bid(0, BID_PLACE, SPOT_RED, 0, 5);
    bid(1, BID_PLACE, SPOT_RED, 0, 7);
    bid(1, BID_PLACE, 17, 0, 9999);
    assert(c->roulette.sum[0][0] == 15 && c->roulette.sum[1][0] == 7 && c->roulette.sum[1][1] == BET_MAX);
    assert(c->chips[0] == 9850 && c->chips[1] == 10000 - 70 - 5000 && all_chips(3) == 30000);
    bid(1, BID_CLEAR, 0, 0, 0);
    assert(c->chips[1] == 10000);
    bid(1, BID_PLACE, SPOT_BLACK, 0, 15);
    bid(0, BID_READY, TABLE_ROULETTE, 0, 0);
    tick(30);
    assert(c->roulette.phase == RT_BET);
    bid(1, BID_READY, TABLE_ROULETTE, 0, 0);
    tick(2);
    assert(c->roulette.phase == RT_SPIN && c->roulette.result < 37);
    int n = c->roulette.result;
    // Pörgés közben már nem lehet, a felállónak is jár a nyereménye.
    bid(1, BID_PLACE, SPOT_BLACK, 0, 15);
    bid(0, BID_STAND, TABLE_ROULETTE, 0, 0);
    tick(RT_SPIN_TIME);
    assert(c->chips[0] == (roulette_red(n) ? 10150u : 9850u) && c->chips[1] == (n && !roulette_red(n) ? 10150u : 9850u));
    assert(c->roulette.history[0] == n);
    tick(RT_PAY_TIME);
    assert(c->roulette.phase == RT_BET && !c->roulette.sum[1][0]);
    // Elsétált: a tétje visszajár.
    bid(1, BID_PLACE, 3, 0, 20);
    uint32_t had = casino_worth(c, 1);
    go(1, ROOM_TAVERN, 8, 8);
    tick(1);
    assert(c->chips[1] == had && !c->seats[TABLE_ROULETTE]);
}

static void test_blackjack(void)
{
    start(2, 900000);
    for (int i = 0; i < 2; i++)
        bid(i, BID_SIT, TABLE_BLACKJACK, 0, 0);
    int splits = 0, doubles = 0, insured = 0;
    for (int round = 0; round < 400; round++)
    {
        for (int i = 0; i < 2; i++)
        {
            bid(i, BID_STAKE, 0, 0, 20);
            bid(i, BID_READY, TABLE_BLACKJACK, 0, 0);
        }
        int guard = 0;
        while (c->blackjack.phase != BJ_BET || guard < 3)
        {
            assert(++guard < 3000);
            tick(1);
            for (int i = 0; i < 2; i++)
                for (int m = BJ_INSURE; m >= 0; m--)
                    if (blackjack_can(c, i, m) && (m != BJ_HIT || blackjack_total(c->blackjack.seats[i].card[c->blackjack.turn % 2], c->blackjack.seats[i].n[c->blackjack.turn % 2], NULL) < 16)
                        && (m != BJ_STAND || blackjack_total(c->blackjack.seats[i].card[c->blackjack.turn % 2], c->blackjack.seats[i].n[c->blackjack.turn % 2], NULL) >= 16))
                    {
                        splits += m == BJ_SPLIT, doubles += m == BJ_DOUBLE, insured += m == BJ_INSURE;
                        bid(i, BID_CARD, m, 0, 0);
                        break;
                    }
            assert(c->blackjack.dealer[1] == NO_CARD || c->blackjack.phase != BJ_PLAY);
        }
    }
    assert(splits > 10 && doubles > 50 && insured > 10);
}

static void test_poker(void)
{
    start(4, 3000);
    // Ketten játszanak gépek nélkül: a pénzük csak egymásé és a házé lehet.
    for (int i = 0; i < 2; i++)
        bid(i, BID_SIT, TABLE_POKER, 0, 0);
    bid(0, BID_BOTS, 0, 0, 0);
    int hands = 0, last = 0;
    for (int t = 0; t < 60000; t++)
    {
        tick(1);
        int turn = c->poker.turn;
        if (turn < 4 && !(t % 7))
            bid(turn, BID_POKER, t % 5 ? PK_CALL : PK_RAISE, 0, poker_high(&c->poker) + 20);
        if (c->poker.phase != last && c->poker.phase == PK_SHOW)
            hands++;
        last = c->poker.phase;
        int64_t now = all_chips(4) + (c->poker.phase && c->poker.phase != PK_SHOW ? poker_pot(&c->poker) * CHIP : 0);
        if (now > 12000) printf("%d: %lld, szakasz %d, kassza %d, ülők %d, zseton %u %u, verem %d %d %d %d\n", t, (long long)now, c->poker.phase, poker_pot(&c->poker), c->poker.humans, c->chips[0], c->chips[1], c->poker.stack[0], c->poker.stack[1], c->poker.stack[2], c->poker.stack[3]);
        assert(now <= 12000);
        if (!c->seats[TABLE_POKER])
            break;
    }
    assert(hands > 5 && c->chips[2] == 3000 && c->chips[3] == 3000);
    // Géppel hárman-négyen, és a felállónak a zsetonja visszajár.
    start(1, 3000);
    bid(0, BID_SIT, TABLE_POKER, 0, 0);
    tick(4 * 60);
    assert(c->poker.phase >= PK_PREFLOP && c->poker.state[1] != SEAT_EMPTY && c->poker.state[3] != SEAT_EMPTY);
    uint32_t worth = casino_worth(c, 0);
    bid(0, BID_STAND, TABLE_POKER, 0, 0);
    assert(c->chips[0] == worth && worth >= 2900 && worth <= 3000);
}

// Aki kör közben ment el, annak a tétje nem a helyére érkezőé.
static void test_heir(void)
{
    start(2, 900000);
    for (int i = 0; i < 2; i++)
    {
        bid(i, BID_SIT, TABLE_BLACKJACK, 0, 0);
        bid(i, BID_STAKE, 0, 0, 500);
    }
    for (int i = 0; i < 2; i++)
        bid(i, BID_READY, TABLE_BLACKJACK, 0, 0);
    for (int guard = 0; c->blackjack.phase == BJ_BET; guard++)
    {
        assert(guard < 60);
        tick(1);
    }
    party.casino.ghosts = 2;
    casino_arrive(&party, 1, 70, &in[1].bid);
    assert(!c->blackjack.seats[1].bet[0] && !party.casino.ghosts && c->blackjack.seats[0].bet[0] == 500);
    for (int t = 0; t < 60 * 60; t++)
    {
        tick(1);
        assert(c->chips[1] == 70);
    }
}

static void test_slots(void)
{
    start(3, 100000);
    for (int m = 0; m < SLOTS; m++)
    {
        bid(0, BID_SLOT, m, 0, 0);
        bid(1, BID_WATCH, 1, 0, 5);
        bid(2, BID_WATCH, 1, 0, 0);
        for (int k = 0; k < 40; k++)
        {
            uint32_t was = c->chips[0], rider = c->chips[1], idle = c->chips[2];
            bool bonus = c->slots[0].pending;
            bid(0, bonus ? BID_BONUS : BID_SPIN, 1, 0, 50);
            // Ugyanabból a magból mindenki ugyanazt látja, és a beszálló a saját tétje szerint kap.
            int more;
            const SlotView *s = &c->slots[0];
            uint32_t win = slot_run(m, s->mode, s->seed, &more);
            assert(s->pending == more && c->chips[0] == was - (bonus ? 0 : 500) + 500 * (int64_t)win / 100);
            assert(c->chips[1] == rider - (bonus ? 0 : 50) + (50 * win + 50) / 100 && c->chips[2] == idle);
        }
        while (c->slots[0].pending)
            bid(0, BID_BONUS, 0, 0, 0);
        uint32_t was = c->chips[0], rider = c->chips[1];
        bid(0, BID_BONUS_BUY, 0, 0, 10);
        assert(c->slots[0].pending && c->chips[0] == was - 10000);
        bid(0, BID_SPIN, 0, 0, 10);
        assert(c->chips[0] == was - 10000); // Előbb a bónusz
        bid(0, BID_BONUS, 2, 0, 0);
        assert(!c->slots[0].pending && c->chips[1] == rider);
    }
    // Aki a függő bónuszt otthagyja, helyette lejátszódik.
    bid(0, BID_BONUS_BUY, 0, 0, 10);
    uint32_t was = c->chips[0];
    bid(0, BID_SIT, TABLE_ROULETTE, 0, 0);
    assert(!c->slots[0].machine && c->chips[0] >= was && c->seats[TABLE_ROULETTE] == 1);
    // A nézett játékos kilép: a nézője felszabadul.
    bid(2, BID_SLOT, 0, 0, 0);
    bid(1, BID_WATCH, 3, 0, 5);
    in[2] = (PlayerPacket){ 0 };
    tick(1);
    assert(!c->slots[1].watch && !c->slots[2].machine && !c->chips[2]);
}

static void test_felt(void)
{
    // Minden tét a saját közepére bökve elérhető, és a képernyő gombjai fölött van.
    for (int spot = 0; spot < SPOTS; spot++)
    {
        int x, y;
        felt_place(spot, &x, &y);
        assert(felt_at(x, y) == spot && x >= 0 && x < 256 && y > 18 && y < 112 && *felt_name(spot));
    }
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < 256; x++)
            assert(felt_at(x, y) >= -1 && felt_at(x, y) < SPOTS);
}

static void test_wire(void)
{
    start(2, 5);
    assert(wire_casino(v));
    go(1, ROOM_TAVERN, 8, 8);
    tick(1);
    assert(!wire_casino(v));
    for (int casino = 0; casino < 2; casino++)
    {
        int seen = 0, gap = 0;
        for (int t = 0; t < WIRE_ROUND * 2; t++)
        {
            int part = wire_turn(t, casino);
            seen |= 1 << part;
            gap = part ? gap + 1 : 0;
            assert(gap <= 3);
        }
        assert(seen == WIRE_ALL);
    }
}

int main(void)
{
    world_init();
    nodes_init();
    test_bank();
    test_spots();
    test_felt();
    test_roulette();
    test_blackjack();
    test_poker();
    test_heir();
    test_slots();
    test_wire();
    puts("Kaszinó: a zseton a helyén");
    return 0;
}
