// Világesemények: a nyílt világban néha történik valami a játékosok közelében.
// Egyszerre egy, a gazda számolja, és mindenki látja (CraftView.event).
//
//  Szekér: útonállók rabolják. Ha elűzték őket, el kell kísérni egy darabon.
//  Libák:  három hullám behajtó, akik nem mennek haza.
//  Óriás:  magányos, elit vándor.
//  Vakond: menekül a kincsével, amíg le nem jár az ideje.

#ifndef EVENTS_H
#define EVENTS_H

#include <stdbool.h>
#include <stdint.h>

#include "rng.h"

enum { HAPPEN_NONE, HAPPEN_CART, HAPPEN_GEESE, HAPPEN_GIANT, HAPPEN_MOLE, HAPPEN_COUNT };
enum { PHASE_FIGHT, PHASE_ESCORT, PHASE_WON, PHASE_LOST };

#define EVENT_NEAR    (24 * 16) // Ennyin belül vesz részt valaki
#define EVENT_ESCORT  (7 * 16)  // A szekér csak akkor indul, ha van mellette valaki
#define EVENT_WAVES   3
#define EVENT_SLOTS   3         // Ennyi ellenfele lehet egyszerre
#define EVENT_FIRST   150       // Másodperc az első eseményig
#define EVENT_OFF     0xffff

struct NetParty;

typedef struct
{
    Rng rng;            // Saját, hogy a harc véletlenjét ne zavarja
    uint16_t wait;      // Másodperc a következőig, EVENT_OFF: soha
    uint16_t left;      // Másodperc a mostani végéig
    uint8_t clock, last, alone, wave, step;
    uint16_t road, done; // A szekér útja és ami megvan belőle, 1/16 mezőben
    int8_t way_x, way_z;
    int16_t from_x, from_y;
    uint8_t slot[EVENT_SLOTS]; // Az ellenfelei a mobs tömbben
} EventHost;

void events_reset(struct NetParty *party);
bool events_holds(const struct NetParty *party, int mob); // A hely most az eseményé
bool events_start(struct NetParty *party, int kind, int guide); // Hamis, ha nincs hely
void events_tick(struct NetParty *party);

#endif
