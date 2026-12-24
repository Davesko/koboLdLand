// A célpont táblája a felső képernyőn: neve, szintje, élete, és ami rajta van.

#ifndef TARGET_H
#define TARGET_H

#include "hero.h"
#include "net_party.h"

void target_update(const Hero *hero, const HostPacket *view, int locked); // locked: a kijelölt szörny, vagy -1
bool target_shown(void); // Most az övé a felső sáv

#endif
