// A dungeonök kisbossainak alakja: tizenkét saját test, a többi egy felnagyított faj
// koronával. A számaik: content/mobs.def, a menetük: delve.h.

#ifndef MINI_DRAW_H
#define MINI_DRAW_H

#include <stdbool.h>

bool mini_own(int kind);    // Saját alakja van
int mini_height(int kind);  // Az életcsíkja magassága
void mini_scale(int kind);
void mini_draw(int kind, bool warning, int frame); // A saját alak, vagy csak a korona

#endif
