// Gombok és érintőképernyő állapota, képkockánként egyszer beolvasva.

#ifndef INPUT_H
#define INPUT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    uint32_t held;    // Lenyomva tartott gombok (KEY_*)
    uint32_t pressed; // Ebben a képkockában lenyomott gombok (KEY_*)
    bool touching;
    int touch_x;      // Képpont, csak akkor érvényes, ha touching igaz
    int touch_y;
} Input;

void input_update(Input *input);

#endif
