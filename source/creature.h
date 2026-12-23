// Az ellenfelek rajza: falka, Bányarém, a talajra festett előjelek és a csille.

#ifndef CREATURE_H
#define CREATURE_H

#include <nds.h>

#include "camera.h"
#include "net_party.h"

void creature_update(const HostPacket *view); // Simított helyek, képkockánként egyszer
void creature_place(int index, int32_t *x, int32_t *z); // Ahol most látszik
void creature_spot(int index, int32_t *x, int32_t *z, int16_t *yaw);
void creature_wake(int index, int kind, int32_t x, int32_t z, int16_t yaw); // Innen indul, ha most ébred
// Alvó tábor lakója, messziről előre elkészített alakkal.
void creature_still(int kind, bool elite, int32_t x, int32_t z, int16_t yaw, int frame);
int32_t creature_height(int kind);
void creature_push_out(const HostPacket *view, int32_t *x, int32_t *z); // Az élő szörnyek sem légneműek
void creature_part(int x, int y, int z, int w, int h, int d, int top, unsigned short color); // Egy doboz, a rajta lévő hatás színével
// index: a mobs tömb eleme, target: be van célozva.
void creature_draw(const HostPacket *view, int index, const Camera *camera, bool target, int frame);
// A földön fekvő tetem. lift: ennyivel a talaj fölött.
void creature_corpse(int kind, bool elite, int32_t x, int32_t z, int32_t lift);
// Szelíd társ: a hue színével festve, size ezreléknyi nagyságban.
void creature_beast(int kind, rgb hue, int size, int32_t x, int32_t y, int32_t z, int16_t yaw, int frame);
void creature_ground(const BossView *boss, int frame); // Sín, csille és előjelek
// Szikrák és füst az eseményekhez. Az alsó kijelző szövege, vagy NULL.
const char *creature_events(const HostPacket *view, int local);

#endif
