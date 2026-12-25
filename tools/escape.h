// Csapdák keresése a játék igazi mozgásával. Csak a make bake és a walk_test használja.

#ifndef ESCAPE_H
#define ESCAPE_H

#include "baked.h"

// Minden mezőről, ahova gyalog el lehet jutni (visited), megpróbál ugrás nélkül kijutni:
// útra, vagy messzire. Ahonnan nem megy, annak a környéke új gödör a pits végén (total van
// már benne). Visszaadja, hányat talált. easy: a két szomszéd mező közt
// biztosan szabad az út, azt nem kell végigfutni. A walk.c hívja.
int escape_find(Pit *pits, int total, bool (*visited)(int x, int z), bool (*easy)(int x, int z, int from_x, int from_z));

#endif
