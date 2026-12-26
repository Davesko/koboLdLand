// A mesterségek közös része, a gazda számolja: ki vitte el a lelőhelyet, mi esik
// az ellenfelekből, mit csinál az elhasznált készlet, és ki kinek ajándékoz.

#ifndef CRAFT_NET_H
#define CRAFT_NET_H

#include "corpses.h"
#include "net.h"
#include "nodes.h"
#include "stats.h"

#define HAULS 4
#define TAKEN_MAX 30 // Ennyi üres lelőhelyre emlékszik. Ha betelik, a legrégebbi terem újra.

typedef struct { uint8_t kind, n; } Haul; // Közös számozás, lásd craft.h. n = 0: más elvitte

typedef struct
{
    uint8_t hauls; // Számláló: az utolsó néhány kapott anyag a haul-ban, körbe
    uint8_t gadget, gadget_left;           // G_ azonosító, 0: nincs lerakva
    uint8_t brew, meal, trip, oil;         // G_ azonosítók
    uint8_t brew_left, meal_left, trip_left, oil_left; // 4 másodpercenként fogy
    uint8_t body; // MOB_ azonosító: átkutatható tetem, csak ő látja, 0: nincs
    Haul haul[HAULS];
    uint16_t gadget_x, gadget_y;
    uint16_t body_x, body_y;
    uint8_t body_level, body_left; // body_level: MOB_ELITE bittel, mint az ArenaMob
} CraftSeat;

typedef struct
{
    CraftSeat seats[NET_MAX_PLAYERS];
    uint16_t taken[TAKEN_MAX]; // Üres lelőhelyek: sorszám + 1, 0: szabad hely
} CraftView;

// Amikor nincs mit adni: a játékos gépe ezekből ír üzenetet.
// HAUL_KILL: nem holmi, az n a legyőzött szörny, a küldetésekhez és a Szörnykönyvhöz.
// HAUL_MAP: kincses térkép, az n a szintje, MAP_DONE bittel egy bejárt lap helyett.
// HAUL_EVENT: megnyert világesemény.
enum { HAUL_EVENT = 251, HAUL_MAP, HAUL_KILL, HAUL_NOTHING, HAUL_GONE };

#define HAUL_QUEUE 32 // Egy nagy varázslat egyszerre öt szörnyet is elvihet
typedef struct
{
    uint16_t node_rest[TAKEN_MAX]; // Másodperc az újratermésig, a taken sorrendjében
    uint32_t brew[NET_MAX_PLAYERS], meal[NET_MAX_PLAYERS], trip[NET_MAX_PLAYERS], oil[NET_MAX_PLAYERS]; // Képkocka
    uint16_t gadget[NET_MAX_PLAYERS];
    uint8_t strong[NET_MAX_PLAYERS]; // Bitek: 1 ital, 2 étel, 4 mellékhatásos. Erősítő adalék van benne
    uint16_t hidden[NET_MAX_PLAYERS]; // Semmiköpeny: eddig nem látják a szörnyek
    Haul queue[NET_MAX_PLAYERS][HAUL_QUEUE];
    uint8_t queue_wait[NET_MAX_PLAYERS];
    uint8_t clock;
    uint16_t body[NET_MAX_PLAYERS]; // Képkocka, amíg a tetem megmarad
} CraftHost;

#define CRAFT_UNIT   (4 * 60) // Egy lépés a _left mezőkben
#define NODE_REST    180
#define CHEST_REST   900
#define GIFT_MAX     31 // Ennyi darab egyszerre
#define ITEM_PRICE   10

// PlayerPacket.work: mit csinál éppen a kobold, a társak is látják.
// A felső négy bitje a teljes készlete, lásd sets.h.
enum { WORK_NONE, WORK_GATHER, WORK_CRAFT,
       WORK_SING, WORK_SING_BAD, // Lásd sing.h
       WORK_LUG, // + hely: elterült társat visz, lásd lug.h
       WORK_LUG_LAST = WORK_LUG + NET_MAX_PLAYERS - 1,
       WORK_DANCE, // Bulijel, lásd emote.h
       WORK_MASK = 15 };
_Static_assert(WORK_DANCE <= WORK_MASK, "A munka négy biten utazik");

struct NetParty;
struct NetReward;
bool craft_act(struct NetParty *party, int i); // Igaz, ha az ő művelete volt
void craft_tick(struct NetParty *party);
void craft_leave(struct NetParty *party, int i);
void craft_haul(struct NetParty *party, int i, int kind, int n); // Sorba teszi, amit kapott
void craft_boost(const CraftSeat *seat, int strong, Stats *stats);
static inline bool craft_node_taken(const CraftView *view, int node)
{
    for (int k = 0; k < TAKEN_MAX; k++)
        if (view->taken[k] == node + 1)
            return true;
    return false;
}
int craft_blast_radius(int good);

#endif
