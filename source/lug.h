// Elterült társ felkapása és arrébb vitele. Aki viszi, a WORK_LUG + hely
// jelzéssel mondja meg, kit. Az elterült saját gépe követi a cipelőjét, a
// gazda addig csak a felsegítést állítja meg. Letéve a felsegítés folytatódik.

#ifndef LUG_H
#define LUG_H

#include "net_party.h"

#define LUG_REACH 24 // Ennyin belül kapható fel, 1/16 mező
#define LUG_LEASH 64 // Ennél messzebbről már nem követi

bool lug_fallen(const HostPacket *v, int i);            // Elterült, és itt van
int lug_carrier(const HostPacket *v, int i);            // Aki viszi, vagy -1. Mindenkinek ugyanaz
int lug_reach(const HostPacket *v, int local);          // Akit most felkaphatnék, vagy -1

void lug_update(const HostPacket *v, int local, bool busy); // Képkockánként: elejti, ha már nem viheti
void lug_toggle(const HostPacket *v, int local);        // Felkapja vagy leteszi
int lug_work(void);                                     // WORK_LUG + hely, vagy WORK_NONE
const char *lug_hint(const HostPacket *v, int local);

#endif
