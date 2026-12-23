#include "tavern.h"

#include <stddef.h>

#include "net_party.h"
#include "regions.h"
#include "world.h"

_Static_assert(SEATS == NET_MAX_PLAYERS, "Egy hely egy játékos");

#define JOIN_TIME  (20 * 60)
#define DICE_TIME  (6 * 60)
#define DRINK_TIME (5 * 60)
#define SHOW_TIME  (6 * 60)
#define RACE_TIME  (75 * 60) // Eddigre biztosan beér valaki
#define ROUNDS     12

bool tavern_room(int room)
{
    return room == ROOM_TAVERN || room == ROOM_SHIPBAR || room == ROOM_FIRE_INN || room == ROOM_ICE_INN
           || room == ROOM_GOLD_INN || room == ROOM_SAND_INN || room == ROOM_DEEP_INN;
}

bool tavern_table(int x, int z)
{
    if (!tavern_room(room_index(x, z)))
        return false;
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -2; dx <= 2; dx++)
            if (world_prop(x + dx, z + dz) == PROP_TABLE)
                return true;
    return false;
}

int tavern_stake(int index)
{
    static const uint16_t stakes[] = { 20, 100, 500 };
    return (unsigned)index < 3 ? stakes[index] : 0;
}

const char *tavern_name(int game)
{
    static const char *const names[GAMES] = { "", "Huszonegy kockával", "Ivóverseny", "Libafuttatás" };
    return (unsigned)game < GAMES ? names[game] : "";
}

static int length(const TavernView *t)
{
    if (t->phase == ROUND_JOIN) return JOIN_TIME;
    if (t->phase == ROUND_SHOW) return SHOW_TIME;
    return t->game == GAME_DICE ? DICE_TIME : t->game == GAME_DRINK ? DRINK_TIME : RACE_TIME;
}

static bool human(const TavernView *t, int seat) { return t->humans >> seat & 1; }

static bool present(const NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    return a->id && a->zone == p->view.zone && room_index(a->x / 16, a->y / 16) == p->view.live.tavern.room;
}

static void phase(NetParty *p, TavernPhase next)
{
    p->view.live.tavern.phase = next;
    p->table.clock = 0;
}

static void show(NetParty *p, int winners)
{
    TavernView *t = &p->view.live.tavern;
    t->winners = winners;
    phase(p, ROUND_SHOW);
    int count = 0;
    for (int i = 0; i < SEATS; i++)
        count += winners >> i & 1;
    for (int i = 0; count && i < SEATS; i++)
        if (winners >> i & 1 && human(t, i))
            party_gain(p, i, 0, t->stake * 10 * SEATS / count);
}

// A legjobbak bitjei azok közül, akik a mask szerint versenyben vannak.
static int best(const TavernView *t, int mask, bool low)
{
    int top = -1, found = 0;
    for (int i = 0; i < SEATS; i++)
    {
        int score = low ? 255 - t->seats[i].value : t->seats[i].value;
        if (!(mask >> i & 1) || score < top)
            continue;
        found = score > top ? 1 << i : found | 1 << i;
        top = score;
    }
    return found;
}

static int in_game(const TavernView *t)
{
    int mask = 0;
    for (int i = 0; i < SEATS; i++)
        if (t->seats[i].state != SEAT_OUT)
            mask |= 1 << i;
    return mask;
}

// --- Kocka: ki áll meg közelebb a huszonegyhez? --------------------------------

static void roll(NetParty *p, int seat)
{
    TavernSeat *s = &p->view.live.tavern.seats[seat];
    s->extra = rng_range(&p->rng, 1, 6);
    s->value += s->extra;
    if (s->value > DICE_GOAL)
        s->state = SEAT_OUT;
    else if (s->value == DICE_GOAL)
        s->state = SEAT_STAND;
}

static void dice_round(NetParty *p)
{
    TavernView *t = &p->view.live.tavern;
    int playing = 0;
    for (int i = 0; i < SEATS; i++)
    {
        TavernSeat *s = &t->seats[i];
        if (s->state == SEAT_IN && !s->done)
        {
            // A törzsvendégek a 17-18 körül állnak meg, aki elalszik, az is.
            if (!human(t, i) && s->value < 17 + i % 2)
                roll(p, i);
            else
                s->state = SEAT_STAND;
        }
        s->done = 0;
        playing += s->state == SEAT_IN;
    }
    t->round++;
    if (!playing)
        show(p, best(t, in_game(t), false));
}

// --- Ivóverseny: a mutatót a zöldben kell megállítani ---------------------------

static void sip(NetParty *p, int seat, int how)
{
    static const uint8_t cost[] = { 34, 19, 9 };
    TavernView *t = &p->view.live.tavern;
    TavernSeat *s = &t->seats[seat];
    int value = s->value + cost[how > DRINK_PERFECT ? DRINK_SPILL : how] + t->round;
    s->value = value > DRUNK ? DRUNK : value;
    s->extra = how;
    s->done = 1;
}

static void drink_round(NetParty *p)
{
    TavernView *t = &p->view.live.tavern;
    int before = in_game(t);
    for (int i = 0; i < SEATS; i++)
    {
        TavernSeat *s = &t->seats[i];
        if (s->state == SEAT_IN && !s->done)
        {
            int luck = rng_range(&p->rng, 0, 99);
            sip(p, i, human(t, i) || luck < 25 ? DRINK_SPILL : luck < 78 ? DRINK_GOOD : DRINK_PERFECT);
        }
        s->done = 0;
        if (s->value >= DRUNK)
            s->state = SEAT_OUT;
    }
    t->round++;
    int now = in_game(t);
    if (!now)
        show(p, before); // Egyszerre estek az asztal alá
    else if (!(now & (now - 1)))
        show(p, now);
    else if (t->round >= ROUNDS)
        show(p, best(t, now, true));
}

// --- Libafuttatás ----------------------------------------------------------------

static void cheer(NetParty *p, int seat)
{
    TavernSeat *s = &p->view.live.tavern.seats[seat];
    if (s->state == GOOSE_PECK)
        s->state = GOOSE_RUN; // Felriad, ez nem fárasztja
    else if (s->state == GOOSE_RUN && s->extra >= CHEER_COST)
    {
        s->extra -= CHEER_COST;
        s->state = GOOSE_FAST;
        p->table.spell[seat] = 80;
    }
}

static void race(NetParty *p)
{
    TavernView *t = &p->view.live.tavern;
    TavernBrain *b = &p->table;
    int home = 0;
    if (b->clock % 4)
        return;
    for (int i = 0; i < SEATS; i++)
    {
        TavernSeat *s = &t->seats[i];
        if (b->spell[i])
            b->spell[i] = b->spell[i] > 4 ? b->spell[i] - 4 : 0;
        if (!b->spell[i] && s->state != GOOSE_RUN)
            s->state = GOOSE_RUN;
        else if (s->state == GOOSE_RUN && rng_chance(&p->rng, 1, 110))
        {
            s->state = GOOSE_PECK; // Talált egy morzsát
            b->spell[i] = 150;
        }
        if (!human(t, i) && rng_chance(&p->rng, 1, s->state == GOOSE_PECK ? 16 : 45))
            cheer(p, i);
        if (b->clock % 16 == 0 && s->extra < 100)
            s->extra++;
        b->run[i] += s->state == GOOSE_PECK ? 0 : s->state == GOOSE_FAST ? 12 : rng_range(&p->rng, 3, 7);
        s->value = b->run[i] / 16 > TRACK ? TRACK : b->run[i] / 16;
        home |= (s->value >= TRACK) << i;
    }
    if (home || b->clock >= RACE_TIME)
        show(p, home ? home : best(t, (1 << SEATS) - 1, false));
}

// --- Az asztal -----------------------------------------------------------------

static bool pay(NetParty *p, int i, int stake)
{
    NetReward *r = &p->view.rewards[i];
    if (r->garas < stake)
        return false;
    r->garas -= stake;
    return true;
}

static void begin(NetParty *p)
{
    TavernView *t = &p->view.live.tavern;
    phase(p, ROUND_PLAY);
    for (int i = 0; i < SEATS; i++)
        if (t->game == GAME_DICE)
        {
            roll(p, i); // Két dobással kezdenek
            roll(p, i);
        }
        else if (t->game == GAME_RACE)
            t->seats[i].extra = 60;
}

void tavern_act(NetParty *p, int i, int op, int value)
{
    TavernView *t = &p->view.live.tavern;
    const PlayerPacket *a = &p->view.players[i];
    int room = room_index(a->x / 16, a->y / 16);
    if (op == TABLE_OPEN)
    {
        int stake = tavern_stake(value >> 4);
        // Két külön gépen egyszerre nyitott asztal: a második beül az elsőhöz.
        if (t->game || !(value & 15) || (value & 15) >= GAMES || !stake || !tavern_table(a->x / 16, a->y / 16)
            || !pay(p, i, stake))
            return;
        *t = (TavernView){ .game = value & 15, .room = room, .stake = stake / 10, .humans = 1 << i };
        p->table = (TavernBrain){ .opener = i };
        return;
    }
    if (!t->game || room != t->room)
        return;
    if (op == TABLE_JOIN)
    {
        // Csak azért a tétért ül be, amit látott.
        if (t->phase == ROUND_JOIN && !human(t, i) && value == t->stake && pay(p, i, t->stake * 10))
            t->humans |= 1 << i;
        return;
    }
    if (!human(t, i))
        return;
    TavernSeat *s = &t->seats[i];
    if (op == TABLE_LEAVE)
        t->humans &= ~(1 << i);
    else if (op == TABLE_START && t->phase == ROUND_JOIN && i == p->table.opener)
        begin(p);
    else if (op == TABLE_MOVE && t->phase == ROUND_PLAY)
    {
        if (t->game == GAME_RACE)
            cheer(p, i);
        else if (s->state == SEAT_IN && !s->done)
        {
            if (t->game == GAME_DRINK)
                sip(p, i, value);
            else if (value)
            {
                roll(p, i);
                s->done = 1;
            }
            else
                s->state = SEAT_STAND;
        }
    }
}

void tavern_tick(NetParty *p)
{
    TavernView *t = &p->view.live.tavern;
    TavernBrain *b = &p->table;
    if (!t->game)
        return;
    for (int i = 0; i < SEATS; i++)
        if (human(t, i) && !present(p, i))
            t->humans &= ~(1 << i); // Kisétált: a helyére törzsvendég ül
    if (!t->humans)
    {
        *t = (TavernView){ 0 };
        return;
    }
    if (!human(t, b->opener)) // Aki nyitotta, elment: másvalaki indíthat
        for (int i = 0; i < SEATS; i++)
            if (human(t, i))
                b->opener = i;
    int all = length(t);
    b->clock++;
    t->left = (all - b->clock + 3) / 4 > 255 ? 255 : (all - b->clock + 3) / 4;
    if (t->phase == ROUND_JOIN)
    {
        if (b->clock >= all || t->humans == (1 << SEATS) - 1)
            begin(p);
    }
    else if (t->phase == ROUND_SHOW)
    {
        if (b->clock >= all)
            *t = (TavernView){ 0 };
    }
    else if (t->game == GAME_RACE)
        race(p);
    else
    {
        // Ha minden játékos lépett, nem vár tovább, de a mozdulatot hagyja látszani.
        bool waiting = false;
        for (int i = 0; i < SEATS; i++)
            waiting |= human(t, i) && t->seats[i].state == SEAT_IN && !t->seats[i].done;
        if (!waiting && b->clock < all - 50)
            b->clock = all - 50;
        if (b->clock < all)
            return;
        b->clock = 0;
        if (t->game == GAME_DICE)
            dice_round(p);
        else
            drink_round(p);
    }
}
