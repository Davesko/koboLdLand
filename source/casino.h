// A kaszinó közös része: zseton, asztalok, parancsok. A gazda számol mindent, a
// játékosok a PlayerPacket.bid parancsaival játszanak: egy parancs addig megy, amíg
// a gazda vissza nem igazolja (CasinoView.ack), ezért egy koppintás sem vész el.
// A rulett: roulette.c, a kártya: blackjack.c és poker.c, a nyerőgépek: slots.c.
//
// Az összegek egysége az asztalokon 10 zseton (CHIP), a zseton maga egész szám.

#ifndef CASINO_H
#define CASINO_H

#include <stdbool.h>
#include <stdint.h>

#define PUNTERS   4 // Ugyanannyi, mint NET_MAX_PLAYERS
#define CHIP      10
#define CHIPS_MAX 99999999u
#define FREE_CHIPS      200 // A napi ingyenzseton
#define FREE_UNDER 100 // Csak annak jár, akinek ennél kevesebbje van
#define BET_MAX   500 // Egy helyre, 10 zsetonban
#define NO_CARD   255 // Lefordított vagy hiányzó lap

// A PlayerPacket vége: a legutóbbi parancsom.
typedef struct
{
    uint8_t seq, op, a, b;
    uint8_t low, high; // Összeg, a végrehajtó parancs szerint
} Bid;
static inline int bid_sum(const Bid *b) { return b->low | b->high << 8; }

enum
{
    BID_NONE,
    BID_BUY,   // sum garasból zseton
    BID_SELL,  // sum zsetonból garas
    BID_GIFT,  // Napi zseton
    BID_SIT,   // a: TABLE_, b: pókernél a vakok sorszáma
    BID_STAND, // a: TABLE_
    BID_READY, // a: TABLE_. Kész a tétekkel
    BID_PLACE, // Rulett. a: a hely (roulette.h), sum: ennyivel több rajta
    BID_CLEAR, // Rulett: a tétjeim visszajönnek
    BID_STAKE, // Blackjack. sum: a tét, 0: visszaveszi
    BID_CARD,  // Blackjack. a: BJ_
    BID_POKER, // a: PK_, sum: PK_RAISE: ennyire emelek ebben a körben
    BID_BOTS,  // Póker. a: ülhet-e gép az üres helyekre
    BID_SLOT,  // Leülök. a: SLOT_
    BID_SPIN,  // sum: a tét
    BID_BONUS, // a: a választott bónusz. Csak ha van függőben
    BID_BONUS_BUY, // sum: a tét. Az ára slot_price()
    BID_WATCH, // a: kinek a gépét nézem, hely + 1. sum: mennyivel szállok be, 0: csak nézem
};
enum { TABLE_ROULETTE, TABLE_BLACKJACK, TABLE_POKER, TABLES };

// --- Rulett ---
#define ROULETTE_SPOTS 12 // Ennyi helyre tehet egy játékos
enum { RT_BET, RT_SPIN, RT_PAY };
typedef struct
{
    uint8_t phase;
    uint8_t left;     // A szakasz hátralévő ideje, 8 képkockánként
    uint8_t result;   // A kipörgetett szám. RT_SPIN alatt már ismert, a kerék ide érkezik
    uint8_t ready;    // Bitek
    uint8_t history[8]; // Elöl a legutóbbi, NO_CARD: még nem volt
    uint8_t spot[PUNTERS][ROULETTE_SPOTS];
    uint16_t sum[PUNTERS][ROULETTE_SPOTS]; // 0: üres
} RouletteView;

// --- Nyerőgépek ---
typedef struct
{
    uint32_t seed;    // Ebből minden gép ugyanazt a pörgetést játssza le
    uint16_t stake;   // 10 zsetonban
    uint16_t ride;    // Nézőként ennyivel szállok be a watch gépén. Ott pending alatt nem változik
    uint8_t machine;  // SLOT_ + 1, 0: nem ül gépnél
    uint8_t mode;     // slots.h: 0 az alapjáték, különben a bónusz
    uint8_t count;    // Minden pörgetésnél nő
    uint8_t watch;    // Kinek a gépét nézem, hely + 1
    uint8_t pending;  // Elnyert, de még el nem indított bónusz
    uint8_t spare[3];
} SlotView;

// --- Blackjack ---
#define BJ_CARDS 8
#define BJ_HANDS 2
enum { BJ_HIT, BJ_STAND, BJ_DOUBLE, BJ_SPLIT, BJ_INSURE, BJ_DECLINE }; // BID_CARD
enum { BJ_BET, BJ_INSURANCE, BJ_PLAY, BJ_DEALER, BJ_PAY };             // phase
enum { HAND_NONE, HAND_OPEN, HAND_STOOD, HAND_BUST, HAND_NATURAL };
typedef struct
{
    uint8_t card[BJ_HANDS][BJ_CARDS];
    uint16_t bet[BJ_HANDS];
    uint8_t n[BJ_HANDS], state[BJ_HANDS];
    uint8_t insured; // 1: kért, 2: nem kért
    uint8_t spare;
    uint16_t back;   // Ennyit kapott vissza összesen, 10 zseton felében (a 3:2 miatt)
} BlackjackSeat;
typedef struct
{
    uint8_t phase, left, ready;
    uint8_t turn; // Kinek melyik keze jön: hely * 2 + kéz, NO_CARD: senki
    uint8_t dealer[BJ_CARDS + 2], n, spare;
    BlackjackSeat seats[PUNTERS];
} BlackjackView;

// --- Póker ---
enum { PK_FOLD, PK_CALL, PK_RAISE };                                    // BID_POKER
enum { PK_WAIT, PK_PREFLOP, PK_FLOP, PK_TURN, PK_RIVER, PK_SHOW };      // phase
enum { SEAT_EMPTY, SEAT_SITTING, SEAT_LIVE, SEAT_FOLDED, SEAT_ALL_IN }; // state
enum { DID_NOTHING, DID_FOLD, DID_CHECK, DID_CALL, DID_RAISE, DID_BLIND, DID_ALL_IN }; // did
typedef struct
{
    uint8_t phase, left;
    uint8_t humans;  // Bitek: játékos ül ott, különben gép vagy senki
    uint8_t bots;    // Ülhetnek-e gépek az üres helyekre
    uint8_t blind;   // A vakok sorszáma
    uint8_t button, turn; // turn: NO_CARD, ha senki
    uint8_t winners; // Bitek, PK_SHOW alatt
    uint8_t board[5];
    uint8_t hole[PUNTERS][2]; // A felület csak a sajátot mutatja, terítésig
    uint8_t state[PUNTERS], did[PUNTERS];
    uint8_t rank[PUNTERS];    // POKER_, PK_SHOW alatt
    uint16_t stack[PUNTERS], bet[PUNTERS], total[PUNTERS]; // 10 zsetonban
    uint16_t won[PUNTERS];
    uint16_t raise; // A legkisebb emelés
} PokerView;

// Két csomagrészben utazik: a második a blackjacknél kezdődik, lásd wire.c. A két
// kaszinó asztalai közösek, a másikban ülőkkel is együtt játszanak.
typedef struct
{
    uint32_t chips[PUNTERS];
    uint8_t ack[PUNTERS];
    uint8_t seats[TABLES]; // Bitek: ki ül az asztalnál
    uint8_t spare;
    SlotView slots[PUNTERS];
    RouletteView roulette;
    BlackjackView blackjack;
    PokerView poker;
} CasinoView;

typedef struct
{
    uint16_t clock[TABLES];
    uint8_t shoe[312];
    uint16_t next;       // Blackjack: a következő lap a cipőben
    uint8_t hidden;      // Az osztó lefordított lapja
    uint8_t deck[52], dealt;
    uint8_t acted;       // Póker, bitek: ebben a körben már lépett
    uint8_t ghosts;      // Póker, bitek: menet közben felállt, a lapja bedobva
    uint16_t high;       // A kör legnagyobb tétje
    uint16_t rides[PUNTERS]; // Ennyivel szállt be
    uint8_t ride_on[PUNTERS]; // Kinek a gépén fut még a tétje, hely + 1
} CasinoBrain;

struct NetParty;
struct HostPacket;

bool casino_room(int room);
void casino_arrive(struct NetParty *p, int i, uint32_t chips, const Bid *bid);
void casino_leave(struct NetParty *p, int i); // Kiesett: a helyei megürülnek
void casino_tick(struct NetParty *p);
bool casino_inside(const struct HostPacket *v, int i);
// Minden zsetonja: ami az asztalon még visszavehető, az is. Ez megy a mentésbe.
uint32_t casino_worth(const CasinoView *view, int i);

// A játékok használják:
void casino_give(struct NetParty *p, int i, int64_t chips);
bool casino_take(struct NetParty *p, int i, uint32_t chips); // Hamis, ha nincs annyi
static inline bool casino_seated(const CasinoView *v, int table, int i) { return v->seats[table] >> i & 1; }

// Mi van a mező mellett: TABLE_, SPOT_SLOT + SLOT_, SPOT_CASH vagy -1.
enum { SPOT_SLOT = TABLES, SPOT_CASH = SPOT_SLOT + 3 };
int casino_spot(int x, int z);
int casino_cards(int x, int z);   // A kártyaasztal mezője melyik játéké: TABLE_
int casino_machine(int x, int z); // A félkarú rabló mezője melyik gép: SLOT_

// Kártya: 0-51, a szín a card / 13, az érték a card % 13 (0: kettes, 12: ász).
static inline int card_rank(int card) { return card % 13; }
static inline int card_suit(int card) { return card / 13; }

#endif
