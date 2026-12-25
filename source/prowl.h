// Merre vannak a küldetés szörnyei. Alapból a megadott hely melletti táborban, de amit
// kiirtottunk, az egy ideig üres: addig a következő, még lakott tábor a cél, hogy
// senki se ácsorogjon üres mezőn.

#ifndef PROWL_H
#define PROWL_H

#include <stdbool.h>

#include "journal.h"

#define PROWL_NEAR 260 // Előbb ekkora körben keres
#define PROWL_FAR 600  // Ha ott már mind üres, ekkorában: mire visszaérünk, a közeliek is megjönnek
#define PROWL_STRONG 60 // Szintenként ennyi mezővel számít messzebbnek, aki túl erős
#define PROWL_OVER 4   // Távolra csak ennyivel erősebbhez küld

void prowl_reset(void);
void prowl_tick(int players);     // Képkockánként egyszer. Ennyien játszunk
void prowl_cleared(int camp);     // Ennek a tábornak elesett az utolsó lakója
bool prowl_spot(const Quest *q, int *x, int *z); // Mező. Hamis: a megszokott hely az (quest_spot), az van beírva
int prowl_wait(const Quest *q); // Ha minden tábor üres: ennyi másodperc múlva jönnek a cél helyére. 0: van még kire vadászni

#endif
