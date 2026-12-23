#include "slots.h"

#include <string.h>

#define AT(x, y) ((y) * SLOT_SIDE + (x))
#define COL(c)   ((c) % SLOT_SIDE)
#define ROW(c)   ((c) / SLOT_SIDE)

enum { ST_DROP, ST_LOOK, ST_FALL, ST_END }; // Mi jön a következő lépésben

// A mért átlagokhoz igazítva: ezrelék, minden gép és bónusz 96%-ot fizet vissza.
// Mérés: tests/slots_test.c. Ha a szabályok változnak, újra kell mérni.
static const uint16_t scales[SLOTS][4] = {
    [SLOT_OLYMPUS] = { 172, 721, 880, 1406 },
    [SLOT_RATS] = { 481, 16648, 16648 },
    [SLOT_TOME] = { 441, 608 },
};

const char *slot_name(int machine)
{
    static const char *const names[SLOTS] = { "Kobolimposz", "Csatornabanda", "Csikkonomikon" };
    return (unsigned)machine < SLOTS ? names[machine] : "";
}

int slot_buy_mode(int machine) { return machine == SLOT_TOME ? 3 : 1; }
uint32_t slot_max(int machine) { return machine == SLOT_RATS ? 1000000 : 500000; }

static void clean(SlotGame *g)
{
    memset(g->from, 0, sizeof(g->from));
    memset(g->mark, 0, sizeof(g->mark));
    g->gain = 0;
}

static void gain(SlotGame *g, uint32_t raw)
{
    int mode = !g->mode ? 0 : g->machine == SLOT_TOME ? 1 : g->mode;
    uint64_t all = (uint64_t)raw * scales[g->machine][mode] + g->rest;
    uint32_t sum = all / 1000, room = slot_max(g->machine) - g->win;
    g->rest = all % 1000;
    sum = sum > room ? room : sum;
    g->gain += sum;
    g->win += sum;
}

static int near(const SlotGame *g, int cell, int side)
{
    int x = COL(cell) + (side == 0) - (side == 1), y = ROW(cell) + (side == 2) - (side == 3);
    return x < 0 || y < 0 || x >= g->size || y >= g->size ? -1 : AT(x, y);
}

// --- Új jelek ----------------------------------------------------------------

static int fresh(SlotGame *g)
{
    int d = rng_range(&g->rng, 0, 999);
    if (g->machine == SLOT_OLYMPUS)
        return d < 12 ? SYM_WILD : d < 210 ? SYM_GOD + d % GODS : SYM_LOW + d % 5;
    if (g->machine == SLOT_TOME)
        return d < 8 ? SYM_WILD : d < 440 ? SYM_HIGH + d % 4 : SYM_HIGH + 4 + d % 4;
    // Alkatrész: d < 40, súlyok szerint.
    static const uint8_t parts[40] = {
        PART_BLOB, PART_BLOB, PART_BLOB, PART_BLOB, PART_BLOB, PART_BLOB, PART_BLOB, PART_SILO, PART_SILO, PART_SILO,
        PART_CAR, PART_CAR, PART_CAR, PART_CAR, PART_CAR, PART_CAR, PART_CAR, PART_CAR, PART_CAR, PART_COIN,
        PART_COIN, PART_COIN, PART_COIN, PART_COIN, PART_COIN, PART_COIN, PART_MULT, PART_MULT, PART_MULT, PART_MULT,
        PART_MULT, PART_BOOST, PART_BOOST, PART_BOOST, PART_BOOST, PART_COIN, PART_BONUS, PART_BONUS, PART_BONUS, PART_BONUS,
    };
    return d >= 40 ? SYM_GEM + d % 5 : SYM_PART + (parts[d] == PART_BONUS && g->mode ? PART_COIN : parts[d]);
}

static void fill(SlotGame *g)
{
    memset(g->cell, 0, sizeof(g->cell));
    memset(g->extra, 0, sizeof(g->extra));
    for (int y = 0; y < g->size; y++)
        for (int x = 0; x < g->size; x++)
        {
            g->cell[AT(x, y)] = fresh(g);
            g->from[AT(x, y)] = g->size;
        }
}

// Ami eltűnt, annak a helyére leesik a fölötte lévő, és ha kell, felülről új jön.
static void fall(SlotGame *g, bool refill)
{
    for (int x = 0; x < g->size; x++)
    {
        int to = 0;
        for (int y = 0; y < g->size; y++)
        {
            int c = AT(x, y), t = AT(x, to);
            if (!g->cell[c])
                continue;
            if (g->cell[c] == SYM_CAR && g->machine == SLOT_RATS)
                g->car = t;
            g->cell[t] = g->cell[c];
            g->extra[t] = g->extra[c];
            g->from[t] = y - to++;
        }
        for (int k = to; k < g->size; k++)
        {
            int t = AT(x, k);
            g->extra[t] = 0;
            g->cell[t] = refill ? fresh(g) : 0;
            g->from[t] = refill ? g->size - to : 0;
        }
    }
}

// --- Kobolimposz ---------------------------------------------------------------

static bool god(int s) { return s >= SYM_GOD && s < SYM_GOD + GODS; }

// Hány cella egyforma innen egy irányban. A jel, vagy 0: vegyes őskoboldok.
static int run(const SlotGame *g, int cell, int step, int left, int *symbol)
{
    int s = 0, n = 0;
    bool mixed = false;
    for (; n < left; n++, cell += step)
    {
        int c = g->cell[cell];
        if (!c)
            break;
        if (c == SYM_WILD)
            continue;
        if (!s)
            s = c;
        else if (c != s)
        {
            if (!god(c) || !god(s))
                break;
            // A három egyforma többet ér, mint a hosszabb vegyes.
            if (n >= 3 && !mixed)
                break;
            mixed = true;
        }
    }
    *symbol = mixed ? 0 : s ? s : SYM_GOD;
    return n;
}

static bool olympus_wins(SlotGame *g)
{
    static const uint16_t pays[SYM_LOW + 5][3] = { { 60, 150, 400 }, { 0 }, { 300, 1000, 5000 }, { 200, 600, 3000 }, { 150, 450, 2500 },
                                                  { 60, 180, 600 }, { 50, 150, 500 }, { 40, 120, 400 }, { 30, 90, 300 }, { 20, 60, 250 } };
    uint8_t joker[10], jokers = 0;
    bool won = false;
    for (int way = 0; way < 2; way++)
        for (int line = 0; line < 5; line++)
            for (int k = 0; k < 3;)
            {
                int s, step = way ? SLOT_SIDE : 1, from = way ? AT(line, k) : AT(k, line);
                int n = run(g, from, step, 5 - k, &s);
                if (n < 3)
                {
                    k++;
                    continue;
                }
                gain(g, pays[s][n - 3] * g->mult);
                if (g->mult < 20)
                    g->mult++;
                if (!s || god(s))
                    g->meter += n - 2;
                for (int i = 0; i < n; i++)
                    g->mark[from + i * step] = 1;
                if (n == 3)
                    joker[jokers++] = from + step;
                k += n;
                won = true;
            }
    for (int i = 0; i < jokers; i++)
        g->mark[joker[i]] = 2; // Ide joker kerül
    return won;
}

static void help(SlotGame *g, int who)
{
    int seen = 0, kinds[16], n = 0;
    g->power = who;
    g->event = EV_POWER;
    for (int c = 0; c < SLOT_CELLS; c++)
        if (g->cell[c] > SYM_WILD && !(seen >> g->cell[c] & 1))
        {
            seen |= 1 << g->cell[c];
            kinds[n++] = g->cell[c];
        }
    if (who == GOD_BEER)
    {
        for (int k = rng_range(&g->rng, 1, 2), tries = 0; k && tries < 60; tries++)
        {
            int c = AT(rng_range(&g->rng, 0, 4), rng_range(&g->rng, 0, 4));
            if (g->cell[c] > SYM_WILD)
                g->cell[c] = SYM_WILD, g->mark[c] = 1, k--;
        }
        return;
    }
    if (!n)
        return;
    if (who == GOD_BUTT) // Egy jel átváltozik egy másikká
    {
        int a = rng_range(&g->rng, 0, n - 1), b = n > 1 ? (a + rng_range(&g->rng, 1, n - 1)) % n : a;
        for (int c = 0; c < SLOT_CELLS; c++)
            if (g->cell[c] == kinds[a])
                g->cell[c] = kinds[b], g->mark[c] = 1;
        return;
    }
    for (int k = 0; k < 2 && n; k++) // A villám két jelet elpusztít
    {
        int a = rng_range(&g->rng, 0, n - 1);
        for (int c = 0; c < SLOT_CELLS; c++)
            if (g->cell[c] == kinds[a])
                g->mark[c] = 3;
        kinds[a] = kinds[--n];
    }
    g->stage = ST_FALL;
}

static int left(const SlotGame *g)
{
    int n = 0;
    for (int c = 0; c < SLOT_CELLS; c++)
        n += g->cell[c] != 0;
    return n;
}

static void olympus_look(SlotGame *g)
{
    if (olympus_wins(g))
    {
        g->event = EV_WIN;
        g->stage = ST_FALL;
        return;
    }
    if (!g->mode && left(g) <= 3) // Majdnem üres tábla már bónuszt ér, a teljesen üres külön fizet
        g->bonus = 1;
    if (!left(g))
    {
        g->event = EV_CLEAR;
        g->stage = ST_DROP;
        gain(g, 5000);
        return;
    }
    if (!g->helped)
    {
        g->helped = 1;
        if (g->mode || rng_chance(&g->rng, 1, 6))
        {
            help(g, g->mode ? g->mode - 1 : rng_range(&g->rng, 0, GODS - 1));
            return;
        }
    }
    if (g->meter >= 4 && g->wrath < GODS) // Harag: mindhárman sorban
    {
        static const uint8_t order[GODS] = { GOD_BUTT, GOD_BEER, GOD_STORM };
        help(g, order[g->wrath++]);
        return;
    }
    g->stage = ST_DROP;
}

// --- Csatornabanda ---------------------------------------------------------------

#define FUEL 6

static void part(SlotGame *g, int what)
{
    static const uint16_t coins[] = { 100, 100, 200, 200, 300, 500, 1000, 2500 };
    g->power = what;
    if (g->meter < FUEL)
        g->meter++;
    switch (what)
    {
        case PART_BLOB:
            for (int i = 0; i < 5; i++)
                g->level[i] += g->level[i] < 7;
            break;
        case PART_SILO: g->used++; break; // A lépés végén nő a tábla
        case PART_CAR:
        {
            // Arra a színre vált, amelyikből a legtöbb van.
            int count[SYM_CAR] = { 0 }, best = g->color;
            for (int c = 0; c < SLOT_CELLS; c++)
                if (g->cell[c] >= SYM_GEM && g->cell[c] < SYM_CAR && !g->mark[c])
                    count[g->cell[c]]++;
            for (int s = SYM_GEM; s < SYM_CAR; s++)
                if (count[s] > count[best])
                    best = s;
            g->color = best;
            break;
        }
        case PART_COIN: gain(g, coins[rng_range(&g->rng, 0, 7)] * g->mult); break;
        case PART_MULT: g->mult += g->mult < 50; break;
        case PART_BOOST: g->boost = 4; break;
        case PART_BONUS: g->keys++; break;
    }
}

static void grow(SlotGame *g)
{
    while (g->used)
    {
        g->used--;
        if (g->size == SLOT_SIDE)
            continue;
        int k = g->size++;
        for (int i = 0; i < k; i++)
        {
            g->cell[AT(k, i)] = fresh(g);
            g->cell[AT(i, k)] = fresh(g);
            g->from[AT(k, i)] = g->from[AT(i, k)] = 1;
        }
        g->cell[AT(k, k)] = fresh(g);
        g->from[AT(k, k)] = 1;
    }
}

static void rats_look(SlotGame *g)
{
    static const uint8_t pays[8] = { 3, 6, 12, 24, 45, 80, 140, 250 };
    uint8_t queue[SLOT_CELLS + 1];
    int head = 0, tail = 0, last = g->car, parts = 0;
    if (++g->steps > 60)
    {
        g->stage = ST_DROP;
        return;
    }
    // A járgány végiggurul a színével egyező, összeérő köveken.
    queue[tail++] = g->car;
    g->mark[g->car] = 1;
    while (head < tail)
    {
        int c = queue[head++];
        for (int side = 0; side < 4; side++)
        {
            int n = near(g, c, side);
            if (n < 0 || g->mark[n] || g->cell[n] != g->color)
                continue;
            g->mark[n] = 1;
            queue[tail++] = last = n;
        }
    }
    int stones = tail - 1;
    // A mellettük lévő alkatrészeket is felszedi.
    for (int i = 0; i < tail; i++)
        for (int side = 0; side < 4; side++)
        {
            int n = near(g, queue[i], side);
            if (n >= 0 && !g->mark[n] && g->cell[n] >= SYM_PART)
                g->mark[n] = 2, parts++;
        }
    if (stones || parts)
    {
        if (stones)
            gain(g, stones * pays[g->level[g->color - 1]] * g->mult);
        if (stones >= 5 && g->meter < FUEL)
            g->meter++;
        for (int c = 0; c < SLOT_CELLS; c++)
            if (g->mark[c] == 2)
                part(g, g->cell[c] - SYM_PART);
        g->cell[g->car] = 0;
        g->car = last;
        g->cell[last] = SYM_CAR;
        g->mark[last] = 0;
        g->event = EV_WIN;
        g->stage = ST_FALL;
        return;
    }
    memset(g->mark, 0, sizeof(g->mark));
    if (!g->meter && !g->boost)
    {
        g->stage = ST_DROP;
        return;
    }
    // Benzinnel egy cellát halad a legközelebbi hasznos felé.
    int best = -1, far = 99;
    for (int y = 0; y < g->size; y++)
        for (int x = 0; x < g->size; x++)
        {
            int c = AT(x, y), dx = x - COL(g->car), dy = y - ROW(g->car);
            int d = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
            if ((g->cell[c] == g->color || g->cell[c] >= SYM_PART) && d < far)
                far = d, best = c;
        }
    if (best < 0)
    {
        g->stage = ST_DROP;
        return;
    }
    if (g->boost)
        g->boost--;
    else
        g->meter--;
    int dx = COL(best) - COL(g->car), dy = ROW(best) - ROW(g->car), ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    int to = near(g, g->car, ax >= ay ? (dx > 0 ? 0 : 1) : (dy > 0 ? 2 : 3));
    g->cell[g->car] = g->cell[to];
    g->mark[g->car] = 1;
    g->cell[to] = SYM_CAR;
    g->mark[to] = 1;
    g->car = to;
    g->event = EV_MOVE;
}

// --- Csikkonomikon -----------------------------------------------------------------

static bool in_big(const SlotGame *g, int c)
{
    int dx = COL(c) - COL(g->big), dy = ROW(c) - ROW(g->big);
    return g->big_left && dx >= 0 && dx < 2 && dy >= 0 && dy < 2;
}

static bool tome_wins(SlotGame *g)
{
    static const uint16_t pays[8][5] = { // 4, 5-6, 7-9, 10-14, 15+
        { 100, 250, 800, 4000, 20000 }, { 80, 180, 600, 2500, 10000 }, { 60, 140, 450, 1800, 7000 }, { 50, 110, 350, 1400, 5000 },
        { 20, 50, 150, 600, 2500 }, { 20, 45, 130, 500, 2000 }, { 15, 40, 110, 400, 1600 }, { 10, 30, 90, 350, 1400 } };
    bool won = false;
    for (int s = SYM_HIGH; s < SYM_HIGH + 8; s++)
    {
        uint8_t seen[SLOT_CELLS] = { 0 };
        for (int first = 0; first < SLOT_CELLS; first++)
        {
            if (seen[first] || g->cell[first] != s || in_big(g, first))
                continue;
            uint8_t queue[SLOT_CELLS];
            int head = 0, tail = 0, best = 1;
            queue[tail++] = first;
            seen[first] = 1;
            while (head < tail)
            {
                int c = queue[head++];
                best = g->extra[c] > best ? g->extra[c] : best;
                for (int side = 0; side < 4; side++)
                {
                    int n = near(g, c, side);
                    if (n >= 0 && !seen[n] && (g->cell[n] == s || g->cell[n] == SYM_WILD || in_big(g, n)))
                        seen[n] = 1, queue[tail++] = n;
                }
            }
            // A joker több csoportban is számít, ezért utána újra szabad.
            for (int i = 0; i < tail; i++)
                if (g->cell[queue[i]] != s || in_big(g, queue[i]))
                    seen[queue[i]] = 0;
            if (tail < 4)
                continue;
            int size = tail >= 15 ? 4 : tail >= 10 ? 3 : tail >= 7 ? 2 : tail >= 5 ? 1 : 0;
            gain(g, pays[s - SYM_HIGH][size] * best);
            for (int i = 0; i < tail; i++)
                g->mark[queue[i]] = 1;
            won = true;
        }
    }
    for (int c = 0; c < SLOT_CELLS; c++)
    {
        g->mark[c] = g->mark[c] && !in_big(g, c);
        if (g->mark[c] && g->meter < 250)
            g->meter++;
    }
    return won;
}

static void jokers(SlotGame *g, int n)
{
    for (int tries = 0; n && tries < 80; tries++)
    {
        int c = AT(rng_range(&g->rng, 0, 4), rng_range(&g->rng, 0, 4));
        if (g->cell[c] == SYM_WILD || in_big(g, c))
            continue;
        g->cell[c] = SYM_WILD;
        g->extra[c] = rng_chance(&g->rng, 1, 3) ? rng_range(&g->rng, 2, g->mode ? 10 : 5) : 0;
        g->mark[c] = 1;
        n--;
    }
}

static void tome_look(SlotGame *g)
{
    static const uint8_t doors[] = { 8, 16, 30 };
    if (tome_wins(g))
    {
        g->event = EV_WIN;
        g->stage = ST_FALL;
        return;
    }
    if (g->used < 3 && (g->mode || g->meter >= doors[g->used]))
    {
        g->event = EV_POWER;
        g->power = g->used++;
        if (g->power == TOME_HARVEST) // Két olcsó jel minden darabja elpusztul
        {
            int a = rng_range(&g->rng, 0, 3), b = (a + rng_range(&g->rng, 1, 3)) & 3;
            for (int c = 0; c < SLOT_CELLS; c++)
                if (g->cell[c] == SYM_HIGH + 4 + a || g->cell[c] == SYM_HIGH + 4 + b)
                    g->mark[c] = 3;
            g->stage = ST_FALL;
            return;
        }
        if (g->power == TOME_CHANGE) // Az olcsókból drága lesz
        {
            int to = SYM_HIGH + rng_range(&g->rng, 0, 3);
            for (int c = 0; c < SLOT_CELLS; c++)
                if (g->cell[c] >= SYM_HIGH + 4)
                    g->cell[c] = g->cell[c] & 1 ? to : SYM_HIGH + rng_range(&g->rng, 0, 3), g->mark[c] = 1;
            jokers(g, 1);
            return;
        }
        if (!g->big_left && rng_chance(&g->rng, 1, 4))
        {
            g->big = AT(rng_range(&g->rng, 0, 3), rng_range(&g->rng, 0, 3));
            g->big_left = 3;
        }
        jokers(g, rng_range(&g->rng, 2, 4));
        return;
    }
    if (!g->mode && g->meter >= BOOK_FULL)
        g->bonus = 1 + (g->meter - BOOK_FULL) / 6 > 7 ? 7 : 1 + (g->meter - BOOK_FULL) / 6;
    g->stage = ST_DROP;
}

// --- Közös -----------------------------------------------------------------------

void slot_begin(SlotGame *g, int machine, int mode, uint32_t seed)
{
    memset(g, 0, sizeof(*g));
    // Jól összekeverve: a gazda sorsolója egymás után adja a magokat, és különben az
    // egyik pörgetés jelei a következőben eltolva visszajönnének.
    seed = (seed ^ seed >> 16) * 0x85ebca6bu;
    seed = (seed ^ seed >> 13) * 0xc2b2ae35u;
    rng_init(&g->rng, seed ^ seed >> 16);
    g->machine = machine;
    g->mode = mode;
    g->size = 5;
    g->mult = 1;
    g->color = SYM_GEM;
    if (machine == SLOT_OLYMPUS && mode)
    {
        static const uint8_t spins[GODS] = { 8, 5, 4 }, start[GODS] = { 1, 2, 3 };
        g->spins = spins[(mode - 1) % GODS];
        g->mult = start[(mode - 1) % GODS];
    }
    else
        g->spins = !mode ? 1 : machine == SLOT_RATS ? 3 : mode;
}

static void drop(SlotGame *g)
{
    g->spins--;
    g->helped = g->wrath = g->used = g->steps = g->big_left = 0;
    fill(g);
    if (g->machine == SLOT_OLYMPUS)
    {
        g->meter = 0;
        g->mult = g->mode ? g->mult : 1;
    }
    else if (g->machine == SLOT_TOME)
        g->meter = 0;
    else
    {
        // A bónuszban a tábla, a szintek és a szorzó megmarad.
        g->color = SYM_GEM + rng_range(&g->rng, 0, 4);
        g->car = AT(rng_range(&g->rng, 1, g->size - 2), rng_range(&g->rng, 1, g->size - 2));
        g->cell[g->car] = SYM_CAR;
        g->meter = 2;
        g->boost = g->mode == 2 ? 4 : 0;
    }
    g->event = EV_DROP;
    g->stage = ST_LOOK;
}

bool slot_step(SlotGame *g)
{
    if (g->stage == ST_FALL)
    {
        // Az előző lépésben megjelöltek eltűnnek.
        for (int c = 0; c < SLOT_CELLS; c++)
            if (g->mark[c])
            {
                g->cell[c] = g->mark[c] == 2 && g->machine == SLOT_OLYMPUS ? SYM_WILD : 0;
                g->extra[c] = 0;
            }
        clean(g);
        if (g->big_left && g->event == EV_WIN && --g->big_left) // A nagy joker odébb sétál
            g->big = AT((COL(g->big) + 1) % (g->size - 1), ROW(g->big));
        fall(g, g->machine != SLOT_OLYMPUS);
        if (g->machine == SLOT_RATS)
            grow(g);
        g->event = EV_FALL;
        g->stage = ST_LOOK;
        return true;
    }
    clean(g);
    if (g->win >= slot_max(g->machine))
        g->stage = ST_DROP, g->spins = 0;
    if (g->stage == ST_LOOK)
    {
        g->event = EV_NONE;
        if (g->machine == SLOT_OLYMPUS)
            olympus_look(g);
        else if (g->machine == SLOT_RATS)
            rats_look(g);
        else
            tome_look(g);
        if (g->event)
            return true;
    }
    if (g->spins)
    {
        drop(g);
        return true;
    }
    if (g->machine == SLOT_RATS && !g->mode && g->keys >= 2)
        g->bonus = g->keys > 2 ? 2 : 1;
    g->event = EV_DONE;
    return false;
}

uint32_t slot_run(int machine, int mode, uint32_t seed, int *bonus)
{
    static SlotGame g;
    slot_begin(&g, machine, mode, seed);
    while (slot_step(&g)) {}
    *bonus = g.bonus;
    return g.win;
}
