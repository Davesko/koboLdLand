// A közös láda Alsókortyban: a konzol minden karaktere ugyanazt látja.

#ifndef CHEST_H
#define CHEST_H

#include "hero.h"

bool chest_open(void); // Hamis, ha a mentése nem használható
void chest_touch(Hero *hero, int x, int y);
void chest_draw(const Hero *hero);
void chest_changed(void);

#endif
