// Karakterválasztó: a konzol koboldjai egy tábortűz körül ülnek. Alul a
// kiválasztott adatai és a gombok.

#ifndef CAMPFIRE_H
#define CAMPFIRE_H

#include "camera.h"
#include "input.h"

typedef enum { CAMP_NONE, CAMP_PLAY, CAMP_NEW, CAMP_DELETE, CAMP_BACK, CAMP_RESTYLE } CampAction;

void campfire_open(int slot); // -1: az első karakter
int campfire_slot(void);
CampAction campfire_update(const Input *input);
void campfire_place(int32_t *x, int32_t *z); // A tűz helye a világban, először ez kell
void campfire_camera(Camera *camera, int32_t *x, int32_t *y, int32_t *z); // A nézett pont
void campfire_draw(int frame);  // Felső képernyő
void campfire_panel(void);      // Alsó képernyő

#endif
