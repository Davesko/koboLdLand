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
    uint8_t zoom; // A beállított távolság százaléka, 0: 100
    int32_t back; // Ilyen messze van a hőstől
    bool aloft;       // Repül: messzebbről nézi, és a házak nem húzzák közel
    int32_t air;      // Mennyire állt át repülésre, 0-1,0
    int32_t follow;   // A hős magassága az előző képkockán
    int32_t shift; // Rögzítve kicsit oldalra húzódik, hogy a hős ne takarja a célpontot
} Camera;

void camera_init(Camera *camera, int32_t x, int32_t y, int32_t z, int16_t yaw);
// turn: -1 jobbra, 1 balra, 0 nem forog.
void camera_update(Camera *camera, int32_t x, int32_t y, int32_t z, int turn);
void camera_apply(const Camera *camera, int32_t x, int32_t y, int32_t z);

#endif
