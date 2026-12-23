// A nagy világ új lakói: igazi állatok és képtelenségek. Csak az alakjuk; hogy hol
// élnek és mit szoktak: packs.c, a számaik: content/mobs.def.

#ifndef FAUNA_H
#define FAUNA_H

#include <stdbool.h>

bool fauna_kind(int kind);
int fauna_height(int kind); // Az életcsíkja magassága
void fauna_draw(int kind, bool warning, int frame);

#endif
