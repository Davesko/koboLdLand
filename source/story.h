// Mit nyitott már meg a történet: kapuk, tájak. A csapatból a legelőrébb járó
// játékos számít, így egy társ magával viheti a többieket.

#ifndef STORY_H
#define STORY_H

#include <stdbool.h>

#include "regions.h"

int story_stage(void);
bool story_open(const Passage *gate);
bool story_may_enter(int x, int z);
bool story_trial(void);      // Próba: minden nyitva, a hátasokhoz szint sem kell
void story_unlock_all(void); // Próbához: mindent kinyit, még egyszer visszazárja

#endif
