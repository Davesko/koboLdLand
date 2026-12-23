// Harmadik személyű kamera a karakter mögött.

#ifndef CAMERA_H
#define CAMERA_H

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    int32_t x, y, z;
    int16_t yaw;    // Erre néz
    bool locked;    // Célpontra rögzítve
    int32_t target_x, target_z;
    int32_t back; // Ilyen messze van a hőstől
    int32_t shift; // Rögzítve kicsit oldalra húzódik, hogy a hős ne takarja a célpontot
} Camera;

void camera_init(Camera *camera, int32_t x, int32_t y, int32_t z, int16_t yaw);
// turn: -1 jobbra, 1 balra, 0 nem forog.
void camera_update(Camera *camera, int32_t x, int32_t y, int32_t z, int turn);
void camera_apply(const Camera *camera, int32_t x, int32_t y, int32_t z);

#endif
