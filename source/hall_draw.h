// A csarnokok feladatainak és a főellenségek készülő csapásainak rajza.

#ifndef HALL_DRAW_H
#define HALL_DRAW_H

#include "net_party.h"

void hall_draw(const HostPacket *view, int frame);
void hall_boss_draw(const ArenaMob *boss, bool shield, bool target, int32_t face_x, int32_t face_z,
                    int16_t camera_yaw, int frame);

#endif
