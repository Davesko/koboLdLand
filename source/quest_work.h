// A küldetések kisjátékai és a világesemények a saját gépemen: mikor lehet
// elkezdeni, mit mutat közben a felső képernyő, és mi látszik a világban.

#ifndef QUEST_WORK_H
#define QUEST_WORK_H

#include "camera.h"
#include "hero.h"

void quest_work_reset(void);
// Az A gomb tetemnél vagy a küldetés helyén, és játék közben minden gomb.
// Igaz, ha elvette őket.
bool quest_work_input(const Hero *hero, const Input *input);
void quest_work_update(const Hero *hero); // A gazda csomagja után
const char *quest_work_hint(const Hero *hero); // Az A gomb felirata, vagy NULL
void quest_work_draw(const Hero *hero, const Camera *camera, int frame);
// Kisjáték közben a tetemet vagy a helyet nézi. Hova nézzen: x, y, z.
void quest_work_camera(const Hero *hero, Camera *camera, int32_t *x, int32_t *y, int32_t *z);
const char *quest_work_event(const Hero *hero); // A közeli világesemény állása, vagy NULL

#endif
