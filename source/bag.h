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
// Miben jobb vagy rosszabb, mint ami ugyanazon a helyen most rajtunk van.
typedef enum { BAG_SAME, BAG_BETTER, BAG_WORSE, BAG_MIXED } BagVerdict;
int bag_versus(const Hero *hero, const Item *item, StatId stat); // Különbség a viselthez képest
BagVerdict bag_verdict(const Hero *hero, const Item *item);
void bag_draw(const Hero *hero); // A fülek feletti rész, csak ha változott valami
void bag_changed(void);
void bag_icon(const Item *item, int x, int y); // 24x24 képpont
void bag_icon_small(const Item *item, int x, int y); // 16x16

#endif
