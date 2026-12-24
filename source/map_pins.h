// A kerek térkép jelei: pontok, ikonok, a nyíl. Az alsó képernyő sprite-jai, a
// felület rajza alatt, ezért a korong széle magától levágja őket. Minden kép
// egyszer rajzolódik meg, utána csak a helye változik: képkockánként szinte ingyen van.

#ifndef MAP_PINS_H
#define MAP_PINS_H

#include <stdint.h>

#include "marks.h"

typedef enum { PIN_ICON, PIN_DOT = MARK_ICONS, PIN_SPOT, PIN_STEP, PIN_LOCK, PIN_NODE, PIN_NORTH, PIN_SHAPES } PinShape; // Az ikonok MARK_ értékek

void map_pins_init(void);
// Egy képhez: begin, a jelek alulról felfelé, a végén show. A dx, dy a korong közepétől.
void map_pins_begin(void);
void map_pin(int shape, int color, int dx, int dy);
void map_pins_show(int16_t arrow); // arrow: amerre a kobold néz a térképen
void map_pins_commit(void);        // Képváltáskor. Ha azóta nem volt show, eltünteti

#endif
