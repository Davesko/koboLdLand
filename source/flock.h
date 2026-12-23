// A saját csordám: a szelídített társak listája, fejlődésük és a választásuk.

#ifndef FLOCK_H
#define FLOCK_H

#include "hero.h"
#include "input.h"
#include "net_party.h"

extern Flock flock_mine;

const Beast *flock_active(void);        // Aki most velem van, vagy NULL
// Képkockánként: új társ, fejlődés. Ezután net_mate().
void flock_update(const Hero *hero, const HostPacket *view, int local);
bool flock_offer(const Hero *hero, const HostPacket *view); // Elfáradt ritka vad van elérhető közelben
bool flock_catch(void);                 // Az A gomb mellette
void flock_open(void);                  // A lista ablaka
// A Társ gomb: elrakja, aki kint van, vagy előveszi, aki legutóbb kint volt.
void flock_toggle(void);
bool flock_any(void);                   // Van legalább egy szelíd vagy bolti állatom
int flock_state(const HostPacket *view, int local); // A kint lévő élete, lásd pals.h. 0: nincs kint
int flock_level(const Hero *hero);      // A kint lévő szintje, a kiírt életéhez
const char *flock_hint(const Hero *hero, const HostPacket *view); // Kiírandó sor, vagy NULL

#endif
