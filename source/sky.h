// Napszakok: fény, köd, ég és a távoli hegyek.

#ifndef SKY_H
#define SKY_H

#include "camera.h"

#define DAY_FRAMES (60 * 60 * 6) // Egy játékbeli nap 6 perc

void sky_init(void);
void sky_update(void);
void sky_skip(void); // Ugrás a következő napszakra
void sky_set(int phase); // 0-3, lásd sky_phase()
void sky_draw(const Camera *camera);
int sky_phase(void); // 0 hajnal, 1 nappal, 2 alkony, 3 éjjel

#endif
