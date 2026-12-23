// Guide: melyik vidéken és csarnokban mi él, mit ejt, és mekkora eséllyel.
// Ugyanabból a táblázatból ír, amiből a gazda sorsol (drop_table.h). A másik lapja a Szörnykönyv.

#ifndef GUIDE_H
#define GUIDE_H

#include "hero.h"

void guide_open(const Hero *hero); // Ott nyílik ki, ahol a játékos áll
bool guide_shown(void);
bool guide_close(void);
void guide_touch(int x, int y);
void guide_key(const Input *input);
void guide_draw(const Hero *hero);

#endif
