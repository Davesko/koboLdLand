// Az élő világ rajza: a legendás fegyverek nyomai és a főellenségek trükkjei.

#ifndef LIVE_DRAW_H
#define LIVE_DRAW_H

#include "hero.h"
#include "net_party.h"

void live_update(const HostPacket *view); // Képkockánként egyszer: a csomagok közt is pereg az óra
void live_draw(const HostPacket *view, const Hero heroes[], int frame);
// A csarnok közepére állított mátrixban, a hall_draw hívja.
void live_trick_draw(const HostPacket *view, int center_x, int center_z, int frame);

#endif
