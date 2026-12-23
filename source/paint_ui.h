// Festőasztal az alsó képernyőn: egy viselt tárgy kiterített oldalai, képpontonként.

#ifndef PAINT_UI_H
#define PAINT_UI_H

#include "camera.h"
#include "hero.h"

bool paint_ui_open(const Hero *hero);  // Hamis, ha nincs mit festeni
bool paint_ui_shown(void);
void paint_ui_update(Hero *hero, const Input *input);
// Bezárja. keep: a félbehagyott festést ráteszi a tárgyra.
void paint_ui_close(Hero *hero, bool keep);
void paint_ui_draw(const Hero *hero);
const uint8_t *paint_ui_art(int place); // Az éppen készülő rajz, vagy NULL
void paint_ui_camera(const Hero *hero, Camera *camera); // Körbejárja a koboldot

#endif
