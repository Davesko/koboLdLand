// A felső képernyő feliratos rétege a 3D kép előtt. Három sávja van, mindegyiket
// egy-egy modul rajzolja: a célpont táblája, a helynév és a zsákmány sora.

#ifndef OVERLAY_H
#define OVERLAY_H

#include <stdbool.h>

typedef enum { STRIP_TARGET, STRIP_PLACE, STRIP_LOOT, STRIPS } StripId;

// A 0. átlátszó. A ritkaságok sorban: OVER_RARITY + RARITY_
enum { OVER_CLEAR, OVER_INK, OVER_GOLD, OVER_PAPER, OVER_RED, OVER_GREEN, OVER_BLUE, OVER_PLUM, OVER_GREY, OVER_RARITY };

void overlay_init(void); // A gfx_init után
void overlay_show(bool on);
int overlay_height(StripId strip); // Képpont
void overlay_clear(StripId strip, int y, int h);
void overlay_fill(StripId strip, int x, int y, int w, int h, int color);
void overlay_text(StripId strip, int x, int y, int zoom, int color, const char *text); // Sötét peremmel
void overlay_flush(void); // Kiküldi, ami változott

#endif
