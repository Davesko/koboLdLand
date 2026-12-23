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
const char *flock_hint(const Hero *hero, const HostPacket *view); // Kiírandó sor, vagy NULL

#endif
