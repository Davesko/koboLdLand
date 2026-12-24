// Merre vannak a küldetés szörnyei. Alapból a megadott hely melletti táborban, de amit
// kiirtottunk, az egy ideig üres: addig a következő, még lakott tábor a cél, hogy
// senki se ácsorogjon üres mezőn.

#ifndef PROWL_H
#define PROWL_H

#include <stdbool.h>

#include "journal.h"

void prowl_reset(void);
void prowl_tick(void);            // Képkockánként egyszer
void prowl_cleared(int camp);     // Ennek a tábornak elesett az utolsó lakója
bool prowl_spot(const Quest *q, int *x, int *z); // Mező. Hamis: a megszokott hely az (quest_spot), az van beírva

#endif
