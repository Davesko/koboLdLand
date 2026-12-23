// A kamera által látott terep, víz és tárgyak kirajzolása.

#ifndef WORLD_DRAW_H
#define WORLD_DRAW_H

#include "camera.h"
#include "world.h"

void world_draw_init(void); // Helyet kér az előre elkészített daraboknak
void world_draw_prop(PropId prop, int x, int z); // Egy bútor a padlóra, a rajzolásból
void world_draw(const Camera *camera);
void world_draw_water(const Camera *camera, int frame); // Az átlátszók után kell

#endif
