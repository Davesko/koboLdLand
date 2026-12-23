#include "casino_ui.h"

#include <nds.h>
#include <stdio.h>
#include <time.h>

#include "blackjack.h"
#include "casino_felt.h"
#include "choice.h"
#include "menu_style.h"
#include "names.h"
#include "panel.h"
#include "poker.h"
#include "roulette.h"
#include "sfx.h"

#define BUTTON_Y 131
#define BID_TOP  60000 // Egy parancsban ennyi garas vagy zseton mehet

uint16_t casino_day;

enum { WIN_NONE, WIN_CASH, WIN_TABLE, WIN_BLINDS, WIN_LOBBY, WIN_SLOT };
static int window, table, me; // table: TABLE_, WIN_LOBBY alatt a gép, SLOT_
static const int seat_colors[PUNTERS] = { GOLD, MINT, BLUE, PLUM };

static const CasinoView *view(void) { return &net_party()->casino; }

// --- Parancsok -----------------------------------------------------------------
// Gyors koppintásoknál a gazda igazolásáig sorban állnak.

#define QUEUE 16
static Bid queue[QUEUE];
static int waiting;

static void bid(int op, int a, int b, int sum)
{
    Bid *last = waiting ? &queue[waiting - 1] : NULL;
    if (last && op == BID_PLACE && last->op == op && last->a == a)
        sum += bid_sum(last);
    else if (waiting == QUEUE)
        return;
    else
        last = &queue[waiting++];
    *last = (Bid){ 0, op, a, b, sum, sum >> 8 };
}

static void send_next(void)
{
    if (!waiting || !net_bid(queue[0].op, queue[0].a, queue[0].b, bid_sum(&queue[0])))
        return;
    for (int i = 1; i < waiting; i++)
        queue[i - 1] = queue[i];
    waiting--;
}

static bool settled(void) { return !waiting && !net_bid_busy(); }

// --- A nézett gép ----------------------------------------------------------------

static SlotGame play;
static int step_time, step_length, owner = -1;
static uint8_t seen_count, seen_machine, seen_pending;
static bool running, fast, bought;
static uint32_t final_win; // A mostani kör teljes nyereménye: addig nem látszik, míg le nem játszódott

static int my_share(void)
{
    const SlotView *mine = &view()->slots[me];
    if (owner < 0)
        return 0;
    return owner == me ? mine->stake : bought ? 0 : mine->ride;
}

static uint32_t payout(int stake, uint32_t win) { return ((uint64_t)stake * win + 5) / 10; }

uint32_t casino_slot_win(void) { return payout(my_share(), play.win); }

static int length_of(const SlotGame *g)
{
    static const uint8_t frames[] = { 1, 30, 38, 18, 52, 13, 70, 1 }; // EV_ szerint
    return frames[g->event];
}

static void slot_watch(const CasinoView *c)
{
    const SlotView *mine = &c->slots[me];
    int now = window != WIN_SLOT ? -1 : mine->machine ? me : mine->watch ? mine->watch - 1 : -1;
    if (now < 0 || !c->slots[now].machine)
    {
        owner = -1;
        running = false;
        return;
    }
    const SlotView *s = &c->slots[now];
    int bonus;
    if (now != owner || s->machine != seen_machine)
    {
        // Most jöttem: az utolsó kör végét látom, vagy egy vadonatúj táblát.
        slot_begin(&play, s->machine - 1, s->mode, s->seed);
        slot_step(&play);
        while (s->count && slot_step(&play)) {}
        final_win = play.win;
        running = bought = false;
        step_time = step_length = 1;
    }
    else if (s->count != seen_count)
    {
        if (!s->mode)
            bought = false;
        final_win = slot_run(s->machine - 1, s->mode, s->seed, &bonus);
        slot_begin(&play, s->machine - 1, s->mode, s->seed);
        slot_step(&play);
        running = true;
        step_time = 0;
        step_length = length_of(&play);
    }
    else if (s->pending && !seen_pending)
        bought = true; // Pörgetés nélkül lett bónusza: megvette
    owner = now;
    seen_machine = s->machine;
    seen_count = s->count;
    seen_pending = s->pending;
    if (!running)
        return;
    step_time += fast ? 4 : 1;
    if (step_time < step_length)
        return;
    step_time = 0;
    if (!slot_step(&play))
    {
        running = false;
        step_time = step_length = 1;
        if (my_share())
            sfx_play(play.win >= 1000 ? SFX_BLESS : play.win ? SFX_READY : SFX_DODGE, 0);
        panel_changed();
        return;
    }
    step_length = length_of(&play);
    if (play.event == EV_WIN)
        sfx_play(SFX_HIT, 0);
    else if (play.event == EV_POWER)
        sfx_play(play.machine == SLOT_OLYMPUS && play.power == GOD_STORM ? SFX_ZAP : SFX_CAST, 0);
    else if (play.event == EV_CLEAR)
        sfx_play(SFX_BLESS, 0);
}

const SlotGame *casino_slot(int *t, int *frames, int *who)
{
    *t = step_time < step_length ? step_time : step_length;
    *frames = step_length;
    *who = owner;
    return owner < 0 ? NULL : &play;
}

// A gazda már kifizette, de a pörgetés még megy: a különbség csak a végén látszik.
static uint32_t chips(void)
{
    uint32_t have = view()->chips[me], held = 0;
    if (running)
        held = payout(my_share(), final_win) - payout(my_share(), play.win);
    return have > held ? have - held : 0;
}

// --- Nyitás, zárás ----------------------------------------------------------------

static int age;

int casino_age(void) { return age; }
bool casino_shown(void) { return window != WIN_NONE; }

int casino_stage(void)
{
    if (window == WIN_TABLE)
        return STAGE_WHEEL + table;
    return window == WIN_SLOT && owner >= 0 ? STAGE_SLOT : STAGE_NONE;
}

bool casino_close(void)
{
    const SlotView *mine = &view()->slots[me];
    if (window == WIN_NONE)
        return false;
    if (window == WIN_TABLE)
        bid(BID_STAND, table, 0, 0);
    if (window == WIN_SLOT)
        bid(mine->machine ? BID_SLOT : BID_WATCH, mine->machine ? 255 : 0, 0, 0);
    window = WIN_NONE;
    owner = -1;
    running = false;
    return true;
}

static int spot_of(const Hero *hero) { return casino_spot(hero->x >> 12, hero->z >> 12); }
bool casino_offer(const Hero *hero) { return spot_of(hero) >= 0; }

const char *casino_hint(const Hero *hero)
{
    static const char *const tables[] = { "A: rulett", "A: blackjack", "A: póker" };
    static char text[40];
    int spot = spot_of(hero);
    if (spot < 0)
        return NULL;
    if (spot == SPOT_CASH)
        return "A: zsetonpénztár";
    if (spot < SPOT_SLOT)
        return tables[spot];
    snprintf(text, sizeof(text), "A: %s", slot_name(spot - SPOT_SLOT));
    return text;
}

static void sit(int which, int blind)
{
    table = which;
    window = WIN_TABLE;
    age = 0;
    bid(BID_SIT, which, blind, 0);
}

static void take_slot(int machine)
{
    window = WIN_SLOT;
    bid(BID_SLOT, machine, 0, 0);
}

void casino_open(const Hero *hero)
{
    const CasinoView *c = view();
    int spot = spot_of(hero);
    if (spot < 0)
        return;
    choice_close();
    if (spot == SPOT_CASH)
        window = WIN_CASH;
    else if (spot == TABLE_POKER && !(c->seats[TABLE_POKER] & ~(1 << me)))
        window = WIN_BLINDS;
    else if (spot < TABLES)
        sit(spot, 0);
    else
    {
        bool others = false;
        for (int i = 0; i < PUNTERS; i++)
            others |= i != me && c->slots[i].machine;
        table = spot - SPOT_SLOT;
        if (others)
            window = WIN_LOBBY;
        else
            take_slot(table);
    }
    panel_changed();
}

static int phase_of(const CasinoView *c, int which)
{
    return which == TABLE_ROULETTE ? c->roulette.phase : which == TABLE_BLACKJACK ? c->blackjack.phase : c->poker.phase;
}

static uint8_t last_spot[ROULETTE_SPOTS];
static uint16_t last_sum[ROULETTE_SPOTS]; // Az előző kör tétjei, újra letehetők
static int raise_to;

static int my_bets(void)
{
    int sum = 0;
    for (int k = 0; k < ROULETTE_SPOTS; k++)
        sum += view()->roulette.sum[me][k];
    return sum;
}

static void news(const CasinoView *c, int phase)
{
    static char text[64];
    if (table == TABLE_ROULETTE && phase == RT_SPIN && my_bets())
        for (int k = 0; k < ROULETTE_SPOTS; k++)
            last_spot[k] = c->roulette.spot[me][k], last_sum[k] = c->roulette.sum[me][k];
    if (table == TABLE_ROULETTE && phase == RT_PAY && my_bets())
    {
        int back = roulette_back(&c->roulette, me);
        sfx_play(back ? SFX_BLESS : SFX_HURT, 0);
        if (back)
        {
            snprintf(text, sizeof(text), "%d zsetont kaptál vissza!", back * CHIP);
            panel_notice(text);
        }
    }
    if (table == TABLE_BLACKJACK && phase == BJ_PAY && c->blackjack.seats[me].bet[0])
        sfx_play(c->blackjack.seats[me].back ? SFX_BLESS : SFX_HURT, 0);
    if (table == TABLE_POKER && phase == PK_SHOW && c->poker.state[me] >= SEAT_LIVE)
        sfx_play(c->poker.winners >> me & 1 ? SFX_BLESS : SFX_HURT, 0);
}

void casino_update(const HostPacket *v, int local)
{
    static int seen_phase, seen_turn;
    const CasinoView *c = &v->casino;
    me = local;
    send_next();
    slot_watch(c);
    fast = false;
    if (window == WIN_NONE)
        return;
    const SlotView *mine = &c->slots[me];
    if (settled() && ((window == WIN_TABLE && !casino_seated(c, table, me)) || (window == WIN_SLOT && !mine->machine && !mine->watch)))
    {
        window = WIN_NONE; // A gazda már nem tart itt: kimentem, vagy elment, akit néztem
        panel_changed();
        return;
    }
    if (window != WIN_TABLE)
        return;
    int phase = phase_of(c, table) | table << 4;
    int turn = table == TABLE_POKER ? c->poker.turn : table == TABLE_BLACKJACK ? c->blackjack.turn : 0;
    age++;
    if (phase == seen_phase && turn == seen_turn)
        return;
    if (phase != seen_phase)
    {
        age = 0;
        news(c, phase & 15);
    }
    raise_to = 0;
    if ((table == TABLE_POKER && turn == me) || (table == TABLE_BLACKJACK && c->blackjack.phase == BJ_PLAY && turn / BJ_HANDS == me))
        sfx_play(SFX_READY, 0);
    seen_phase = phase;
    seen_turn = turn;
    panel_changed();
}

// --- Gombok -------------------------------------------------------------------------
// Minden érintőgomb egy billentyű is: ugyanoda futnak be.

enum { DO_LESS = 1 << 20, DO_MORE = 1 << 21, DO_POT = 1 << 22, DO_ALL = 1 << 23, DO_BOTS = 1 << 24, DO_PICK = 1 << 25 }; // DO_PICK + sorszám

typedef struct
{
    int x, y, w, h, color;
    uint32_t key;
    bool on;
    char text[32];
} Button;

#define BUTTONS 16
static Button buttons[BUTTONS];
static int button_count;

static void add(int x, int y, int w, uint32_t key, int color, bool on, const char *text)
{
    if (button_count == BUTTONS)
        return;
    Button *b = &buttons[button_count++];
    *b = (Button){ x, y, w, y == BUTTON_Y ? 23 : y == 112 ? 18 : 20, color, key, on, "" };
    snprintf(b->text, sizeof(b->text), "%s", text);
}

static void row(int x, int w, uint32_t key, int color, bool on, const char *text) { add(x, BUTTON_Y, w, key, color, on, text); }

static const uint16_t stakes[] = { 1, 2, 5, 10, 25, 50, 100, 250, 500 };
#define STAKES 9
static int stake_index = 2, ride_index = -1, cash_index = 1;
static bool sure; // A bónuszvételt másodszorra veszi komolyan
static const uint16_t coins[] = { 1, 5, 10, 50, 100, 500 }; // Az asztali zsetonok
#define COINS 6
static int coin = 1;
static const uint16_t amounts[] = { 10, 100, 1000, 0 }; // 0: mind

static int today(void) { return (uint16_t)(time(NULL) / (24 * 60 * 60)); }
static bool gift_due(void) { return casino_day != today() && casino_worth(view(), me) < FREE_UNDER; }

static int cash_sum(bool buy)
{
    uint32_t garas = net_party()->rewards[me].garas, have = buy ? garas : view()->chips[me];
    uint32_t room = buy ? CHIPS_MAX - view()->chips[me] : garas < GARAS_MAX ? GARAS_MAX - garas : 0;
    uint32_t sum = amounts[cash_index] ? amounts[cash_index] : have;
    sum = sum > have ? have : sum;
    sum = sum > room ? room : sum;
    return sum > BID_TOP ? BID_TOP : sum;
}

static int raise_low(const PokerView *p)
{
    int most = p->stack[me] + p->bet[me], low = poker_high(p) + p->raise;
    return low > most ? most : low;
}

static int raise_now(const PokerView *p)
{
    int most = p->stack[me] + p->bet[me], low = raise_low(p);
    return raise_to < low ? low : raise_to > most ? most : raise_to;
}

static void coin_row(void)
{
    char text[12];
    for (int i = 0; i < COINS; i++)
    {
        snprintf(text, sizeof(text), "%d", coins[i] * CHIP);
        add(8 + i * 40, 112, 39, DO_PICK + i, i == coin ? GOLD : SLATE, true, text);
    }
}

static void lay_out(void)
{
    const CasinoView *c = view();
    const SlotView *mine = &c->slots[me];
    char text[32];
    button_count = 0;
    row(5, window == WIN_TABLE && table == TABLE_BLACKJACK ? 38 : 54, KEY_B, SLATE, true, window == WIN_TABLE ? "B Fel" : "B Vissza");
    if (window == WIN_CASH)
    {
        for (int i = 0; i < 4; i++)
        {
            snprintf(text, sizeof(text), "%d", amounts[i]);
            add(8 + i * 60, 74, 59, DO_PICK + i, i == cash_index ? GOLD : SLATE, true, amounts[i] ? text : "Mind");
        }
        snprintf(text, sizeof(text), "Y  Napi %d ingyen zseton", FREE_CHIPS);
        add(8, 102, 239, KEY_Y, PLUM, gift_due() && settled(), text);
        row(61, 94, KEY_A, GOLD, cash_sum(true) > 0, "A Zsetont veszek");
        row(157, 94, KEY_X, BLUE, cash_sum(false) > 0, "X Beváltom");
    }
    else if (window == WIN_BLINDS)
    {
        static const uint32_t keys[POKER_BLINDS] = { KEY_A, KEY_X, KEY_Y };
        for (int i = 0; i < POKER_BLINDS; i++)
        {
            snprintf(text, sizeof(text), "%c  %d / %d", "AXY"[i], poker_blind(i) * CHIP / 2, poker_blind(i) * CHIP);
            add(12, 52 + i * 24, 100, keys[i], GOLD, c->chips[me] >= poker_entry(i) * (uint32_t)CHIP, text);
        }
    }
    else if (window == WIN_LOBBY)
    {
        char name[NAME_TEXT];
        for (int i = 0, at = 0; i < PUNTERS; i++)
            if (i != me && c->slots[i].machine)
            {
                name_text(net_party()->players[i].name, name);
                snprintf(text, sizeof(text), "%s gépe", name);
                add(12, 40 + at++ * 28, 110, DO_PICK + i, seat_colors[i], true, text);
            }
        row(61, 190, KEY_A, GOLD, true, "A  Saját gépet kérek");
    }
    else if (window == WIN_SLOT && !mine->machine)
    {
        snprintf(text, sizeof(text), "%d", ride_index < 0 ? 0 : stakes[ride_index] * CHIP);
        add(80, 104, 24, DO_LESS, SLATE, ride_index >= 0, "-");
        add(106, 104, 68, 0, NIGHT, true, ride_index < 0 ? "csak nézem" : text);
        add(176, 104, 24, DO_MORE, SLATE, ride_index < STAKES - 1, "+");
        row(61, 190, KEY_A, GOLD, owner >= 0, "A  Saját gépet kérek");
    }
    else if (window == WIN_SLOT)
    {
        int stake = stakes[stake_index];
        bool ready = settled() && !running;
        if (mine->pending && !running)
        {
            if (mine->machine - 1 == SLOT_OLYMPUS)
            {
                row(61, 62, KEY_A, GOLD, ready, "A Villám");
                row(125, 62, KEY_X, MINT, ready, "X Jokerek");
                row(189, 62, KEY_Y, PLUM, ready, "Y Csere");
            }
            else
                row(61, 190, KEY_A, GOLD, ready, "A  Indul a bónusz!");
            return;
        }
        add(36, 104, 24, DO_LESS, SLATE, stake_index > 0, "-");
        snprintf(text, sizeof(text), "%d", stake * CHIP);
        add(62, 104, 46, 0, NIGHT, true, text);
        add(110, 104, 24, DO_MORE, SLATE, stake_index < STAKES - 1, "+");
        snprintf(text, sizeof(text), sure ? "X Biztos? %d" : "X Bónusz: %d", stake * CHIP * SLOT_PRICE);
        add(138, 104, 112, KEY_X, sure ? ROSE : PLUM, ready && c->chips[me] >= (uint32_t)stake * CHIP * SLOT_PRICE, text);
        row(61, 190, KEY_A, GOLD, running || (ready && c->chips[me] >= (uint32_t)stake * CHIP), running ? "A  Gyorsabban" : "A  Pörgetek!");
    }
    else if (table == TABLE_ROULETTE)
    {
        bool open = c->roulette.phase == RT_BET, again = false, ready = c->roulette.ready >> me & 1;
        for (int k = 0; k < ROULETTE_SPOTS; k++)
            again |= last_sum[k] != 0;
        if (open)
            coin_row();
        row(61, 88, KEY_X, BLUE, open && (my_bets() || again), my_bets() || !again ? "X Visszaveszem" : "X Előző tét");
        row(151, 100, KEY_A, GOLD, open && my_bets() && !ready, ready ? "Kész" : "A Kész, foroghat");
    }
    else if (table == TABLE_BLACKJACK)
    {
        const BlackjackView *b = &c->blackjack;
        bool ready = b->ready >> me & 1;
        if (b->phase == BJ_BET)
        {
            coin_row();
            row(45, 92, KEY_X, BLUE, b->seats[me].bet[0], "X Visszaveszem");
            row(139, 112, KEY_A, GOLD, b->seats[me].bet[0] && !ready, ready ? "Kész" : "A Kész, oszthatsz");
        }
        else if (b->phase == BJ_INSURANCE)
        {
            row(45, 102, KEY_A, GOLD, blackjack_can(c, me, BJ_INSURE), "A Biztosítás");
            row(149, 102, KEY_X, BLUE, blackjack_can(c, me, BJ_DECLINE), "X Nem kell");
        }
        else
        {
            row(45, 48, KEY_A, GOLD, blackjack_can(c, me, BJ_HIT), "A Lapot");
            row(95, 48, KEY_X, BLUE, blackjack_can(c, me, BJ_STAND), "X Elég");
            row(145, 50, KEY_Y, MINT, blackjack_can(c, me, BJ_DOUBLE), "Y Dupla");
            row(197, 54, KEY_R, PLUM, blackjack_can(c, me, BJ_SPLIT), "R Szétvág");
        }
    }
    else
    {
        const PokerView *p = &c->poker;
        bool turn = p->turn == me && settled();
        int need = poker_high(p) - p->bet[me], most = p->stack[me] + p->bet[me];
        need = need > p->stack[me] ? p->stack[me] : need;
        bool more = turn && most > poker_high(p);
        add(8, 104, 24, DO_LESS, SLATE, more && raise_now(p) > raise_low(p), "-");
        snprintf(text, sizeof(text), "%d", raise_now(p) * CHIP);
        add(34, 104, 56, 0, NIGHT, true, text);
        add(92, 104, 24, DO_MORE, SLATE, more && raise_now(p) < most, "+");
        add(120, 104, 62, DO_POT, SLATE, more, "Kasszányi");
        add(184, 104, 62, DO_ALL, SLATE, more, "Mindent");
        add(170, 4, 78, DO_BOTS, SLATE, true, p->bots ? "Gépek: igen" : "Gépek: nem");
        row(61, 60, KEY_X, BLUE, turn, "X Dobom");
        snprintf(text, sizeof(text), "A Tartom %d", need * CHIP);
        row(123, 72, KEY_A, GOLD, turn, need > 0 ? text : "A Passz");
        row(197, 54, KEY_Y, ROSE, more, "Y Emelek");
    }
}

static void place(int spot, int sum)
{
    const RouletteView *r = &view()->roulette;
    int used = 0, have = view()->chips[me] / CHIP;
    bool there = false;
    for (int k = 0; k < ROULETTE_SPOTS; k++)
        if (r->sum[me][k])
            used++, there |= r->spot[me][k] == spot;
    if (!there && used == ROULETTE_SPOTS)
        panel_notice("Egyszerre 12 helyre tehetsz.");
    else if (!have)
        panel_notice("Elfogyott a zsetonod.");
    else
    {
        bid(BID_PLACE, spot, 0, sum > have ? have : sum);
        sfx_play(SFX_HIT, 0);
    }
}

static int touched = -1; // A rulettnél az utoljára megérintett hely

static void press_cash(uint32_t key, int pick)
{
    if (pick >= 0)
        cash_index = pick;
    else if (key == KEY_LEFT || key == KEY_RIGHT)
        cash_index = (cash_index + (key == KEY_RIGHT ? 1 : 3)) & 3;
    else if (key == KEY_A || key == KEY_X)
    {
        bid(key == KEY_A ? BID_BUY : BID_SELL, 0, 0, cash_sum(key == KEY_A));
        sfx_play(SFX_READY, 0);
    }
    else if (key == KEY_Y)
    {
        casino_day = today();
        bid(BID_GIFT, 0, 0, 0);
        sfx_play(SFX_BLESS, 0);
        panel_notice("A ház vendége vagy. Mára ennyi!");
    }
}

static void press_slot(uint32_t key, bool was_sure)
{
    const CasinoView *c = view();
    const SlotView *mine = &c->slots[me];
    bool less = key == DO_LESS || key == KEY_LEFT || key == KEY_L, more = key == DO_MORE || key == KEY_RIGHT || key == KEY_R;
    if (!mine->machine)
    {
        int old = ride_index;
        if (!mine->watch)
            return;
        ride_index += more && ride_index < STAKES - 1;
        ride_index -= less && ride_index >= 0;
        if (old != ride_index)
            bid(BID_WATCH, mine->watch, 0, ride_index < 0 ? 0 : stakes[ride_index]);
        if (key == KEY_A)
            take_slot(play.machine);
        return;
    }
    if (running || !settled())
        return;
    if (mine->pending)
    {
        if (key == KEY_A || key == KEY_X || key == KEY_Y)
            bid(BID_BONUS, key == KEY_A ? GOD_STORM : key == KEY_X ? GOD_BEER : GOD_BUTT, 0, 0);
        return;
    }
    stake_index += more && stake_index < STAKES - 1;
    stake_index -= less && stake_index > 0;
    if (key == KEY_A)
    {
        bid(BID_SPIN, 0, 0, stakes[stake_index]);
        sfx_play(SFX_SWING, 0);
    }
    if (key == KEY_X)
    {
        if (was_sure)
            bid(BID_BONUS_BUY, 0, 0, stakes[stake_index]);
        sure = !was_sure;
    }
}

static void press_roulette(uint32_t key)
{
    if (view()->roulette.phase != RT_BET)
        return;
    if (key == KEY_A)
        bid(BID_READY, TABLE_ROULETTE, 0, 0);
    else if (key == KEY_X && my_bets())
        bid(BID_CLEAR, 0, 0, 0);
    else if (key == KEY_X)
        for (int k = 0; k < ROULETTE_SPOTS; k++)
            if (last_sum[k])
                bid(BID_PLACE, last_spot[k], 0, last_sum[k]);
}

static void press_blackjack(uint32_t key, int pick)
{
    const CasinoView *c = view();
    const BlackjackSeat *s = &c->blackjack.seats[me];
    int phase = c->blackjack.phase, move = -1;
    if (phase == BJ_BET)
    {
        if (pick >= 0 && settled())
        {
            int sum = s->bet[0] + coins[pick], have = c->chips[me] / CHIP + s->bet[0];
            sum = sum > BET_MAX ? BET_MAX : sum;
            bid(BID_STAKE, 0, 0, sum > have ? have : sum);
            sfx_play(SFX_HIT, 0);
        }
        if (key == KEY_A)
            bid(BID_READY, TABLE_BLACKJACK, 0, 0);
        if (key == KEY_X)
            bid(BID_STAKE, 0, 0, 0);
        return;
    }
    if (phase == BJ_INSURANCE)
        move = key == KEY_A ? BJ_INSURE : key == KEY_X ? BJ_DECLINE : -1;
    else
        move = key == KEY_A ? BJ_HIT : key == KEY_X ? BJ_STAND : key == KEY_Y ? BJ_DOUBLE : key == KEY_R ? BJ_SPLIT : -1;
    if (move < 0 || !settled() || !blackjack_can(c, me, move))
        return;
    bid(BID_CARD, move, 0, 0);
    sfx_play(SFX_SWING, 0);
}

static void press_poker(uint32_t key)
{
    const PokerView *p = &view()->poker;
    if (key == DO_BOTS)
        bid(BID_BOTS, !p->bots, 0, 0);
    if (p->turn != me || !settled())
        return;
    int step = poker_blind(p->blind);
    if (key == DO_LESS || key == KEY_LEFT)
        raise_to = raise_now(p) - step;
    if (key == DO_MORE || key == KEY_RIGHT)
        raise_to = raise_now(p) + step;
    if (key == DO_POT)
        raise_to = poker_high(p) + poker_pot(p);
    if (key == DO_ALL)
        raise_to = p->stack[me] + p->bet[me];
    if (key != KEY_A && key != KEY_X && key != KEY_Y)
        return;
    bid(BID_POKER, key == KEY_A ? PK_CALL : key == KEY_X ? PK_FOLD : PK_RAISE, 0, key == KEY_Y ? raise_now(p) : 0);
    sfx_play(SFX_SWING, 0);
}

static void press(uint32_t key)
{
    int pick = key >= DO_PICK ? (int)(key - DO_PICK) : -1;
    bool was_sure = sure;
    lay_out();
    for (int i = 0; i < button_count; i++)
        if (buttons[i].key == key && !buttons[i].on)
            return;
    sure = false;
    panel_changed();
    if (key == KEY_B)
        casino_close();
    else if (window == WIN_CASH)
        press_cash(key, pick);
    else if (window == WIN_BLINDS)
    {
        if (key == KEY_A || key == KEY_X || key == KEY_Y)
            sit(TABLE_POKER, key == KEY_A ? 0 : key == KEY_X ? 1 : 2);
    }
    else if (window == WIN_LOBBY)
    {
        if (key == KEY_A)
            take_slot(table);
        else if (pick >= 0)
        {
            window = WIN_SLOT;
            ride_index = -1;
            bid(BID_WATCH, pick + 1, 0, 0);
        }
    }
    else if (window == WIN_SLOT)
        press_slot(key, was_sure);
    else if (window == WIN_TABLE)
    {
        if (pick >= 0)
            coin = pick;
        if (table == TABLE_ROULETTE)
        {
            if (key == KEY_L || key == KEY_R)
                coin = (coin + (key == KEY_R ? 1 : COINS - 1)) % COINS;
            press_roulette(key);
        }
        else if (table == TABLE_BLACKJACK)
            press_blackjack(key, pick);
        else
            press_poker(key);
    }
}

void casino_key(const Input *input)
{
    static const uint32_t keys[] = { KEY_B, KEY_A, KEY_X, KEY_Y, KEY_L, KEY_R, KEY_LEFT, KEY_RIGHT };
    fast = running && owner == me && input->held & KEY_A;
    for (int i = 0; i < 8; i++)
        if (input->pressed & keys[i])
        {
            press(keys[i]);
            return;
        }
}

void casino_touch(int x, int y)
{
    lay_out();
    for (int i = 0; i < button_count; i++)
    {
        const Button *b = &buttons[i];
        if (b->key && x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h)
        {
            press(b->key);
            return;
        }
    }
    if (window != WIN_TABLE || table != TABLE_ROULETTE || view()->roulette.phase != RT_BET)
        return;
    int spot = felt_at(x, y);
    if (spot < 0)
        return;
    touched = spot;
    place(spot, coins[coin]);
    panel_changed();
}

// --- Rajz ------------------------------------------------------------------------------

static void draw_buttons(void)
{
    lay_out();
    for (int i = 0; i < button_count; i++)
    {
        const Button *b = &buttons[i];
        int color = b->on ? b->color : SLATE;
        card(b->x, b->y, b->w, b->h, color);
        bool dark = color == SLATE || color == NIGHT;
        ui_text_center(b->x + b->w / 2, b->y + (b->h - 11) / 2, b->text, !b->on ? MUTE : dark ? PAPER : NIGHT, false);
    }
}

static void top_line(const char *title)
{
    char text[32];
    snprintf(text, sizeof(text), "%u zseton", (unsigned)chips());
    label(9, 8, GOLD, title);
    label(246 - ui_text_width(text), 8, PAPER, text);
}

static void disc(int x, int y, int color)
{
    static const uint8_t half[7] = { 1, 2, 3, 3, 3, 2, 1 };
    ui_fill(x - 2, y - 4, 5, 9, UI_INK);
    ui_fill(x - 4, y - 2, 9, 5, UI_INK);
    ui_fill(x - 3, y - 3, 7, 7, UI_INK);
    for (int k = 0; k < 7; k++)
        ui_fill(x - half[k], y - 3 + k, half[k] * 2 + 1, 1, color);
    ui_fill(x - 1, y - 1, 3, 3, UI_WHITE);
}

static void felt_cell(int x, int y, int w, int h, int color, const char *text, bool lit)
{
    ui_fill(x, y, w - 1, h - 1, lit ? GOLD : color);
    ui_text_center(x + w / 2, y + (h - 12) / 2, text, lit ? NIGHT : UI_WHITE, false);
}

static int seconds(int left) { return (left * 8 + 59) / 60; }

static void draw_roulette(void)
{
    static const char *const even[] = { "1-18", "Páros", "Piros", "Fekete", "Ptlan", "19-36" };
    static const char *const dozens[] = { "1-12", "13-24", "25-36" };
    const RouletteView *r = &view()->roulette;
    char text[64];
    bool paid = r->phase == RT_PAY;
    int won = r->result;
    if (r->phase == RT_BET && my_bets() && r->left)
        snprintf(text, sizeof(text), "Rulett, még %d mp", seconds(r->left));
    else if (r->phase == RT_BET)
        snprintf(text, sizeof(text), "Tedd meg a tétet!");
    else if (paid)
        snprintf(text, sizeof(text), "%d, %s!", won, !won ? "zöld" : roulette_red(won) ? "piros" : "fekete");
    else
        snprintf(text, sizeof(text), "Nincs több tét!");
    top_line(text);
    ui_fill(FELT_X - 18, FELT_Y - 2, 252, FELT_END - FELT_Y + 2, UI_INK);
    ui_fill(FELT_X - 17, FELT_Y - 1, 250, FELT_END - FELT_Y, DEEP);
    felt_cell(FELT_X - 16, FELT_Y, 16, 3 * FELT_H, UI_SMOKE_DARK, "0", paid && !won);
    for (int n = 1; n < 37; n++)
    {
        snprintf(text, sizeof(text), "%d", n);
        felt_cell(FELT_X + (n - 1) / 3 * FELT_W, FELT_Y + (2 - (n - 1) % 3) * FELT_H, FELT_W, FELT_H,
                  roulette_red(n) ? UI_LIFE_DARK : NIGHT, text, paid && won == n);
    }
    for (int k = 0; k < 3; k++)
    {
        felt_cell(FELT_X + 12 * FELT_W, FELT_Y + (2 - k) * FELT_H, 27, FELT_H, SLATE, "2:1", paid && roulette_covers(SPOT_COLUMN + k, won));
        felt_cell(FELT_X + k * 4 * FELT_W, FELT_DOZEN, 4 * FELT_W, FELT_EVEN - FELT_DOZEN, SLATE, dozens[k], paid && roulette_covers(SPOT_DOZEN + k, won));
    }
    for (int k = 0; k < 6; k++)
        felt_cell(FELT_X + k * 2 * FELT_W, FELT_EVEN, 2 * FELT_W, FELT_END - FELT_EVEN,
                  SPOT_LOW + k == SPOT_RED ? UI_LIFE_DARK : SPOT_LOW + k == SPOT_BLACK ? NIGHT : SLATE, even[k], paid && roulette_covers(SPOT_LOW + k, won));
    // Mindenki tétje a saját színében, egymás mellett. Az enyém van legfelül.
    for (int k = PUNTERS; k > 0; k--)
    {
        int i = (me + k) % PUNTERS;
        for (int j = 0; j < ROULETTE_SPOTS; j++)
        {
            int x, y;
            if (!r->sum[i][j])
                continue;
            felt_place(r->spot[i][j], &x, &y);
            disc(i == me ? x : x + (i & 1 ? 4 : -4), i == me ? y : y + (i & 2 ? 4 : -4), seat_colors[i]);
        }
    }
    draw_buttons();
    if (r->phase != RT_BET)
    {
        // A zsetonsor helyén az, amit eddig tettem, vagy amit kaptam.
        if (paid)
            snprintf(text, sizeof(text), "A tétem %d volt, visszajött %d.", my_bets() * CHIP, roulette_back(r, me) * CHIP);
        else
            snprintf(text, sizeof(text), "A tétem %d zseton.", my_bets() * CHIP);
        label(12, 117, paid && roulette_back(r, me) ? MINT : PAPER, text);
        return;
    }
    for (int j = 0; j < ROULETTE_SPOTS; j++)
        if (r->sum[me][j] && r->spot[me][j] == touched)
        {
            // Mit jelölt ki az utolsó koppintás: a számok közti vonalaknál fontos.
            snprintf(text, sizeof(text), "%s: %d tét, %dx", felt_name(touched), r->sum[me][j] * CHIP, roulette_odds(touched) + 1);
            wood(0, 20);
            label(9, 8, MINT, text);
            snprintf(text, sizeof(text), "%u", (unsigned)chips());
            label(246 - ui_text_width(text), 8, PAPER, text);
        }
}

// Nagy lap: bal felül az értéke, középen a színe.
static void big_card(int x, int y, int c)
{
    static const uint16_t suits[4][9] = {
        { 0x0c6, 0x1ef, 0x1ff, 0x1ff, 0x1ff, 0x0fe, 0x07c, 0x038, 0x010 }, { 0x038, 0x07c, 0x038, 0x1d7, 0x1ff, 0x1d7, 0x010, 0x010, 0x038 },
        { 0x010, 0x038, 0x07c, 0x0fe, 0x1ff, 0x0fe, 0x07c, 0x038, 0x010 }, { 0x010, 0x038, 0x07c, 0x0fe, 0x1ff, 0x1ff, 0x0d6, 0x010, 0x038 } };
    static const char *const ranks[] = { "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A" };
    ui_fill(x, y, 38, 54, UI_INK);
    ui_fill(x + 1, y + 1, 36, 52, UI_CREAM);
    if (c >= 52)
        return;
    int color = card_suit(c) & 1 ? UI_INK : UI_LIFE_DARK;
    ui_text(x + 4, y + 3, ranks[card_rank(c)], color, false);
    for (int v = 0; v < 9; v++)
        for (int u = 0; u < 9; u++)
            if (suits[card_suit(c)][v] >> (8 - u) & 1)
            {
                ui_fill(x + 10 + u * 2, y + 24 + v * 2, 2, 2, color);
                ui_fill(x + 25 + u, y + 5 + v, 1, 1, color);
            }
}

static void draw_blackjack(void)
{
    const BlackjackView *b = &view()->blackjack;
    const BlackjackSeat *s = &b->seats[me];
    bool mine = b->phase == BJ_PLAY && b->turn / BJ_HANDS == me;
    char text[64] = "";
    int hands = s->n[1] ? 2 : 1;
    top_line("Blackjack");
    card(5, 22, 246, b->phase == BJ_BET ? 88 : 106, DEEP);
    for (int h = 0; h < hands && s->n[h]; h++)
    {
        int room = hands == 2 ? 112 : 220, step = s->n[h] > 1 ? (room - 38) / (s->n[h] - 1) : 0, x = 13 + h * 118;
        step = step > 40 ? 40 : step;
        for (int k = 0; k < s->n[h]; k++)
            big_card(x + k * step, 28, s->card[h][k]);
        bool soft;
        int total = blackjack_total(s->card[h], s->n[h], &soft);
        snprintf(text, sizeof(text), "%d%s, tét: %d", total, s->state[h] == HAND_BUST ? " sok" : s->state[h] == HAND_NATURAL ? " Blackjack!" : soft ? " ásszal" : "",
                 s->bet[h] * CHIP);
        label(x, 90, s->state[h] == HAND_BUST ? ROSE : mine && b->turn % BJ_HANDS == h ? GOLD : PAPER, text);
    }
    if (b->phase == BJ_BET)
    {
        snprintf(text, sizeof(text), "A tétem: %d zseton", s->bet[0] * CHIP);
        label(14, 36, s->bet[0] ? GOLD : PAPER, text);
        if (s->bet[0])
            snprintf(text, sizeof(text), b->ready >> me & 1 ? "Várjuk a többieket, még %d mp" : "Osztás %d mp múlva", seconds(b->left));
        else
            snprintf(text, sizeof(text), "Bökj egy zsetonra, és beteszed!");
        label(14, 56, MINT, text);
        label(14, 86, MUTE, "A blackjack 3:2-t fizet, az osztó 17-nél megáll.");
        draw_buttons();
        return;
    }
    if (!s->bet[0])
        snprintf(text, sizeof(text), "Ebből kimaradtál, mindjárt új kör jön.");
    else if (b->phase == BJ_INSURANCE && s->insured)
        snprintf(text, sizeof(text), "Várjuk a többieket...");
    else if (b->phase == BJ_INSURANCE)
        snprintf(text, sizeof(text), "Ásza van! Biztosítás fél tétért? %d mp", seconds(b->left));
    else if (b->phase == BJ_PLAY)
        snprintf(text, sizeof(text), mine ? "Te jössz! %d mp" : "Más játszik, %d mp", seconds(b->left));
    else if (b->phase == BJ_DEALER)
        snprintf(text, sizeof(text), "Az osztó húz.");
    else if (s->back)
        snprintf(text, sizeof(text), "Visszajött %d zseton!", s->back * CHIP / 2);
    else
        snprintf(text, sizeof(text), "Most a ház nyert.");
    label(14, 110, mine ? GOLD : MINT, text);
    draw_buttons();
}

static void draw_poker(void)
{
    const PokerView *p = &view()->poker;
    char text[64];
    bool playing = p->state[me] >= SEAT_LIVE && p->phase >= PK_PREFLOP;
    label(9, 8, GOLD, "Póker");
    snprintf(text, sizeof(text), "Előttem: %d", p->stack[me] * CHIP);
    label(50, 8, PAPER, text);
    card(5, 25, 246, 77, DEEP);
    if (playing)
    {
        uint8_t cards[7] = { p->hole[me][0], p->hole[me][1] };
        int shown = 0;
        for (; shown < 5 && p->phase >= PK_FLOP && p->board[shown] != NO_CARD; shown++)
            cards[2 + shown] = p->board[shown];
        big_card(14, 36, cards[0]);
        big_card(56, 36, cards[1]);
        label(106, 34, MUTE, "Ez van a kezedben:");
        label(106, 48, GOLD, poker_name(shown >= 3 ? poker_score(cards, 2 + shown) >> 20 : card_rank(cards[0]) == card_rank(cards[1]) ? POKER_PAIR : POKER_HIGH));
        snprintf(text, sizeof(text), "Kassza: %d", poker_pot(p) * CHIP);
        label(106, 64, PAPER, text);
    }
    if (p->phase == PK_WAIT)
        snprintf(text, sizeof(text), "Mindjárt osztunk...");
    else if (p->phase == PK_SHOW && p->won[me])
        snprintf(text, sizeof(text), "Tiéd a kassza: %d!", p->won[me] * CHIP);
    else if (p->phase == PK_SHOW)
        snprintf(text, sizeof(text), "Ezt más vitte el.");
    else if (p->state[me] == SEAT_FOLDED)
        snprintf(text, sizeof(text), "Bedobtad.");
    else if (p->state[me] == SEAT_ALL_IN)
        snprintf(text, sizeof(text), "Mindened bent van!");
    else if (p->turn == me)
        snprintf(text, sizeof(text), "Te jössz! %d mp", seconds(p->left));
    else
        snprintf(text, sizeof(text), playing ? "Más gondolkodik..." : "A következő osztásban beszállsz.");
    label(playing ? 106 : 16, playing ? 82 : 60, p->turn == me ? GOLD : MINT, text);
    draw_buttons();
}

static const char *const rules[SLOTS][2] = {
    { "Három egyforma egy sorban nyer és eltűnik.", "Az üres tábla jól fizet, és bónusz jár érte." },
    { "A járgány a színével egyező bandát szedi fel.", "Két kulcs bónusz, három kulcs szuperbónusz." },
    { "Négy összeérő egyforma nyer, és tölti a könyvet.", "Hatvan töltésnél megnyílik a bónusz." },
};

static void draw_slot(void)
{
    const CasinoView *c = view();
    const SlotView *mine = &c->slots[me];
    char text[64] = "", name[NAME_TEXT];
    if (owner < 0)
    {
        top_line("Nyerőgép");
        draw_buttons();
        return;
    }
    const SlotView *s = &c->slots[owner];
    bool choosing = owner == me && mine->pending && !running;
    top_line(slot_name(play.machine));
    card(5, 22, 246, choosing ? 104 : 79, INK);
    label(14, 32, MUTE, running ? "Eddigi nyeremény:" : "Nyeremény:");
    snprintf(text, sizeof(text), "%u", (unsigned)casino_slot_win());
    label(116, 32, play.win ? GOLD : PAPER, text);
    text[0] = 0;
    if (owner != me)
    {
        name_text(net_party()->players[owner].name, name);
        snprintf(text, sizeof(text), "%s gépe, a tétje %d", name, s->stake * CHIP);
        label(14, 47, PAPER, text);
        label(14, 60, mine->ride ? MINT : MUTE, mine->ride ? "Vele játszol: ha nyer, te is nyersz." : "Beszállhatsz a saját téteddel.");
        label(14, 110, PAPER, "Beszállok:");
    }
    else
    {
        int at = 0;
        if (play.mode && running)
            snprintf(text, sizeof(text), "Bónusz, még %d pörgetés", play.spins);
        else if (choosing)
            snprintf(text, sizeof(text), mine->machine - 1 == SLOT_OLYMPUS ? "Bónusz! Melyik őskobold segítsen?" : "Bónuszt nyertél!");
        else
            for (int i = 0; i < PUNTERS; i++)
                if (c->slots[i].watch == me + 1)
                {
                    name_text(net_party()->players[i].name, name);
                    at += snprintf(text + at, sizeof(text) - at, "%s%.9s", at ? ", " : "Nézi: ", name);
                }
        label(14, 47, play.mode || choosing ? MINT : PAPER, text);
    }
    if (choosing && mine->machine - 1 == SLOT_OLYMPUS)
    {
        label(14, 66, GOLD, "A: Viharöreg, 8 pörgetés, villám");
        label(14, 82, MINT, "X: Sörös Triton, 5 pörgetés 2x, jokerek");
        label(14, 98, PLUM, "Y: Csikk Úr, 4 pörgetés 3x, átváltozás");
    }
    else
    {
        label(14, 74, MUTE, rules[play.machine][0]);
        label(14, 87, MUTE, rules[play.machine][1]);
        if (owner == me && !choosing)
            label(12, 110, PAPER, "Tét:");
    }
    draw_buttons();
}

static void draw_cash(void)
{
    char text[40];
    top_line("Zsetonpénztár");
    card(5, 22, 246, 105, DEEP);
    snprintf(text, sizeof(text), "Garas: %d", net_party()->rewards[me].garas);
    label(14, 32, PAPER, text);
    label(14, 45, MUTE, "Egy garas egy zseton, oda és vissza is.");
    label(14, 60, PAPER, "Mennyit váltsunk?");
    draw_buttons();
}

static void draw_blinds(void)
{
    char text[40];
    top_line("Póker, négy helyre");
    card(5, 22, 246, 106, DEEP);
    label(14, 34, PAPER, "Mekkora vakkal játsszunk?");
    for (int i = 0; i < POKER_BLINDS; i++)
    {
        snprintf(text, sizeof(text), "beülő: %d zseton", poker_entry(i) * CHIP);
        label(122, 57 + i * 24, MUTE, text);
    }
    draw_buttons();
}

static void draw_lobby(void)
{
    const CasinoView *c = view();
    char text[48];
    top_line(slot_name(table));
    card(5, 22, 246, 106, INK);
    for (int i = 0, at = 0; i < PUNTERS; i++)
        if (i != me && c->slots[i].machine)
        {
            snprintf(text, sizeof(text), "%s, tét: %d", slot_name(c->slots[i].machine - 1), c->slots[i].stake * CHIP);
            label(128, 46 + at++ * 28, PAPER, text);
        }
    draw_buttons();
}

void casino_draw(void)
{
    static void (*const tables[TABLES])(void) = { draw_roulette, draw_blackjack, draw_poker };
    wood(0, 156);
    if (window == WIN_CASH) draw_cash();
    if (window == WIN_BLINDS) draw_blinds();
    if (window == WIN_LOBBY) draw_lobby();
    if (window == WIN_SLOT) draw_slot();
    if (window == WIN_TABLE) tables[table]();
}
