// Zsákmánysor a felső képernyőn: ki vagy mi adta, és mi került a táskába.
// Mindig ott hívják, ahol a táska, a zseb vagy az erszény tényleg változik.

#ifndef FEED_H
#define FEED_H

#include "overlay.h"

void feed_init(void);
void feed_from(const char *source); // A következő sorok forrása: "Láda", egy szörny neve...
void feed_add(const char *text, int count, int color); // OVER_ szín. Ugyanabból még egy: összeadja
void feed_full(const char *text); // Ebből már nem fért el
void feed_update(void); // Képkockánként

#endif
