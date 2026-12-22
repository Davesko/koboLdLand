#include "camera.h"

#include <nds.h>

#include "gfx.h"
#include "world.h"

#define DISTANCE  FX(3.3)
#define HEIGHT    FX(1.9)
#define LOOK_UP   FX(0.75) // A karakter feje fölé néz
#define TURN      330
#define SHOULDER  FX(0.95)

static void place(Camera *camera, int32_t x, int32_t z)
{
    camera->x = x - fx_mul(sinLerp(camera->yaw), DISTANCE) - fx_mul(cosLerp(camera->yaw), camera->shift);
    camera->z = z - fx_mul(cosLerp(camera->yaw), DISTANCE) + fx_mul(sinLerp(camera->yaw), camera->shift);
}

void camera_init(Camera *camera, int32_t x, int32_t y, int32_t z, int16_t yaw)
{
    *camera = (Camera){ .y = y + HEIGHT, .yaw = yaw };
    place(camera, x, z);
}

void camera_update(Camera *camera, int32_t x, int32_t y, int32_t z, int turn)
{
    if (camera->locked)
    {
        int16_t wanted = fx_heading(camera->target_x - x, camera->target_z - z);
        camera->yaw += (int16_t)(wanted - camera->yaw) / 8;
    }
    else
        camera->yaw += turn * TURN;

    camera->shift += ((camera->locked ? SHOULDER : 0) - camera->shift) / 10;
    place(camera, x, z);

    // Domb mögött is a talaj felett marad.
    int32_t wanted_y = y + HEIGHT;
    int32_t ground = world_height(camera->x, camera->z) + FX(0.6);
    if (wanted_y < ground)
        wanted_y = ground;
    camera->y += (wanted_y - camera->y) / 8;
}

void camera_apply(const Camera *camera, int32_t x, int32_t y, int32_t z)
{
    gfx_set_billboard(camera->yaw);
    x -= fx_mul(cosLerp(camera->yaw), camera->shift * 3 / 4);
    z += fx_mul(sinLerp(camera->yaw), camera->shift * 3 / 4);
    gluLookAtf32(VIEW_X(camera->x), VIEW_Y(camera->y), VIEW_Z(camera->z),
                 VIEW_X(x), VIEW_Y(y + LOOK_UP), VIEW_Z(z), 0, FX_ONE, 0);
}
