// Vándorló kalandorok: állandó, névvel bíró koboldok, akik ugyanazt csinálják, amit mi.
// Táborokat ritkítanak, kidőlnek, tüzet raknak, gyűjtenek, továbbállnak. Hogy mikor, hol,
// ki és mit csinál, az véletlen. A gazda számolja, a ködön túl jelennek és tűnnek el.
//
// Nem szörnyek és nem játékosok: nem foglalnak helyet a mobs tömbben, és nem lehet őket
// megütni. Amit ők ölnek meg, azért senkinek nem jár semmi. Amihez a játékos is hozzáért,
// azt sosem ők fejezik be, és egy tábort sem ürítenek ki.

#ifndef ROVERS_H
#define ROVERS_H

#include <stdbool.h>
#include <stdint.h>

#include "rng.h"
#include "rover_ties.h"

#define ROVER_SLOTS 2 // Egyszerre ennyien vannak a közelben
#define ROVER_REACH 40 // 1/16 mező: ennyiről lehet beszélni velük

typedef enum { ROVE_NONE, ROVE_FIGHT, ROVE_WALK, ROVE_REST, ROVE_SMOKE, ROVE_GATHER, ROVE_DOWN, ROVE_FLEE, ROVE_ACTS } RoverAct;
typedef enum { DUEL_HIT, DUEL_HEAVY, DUEL_ROLL, DUEL_HURT } RoverDuel;
typedef enum { ROVERS_OFF, ROVERS_SOME, ROVERS_MANY } RoverPace;

typedef struct
{
    uint16_t x, y;
    uint8_t who;                // + 1, 0: üres
    uint8_t act : 4, foe : 4;   // foe: a mobs helye + 1
    uint8_t blow;               // Számláló a felső hat biten, alatta DUEL_
    uint8_t hp : 4, aided : 4;  // Tizenhatodban; bitek: mely játékosok harcoltak mellette
    uint8_t level, serial;      // serial: minden új felbukkanásnál más
} RoverView;
_Static_assert(sizeof(RoverView) == 10, "A LiveView szűk");

// Nem megy át a hálózaton.
typedef struct
{
    uint16_t goal_x, goal_y, home_x, home_y;
    uint16_t left, age, stay; // Másodperc: a mostani dolga; mióta van itt; meddig marad
    int16_t camp;             // Amelyik tábort nézte ki, vagy -1
    uint8_t hp;               // 0-100
    uint8_t swing, hurt;      // Képkocka a következő ütésig, illetve amíg őt ütik
    uint8_t kills, stuck, talk; // talk: ennyi másodpercig áll és figyel
    bool seen;                // Járt már a játékos látótávján belül
} RoverMind;

typedef struct
{
    Rng rng;
    uint8_t pace;     // ROVERS_, a gazda beállítása. 0: nincsenek
    uint8_t clock, serial;
    uint16_t wait;    // Másodperc a következőig
    uint8_t recent[4]; // + 1: akik nemrég jártak erre
    uint16_t past_x[4], past_y[4]; // Hol voltak a játékosok, ebből tudni, merre tartanak
    RoverMind mind[ROVER_SLOTS];
} RoverBrain;

struct NetParty;

void rovers_reset(struct NetParty *p);
void rovers_tick(struct NetParty *p); // A szörnyek sorra kerülése előtt
// Igaz, ha ez a nyugodt szörny épp egy kalandorral verekszik: oda tart, nem járőrözik.
bool rovers_spar(const struct NetParty *p, int mob, int *x, int *y);
// A ROVER művelet: arg: hely + ROVER_ * 4, arg2: a serial.
void rovers_act(struct NetParty *p, int player, int arg, int arg2);
enum { ROVER_HAIL, ROVER_LIFT, ROVER_SHOO }; // Megszólít, felsegít, elküldi

bool rovers_put(struct NetParty *p, int slot, int who, RoverAct act, int x, int y, int level); // A próbákhoz is

#endif
