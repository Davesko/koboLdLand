// A mesterségek a világban: lelőhelyek, műhelyek, lerakott szerkezetek, a mester
// jelvénye és szerszáma a koboldon, és a gyűjtés szűkülő gyűrűje.

#ifndef CRAFT_DRAW_H
#define CRAFT_DRAW_H

#include "craft_net.h"
#include "hero.h"

void craft_draw_world(int32_t x, int32_t z, const CraftView *view, int frame);
void craft_draw_worker(const Hero *hero, int craft, int work, int frame); // craft: PlayerPacket.craft
void craft_draw_trip(const Hero *hero, int frame); // Mellékhatás csíkja
void craft_draw_corpses(int32_t x, int32_t z, const Corpse corpses[CORPSE_MAX], int frame);
void craft_draw_gather(int frame);

#endif
