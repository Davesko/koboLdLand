// A csarnokok feladatainak és a főellenségek készülő csapásainak rajza.

#ifndef HALL_DRAW_H
#define HALL_DRAW_H

#include "net_party.h"

void hall_draw(const HostPacket *view, int frame);
// A csarnok urának teste a már beállított helyen, irányban.
void hall_boss_shape(const ArenaMob *boss, int frame);
int hall_boss_height(int kind); // 1/32 mezőben
void hall_shield_draw(const ArenaMob *boss, int32_t x, int32_t y, int32_t z);

#endif
