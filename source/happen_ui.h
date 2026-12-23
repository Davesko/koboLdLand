// Az élő világ eseményei a játékos gépén: kiírás, a kereskedő pultja, rajz.

#ifndef HAPPEN_UI_H
#define HAPPEN_UI_H

#include "hero.h"
#include "net_party.h"

void happen_update(const HostPacket *view);
const char *happen_hint(const Hero *hero, const HostPacket *view); // Vagy NULL
bool happen_offer(const Hero *hero, const HostPacket *view);       // A kereskedő mellett állok
void happen_open(void);
void happen_draw(const HostPacket *view, const Hero *hero, int frame);

#endif
