// Kocsmai játékok négy főre: kocka, ivóverseny, libafuttatás. A hely sorszáma a
// játékosé, akinek a helyére senki sem ül, ott egy törzsvendég játszik: mindig
// négyen vannak, a tétet mind a négyen beteszik, és a győztes viszi. A gazda számolja.

#ifndef TAVERN_H
#define TAVERN_H

#include <stdbool.h>
#include <stdint.h>

#define SEATS 4 // Ugyanannyi, mint NET_MAX_PLAYERS

typedef enum { GAME_NONE, GAME_DICE, GAME_DRINK, GAME_RACE, GAMES } TavernGame;
typedef enum { ROUND_JOIN, ROUND_PLAY, ROUND_SHOW } TavernPhase;

// A PlayerPacket.arg értéke a TAVERN műveletnél, az arg2 mellé
enum
{
    TABLE_OPEN,  // arg2: játék | tét sorszáma << 4
    TABLE_JOIN,  // arg2: a látott tét, 10 garasban
    TABLE_START, // Nem vár tovább
    TABLE_MOVE,  // Kocka: 1 dob, 0 megáll. Ivás: DRINK_. Liba: biztatás
    TABLE_LEAVE, // A tét bent marad
};
enum { DRINK_SPILL, DRINK_GOOD, DRINK_PERFECT };
enum { SEAT_IN, SEAT_STAND, SEAT_OUT };           // Kocka és ivás: seat.state
enum { GOOSE_RUN, GOOSE_FAST, GOOSE_PECK };       // Libafuttatás: seat.state

#define DICE_GOAL  21
#define DRUNK      100
#define TRACK      200 // A pálya hossza
#define CHEER_COST 30  // Ennyi erő egy biztatás

typedef struct
{
    uint8_t value; // Kocka: összeg. Ivás: részegség. Liba: hol tart
    uint8_t extra; // Kocka: az utolsó dobás. Ivás: az utolsó korty (DRINK_). Liba: erő
    uint8_t state;
    uint8_t done;  // Ebben a körben már lépett
} TavernSeat;

typedef struct
{
    uint8_t game, phase, room;
    uint8_t left;    // A kör hátralévő ideje, 4 képkockánként
    uint8_t round;
    uint8_t stake;   // 10 garasban
    uint8_t humans;  // Bitek: ezeken a helyeken játékos ül
    uint8_t winners; // Bitek, ROUND_SHOW alatt
    TavernSeat seats[SEATS];
} TavernView;

typedef struct
{
    uint16_t clock;
    uint8_t opener;
    uint16_t run[SEATS];   // Libák: tizenhatod mezőben
    uint16_t spell[SEATS]; // Libák: a futam vagy a csipegetés vége
} TavernBrain;

struct NetParty;

void tavern_act(struct NetParty *p, int i, int op, int value);
void tavern_tick(struct NetParty *p);
bool tavern_room(int room);      // Itt lehet játszani
bool tavern_table(int x, int z); // Játékasztal mellett áll
int tavern_stake(int index);     // Garas. 0: nincs ilyen
const char *tavern_name(int game);

#endif
