// A kísérők és a szelíd társak élete. A gazda számolja: ha a gazdáját ütik, neki
// is jut belőle, és akit megtámad, visszaharap. Ha elfogy, kidől, és pihenés után
// magától visszajön. Elrakva is gyógyul. Aki új, teljes élettel érkezik.

#ifndef PALS_H
#define PALS_H

#include <stdbool.h>
#include <stdint.h>

#define PAL_MEMORY 4  // Játékosonként ennyi állat állapotát jegyzi meg
#define PAL_REST   30 // Másodperc, amíg a kidőlt társ pihen
#define PAL_CALM   5  // Ennyi nyugodt másodperc után kezd gyógyulni
#define PAL_FULL   100

typedef struct
{
    uint16_t key;     // Kísérő azonosítója vagy faj + szín, 0: üres
    uint8_t hp, rest; // Százalék, és a pihenésből hátralévő másodperc
} Pal;

struct NetParty;

void pals_reset(struct NetParty *p, int i); // Új játékos jött a helyre
void pals_tick(struct NetParty *p);         // A pets_tick és a tame_tick előtt
bool pal_up(const struct NetParty *p, int i);            // Kint van, és bírja
void pal_bitten(struct NetParty *p, int i, int mob);     // Megütötte: visszakap

// Ami utazik (LiveView.pals): 0: nincs kint, 1-100: élete, fölötte: kidőlt.
int pal_rest(int state);             // Ennyi másodperc múlva áll fel, 0: talpon van
int pal_max(int level);              // A kiírt élete teljesen
int pal_life(int state, int level);  // A kiírt élete most

#endif
