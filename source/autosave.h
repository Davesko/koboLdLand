// Az éppen játszott karakter: betöltés a mentésből, és automatikus mentés, ha
// valami új történt vele.

#ifndef AUTOSAVE_H
#define AUTOSAVE_H

#include "hero.h"
#include "save.h"

// A kiválasztott karakter állapota minden modulba. A net_character() is itt van.
void autosave_pick(int slot);
void autosave_begin(Hero *hero, int *x, int *z); // Játék indul: felszerelés és hely (mező)
void autosave_tick(const Hero *hero);  // Képkockánként
void autosave_now(const Hero *hero);   // Kilépéskor és a közös láda miatt
void autosave_draw(void);              // Kis ikon a felső kijelző sarkában

#endif
