// A boltok eladó oldala: minden látszik, ami a játékosnál van, és mindennek van ára.
// A: egy darab. X: az egész kupac. A két felső gomb a limlomot és a gyengébb
// felszerelést egyben adja el.

#ifndef SELL_PAGE_H
#define SELL_PAGE_H

#include "hero.h"
#include "input.h"

void sell_open(void);
bool sell_touch(Hero *hero, int x, int y); // Hamis: vissza a boltba
void sell_key(Hero *hero, const Input *input);
void sell_draw(const Hero *hero);

#endif
