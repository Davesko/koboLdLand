// A maffiák bandái a nagy világban. Három család, mindegyiknek négy háromfős bandája
// járja a maga útját települések közt. Az útvonalat a tools/bake.c számolja ki. A gazda
// az összes bandát lépteti, de csak a játékosokhoz legközelebbi él szörnyként, kölcsönzött
// helyeken (camps_lend). Amíg nincs harag, senkit sem bántanak, és őket sem éri véletlen ütés.

#ifndef MAFIA_H
#define MAFIA_H

#include <stdbool.h>
#include <stdint.h>

#include "mafia_ties.h"
#include "net.h"

#define GANGS     12
#define GANG_SIZE 3

typedef struct { uint16_t x, z; } GangPoint; // Mező
typedef struct { uint16_t first, count, length; uint8_t family, spare; } GangRoute; // length: negyed mező

typedef enum { GANG_CALM, GANG_FIGHT, GANG_BEATEN } GangState;

typedef struct
{
    uint8_t gang;    // Az élő banda sorszáma + 1, 0: nincs
    uint8_t first;   // Az első helye a mobs tömbben
    uint8_t state;
    uint8_t foes;    // Akikkel verekszik, játékosonként egy bit
    uint8_t serial;  // Minden állapotváltásnál nő
    uint8_t show;    // Sorban egy banda...
    uint16_t at;     // ...és hogy hol jár az útján
    uint8_t ties[NET_MAX_PLAYERS]; // Amit a gazda a viszonyokról tud, ties_bits()
} MafiaView;

// Nem megy át a hálózaton.
typedef struct
{
    uint16_t done[GANGS]; // Negyed mező
    uint16_t back;        // Bitek: visszafelé jön
    uint16_t rest[GANGS]; // Másodperc a legyőzése után
    uint8_t clock, stuck, shot, over;
} MafiaBrain;

struct NetParty;

const GangRoute *mafia_route(int gang);
void mafia_spot(const GangRoute *route, int done, int *x, int *z); // Mező
int mafia_family(int kind);     // Melyik család embere ez a faj, -1: egyiké sem
void mafia_reset(struct NetParty *p, bool all); // all: új világ, különben csak hazaküldi az élőket
void mafia_tick(struct NetParty *p);
bool mafia_calm(const struct NetParty *p, int mob); // Az élő banda tagja, és nincs harag
void mafia_provoke(struct NetParty *p, int player); // Nekik esik, vagy megsérti őket
void mafia_ties(struct NetParty *p, int player, int bits, int what); // A TIES művelet

// Ugyanez a kapott képből: a játékos gépe is tudja, hogy ők most nem ellenfelek.
static inline bool mafia_peace(const MafiaView *v, int mob)
{
    return v->gang && v->state == GANG_CALM && mob >= v->first && mob < v->first + GANG_SIZE;
}

enum { TIES_KNOWN, TIES_INSULT }; // A TIES művelet arg2 értéke

#endif
