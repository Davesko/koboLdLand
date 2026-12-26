// A dungeon a játékos gépén: beszólások, útmutatás, ládák és repedt falak kezelése.
// Ami történik, azt a gazda dönti el (delve.h), ez csak mutatja és kéri.

#ifndef DELVE_UI_H
#define DELVE_UI_H

#include <stdbool.h>

#include "hero.h"
#include "net_party.h"

void delve_ui_update(const Hero *hero, const HostPacket *view);
const char *delve_hint(const Hero *hero, const HostPacket *view);   // Láda vagy fal előtt, vagy NULL
bool delve_offer(const Hero *hero, const HostPacket *view);         // Az A most ezt nyitja
void delve_use(const Hero *hero, const HostPacket *view);
bool delve_fairy_near(const Hero *hero, const HostPacket *view);    // Az A most kivisz a dungeonből
const char *delve_ui_status(const HostPacket *view);                // Mi van hátra, vagy NULL
bool delve_wake(const HostPacket *view, int x, int z, int *to_x, int *to_z); // Hol ébred, aki itt elesett. Mező

#endif
