// A nagy vadon növényei és sziklái: óriásfák, fenyők, bokrok, farönkök, vízesések.
// A world_draw hívja, már a tárgy helyére tolt mátrixszal.

#ifndef FLORA_H
#define FLORA_H

#include <nds.h>

#include "world.h"

// Hamis, ha a tárgyat nem ez a modul rajzolja. scenery: MOOD_, snowy: havon áll.
bool flora_draw(PropId prop, int seed, int scenery, bool snowy, int frame, bool simple);

// Az apró növény messziről egyetlen lap. Félszélesség, magasság, 1/32 mezőben, top: a teteje.
typedef struct
{
    uint8_t w, h, top, tile;
    bool glow;
    rgb color;
} Flat;
void flora_flat(PropId prop, int seed, int scenery, bool snowy, Flat *out);

#endif
