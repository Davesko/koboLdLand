// Teendők: minden küldetésemnél hol a következő dolga, és milyen messze van. Ebből
// rendezi sorba a Napló, ebből rajzol a térkép, és ez választ, ha a követett elfogyott.

#ifndef AGENDA_H
#define AGENDA_H

#include <stdbool.h>
#include <stdint.h>

#include "journal.h"

enum { AGENDA_HERE = 0, AGENDA_ANYWHERE = -1 };

typedef struct
{
    int16_t x, z; // Mező a szabad ég alatt: ha bent van a dolga, a kapuja
    int16_t far;  // Mező légvonalban. AGENDA_ANYWHERE: bárhol megy, vagy most nincs helye
} Agenda;

const Agenda *agenda_at(int slot);
int agenda_order(int8_t out[LOG_ROOM]); // A Napló helyei: leadható, aztán közelség szerint. A darabszám
int agenda_first(void);                 // Amit érdemes követni, vagy 0
int agenda_ready(void);                 // Ennyi leadható
void agenda_tick(int tracked);          // Képkockánként: frissít, és szól, ha egy leadható a közelben van

#endif
