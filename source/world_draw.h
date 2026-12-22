// A kamera által látott terep, víz és tárgyak kirajzolása.

#ifndef WORLD_DRAW_H
#define WORLD_DRAW_H

#include "camera.h"

void world_draw(const Camera *camera);
void world_draw_water(const Camera *camera, int frame); // Az átlátszók után kell

#endif
