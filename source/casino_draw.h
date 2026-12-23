// A kaszinó jelenetei a felső képernyőn: a rulettkerék, a kártyaasztalok az osztóval
// és a társakkal, és a három nyerőgép. A világ helyett látszanak, amíg játszol.

#ifndef CASINO_DRAW_H
#define CASINO_DRAW_H

#include "hero.h"
#include "net_party.h"

bool casino_draw_init(void); // A két textúra a B memóriabankba kerül
void casino_draw_stage(const Hero heroes[], const HostPacket *view, int local, int frame);

#endif
