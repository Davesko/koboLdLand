// Közelről látszó apróságok a világ tárgyain: ablakkeret, virágláda, vödör, árú a pulton.
// Messziről, a durvább alakon nincsenek rajta.

#ifndef TRIMS_H
#define TRIMS_H

#include "fx.h"
#include "gfx.h"
#include "world.h"

// A tárgy saját mátrixában, a teste után. roof: a tető színe.
void trims_draw(PropId prop, int seed, rgb roof);

#endif
