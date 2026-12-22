// Táska az alsó képernyőn: a kobold a viselt tárgyakkal, a hátizsák és a
// kijelölt tárgy adatai.

#ifndef BAG_H
#define BAG_H

#include "hero.h"

typedef enum
{
    BAG_NONE,
    BAG_LOOK,  // A koboldra bökött: más kinézet
    BAG_CLASS, // A kaszt nevére bökött
} BagAction;

void bag_open(void);
// A tárgyakat maga rendezi, csak a kinézet és a kaszt cseréjét kéri a hívótól.
BagAction bag_touch(Hero *hero, int x, int y);
void bag_draw(const Hero *hero); // A fülek feletti rész, csak ha változott valami
void bag_changed(void);

#endif
