// A nagy vadon növényei és sziklái: óriásfák, fenyők, bokrok, farönkök, vízesések.
// A world_draw hívja, már a tárgy helyére tolt mátrixszal.

#ifndef FLORA_H
#define FLORA_H

#include "world.h"

// Hamis, ha a tárgyat nem ez a modul rajzolja. scenery: MOOD_, snowy: havon áll.
bool flora_draw(PropId prop, int seed, int scenery, bool snowy, int frame, bool simple);

#endif
