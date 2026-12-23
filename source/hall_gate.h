// A dungeonok kapuja az alsó képernyőn: Történet vagy Csapat, mielőtt belépnénk.

#ifndef HALL_GATE_H
#define HALL_GATE_H

#include "input.h"
#include "regions.h"

void hall_gate_open(const Passage *gate);
bool hall_gate_shown(void);
bool hall_gate_close(void); // Igaz, ha nyitva volt
bool hall_gate_wish(void);  // A csapatos változatot választottam
// Igaz, ha most döntött: ekkor be lehet lépni. A B vagy a Mégse bezárja.
bool hall_gate_touch(int x, int y);
bool hall_gate_key(const Input *input);
void hall_gate_draw(void);

#endif
