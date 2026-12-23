// A földre eső zsákmány. A gazda küldi a tárgyat, de a saját gépen a megölt
// ellenfél helyére esik, és oda kell menni érte.

#ifndef DROPS_H
#define DROPS_H

#include "hero.h"
#include "net_party.h"

void drops_init(void);
void drops_item(Hero *hero, const Item *item); // Új tárgy jött a gazdától
// Képkockánként a gazda csomagja után. magpie: a szarka messziről is összeszedi.
void drops_update(Hero *hero, const HostPacket *view, int local, bool magpie);
const char *drops_hint(void); // A közeli tárgy neve a szalagra, vagy NULL
void drops_draw(const Hero *hero, int frame);

#endif
