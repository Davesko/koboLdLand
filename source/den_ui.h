// Az odú a játékos gépén: vendégség, berendezés, trófeák és a rajza. Lásd den.h.

#ifndef DEN_UI_H
#define DEN_UI_H

#include "den.h"
#include "hero.h"
#include "net_party.h"
#include "regions.h"

extern Den den_mine;

bool den_gate(const Passage *gate);     // Ez egy odú bejárata
void den_knock(const Passage *gate, void (*enter)(Hero *hero, const Passage *gate)); // Kihez megyünk?
void den_update(const Hero *hero, const HostPacket *view, int local); // Képkockánként
bool den_apart(const HostPacket *view, int other); // Másik odúban van, nem látjuk
bool den_offer(const Hero *hero);       // Saját bútorhely mellett állok
void den_open(const Hero *hero);
const char *den_hint(const Hero *hero); // Vagy NULL
void den_push_out(int32_t *x, int32_t *z);
void den_draw(const Hero heroes[], int local, int frame);

#endif
