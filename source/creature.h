// Az ellenfelek rajza: falka, Bányarém, a talajra festett előjelek és a csille.

#ifndef CREATURE_H
#define CREATURE_H

#include "camera.h"
#include "net_party.h"

// index: a mobs tömb eleme, face_*: akire néz, target: be van célozva.
void creature_draw(const HostPacket *view, int index, int32_t face_x, int32_t face_z,
                   const Camera *camera, bool target, int frame);
void creature_ground(const BossView *boss, int frame); // Sín, csille és előjelek
// Szikrák és füst az eseményekhez. Az alsó kijelző szövege, vagy NULL.
const char *creature_events(const HostPacket *view, int local);

#endif
