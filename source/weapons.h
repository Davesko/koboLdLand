// A kézben tartott tárgyak modelljei. A markolat az origó, a fegyver hegye a +y,
// az éle a +z felé néz. A formájuk részleteit a gear.h adja.

#ifndef WEAPONS_H
#define WEAPONS_H

#include "grip.h"
#include "loot.h"

void weapon_draw(const Item *item, const Grip *grip, int frame);
// A bal kéz tárgya a kéz helyére tolt mátrixszal: pajzs vagy bármi más.
void weapon_offhand(const Item *item, int frame);

#endif
