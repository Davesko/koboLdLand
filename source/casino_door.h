// A kaszinó bejárata: a többi modul csak ezen át éri el a kaszinó képernyőit.
// Azok (casino_ui.twl.c, casino_draw.twl.c és a két textúra) a DSi többletmemóriájába
// kerülnek, mert a DS mód 3,5 MB-jába nem férnek be. DS módban ott semmi sincs, ezért
// a kaszinó zárva tart. A .twl a fájlnévben a BlocksDS jele erre.

#ifndef CASINO_DOOR_H
#define CASINO_DOOR_H

#include "hero.h"
#include "net_party.h"

extern uint16_t casino_day; // Melyik napon kaptam ingyenzsetont

void casino_init(void);
void casino_update(const HostPacket *view, int local); // Képkockánként
int casino_near(const Hero *hero); // SPOT_, vagy -1
bool casino_offer(const Hero *hero); // Asztal, gép vagy pénztár mellett állok
const char *casino_hint(const Hero *hero); // Vagy NULL
bool casino_shown(void);
bool casino_close(void);

// A felső képernyőnek: mit mutasson.
enum { STAGE_NONE, STAGE_WHEEL, STAGE_BLACKJACK, STAGE_POKER, STAGE_SLOT };
int casino_stage(void);

#endif
