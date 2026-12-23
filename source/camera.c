#include "camera.h"

#include <nds.h>

#include "gfx.h"
#include "world.h"

#define DISTANCE  FX(3.7)
#define NEAREST   FX(1.1)
#define HEIGHT    FX(2.0)
#define LOOK_UP   FX(0.75) // A karakter feje fölé néz
#define TURN      330
#define SHOULDER  FX(0.95)

static void place(Camera *camera, int32_t x, int32_t z)
{
    // Ház vagy fal elé behúzódik, utána lassan enged vissza.
    int32_t s = sinLerp(camera->yaw), c = cosLerp(camera->yaw);
    int32_t clear = world_clear_view(x, z, -s, -c, DISTANCE);
    if (clear < NEAREST)
        clear = NEAREST;
    camera->back = clear < camera->back ? clear : camera->back + (clear - camera->back) / 12;
    camera->x = x - fx_mul(s, camera->back) - fx_mul(c, camera->shift);
    camera->z = z - fx_mul(c, camera->back) + fx_mul(s, camera->shift);
}

void camera_init(Camera *camera, int32_t x, int32_t y, int32_t z, int16_t yaw)
{
    *camera = (Camera){ .y = y + HEIGHT, .yaw = yaw, .back = DISTANCE };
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
    int32_t wanted_y = y + FX(1.1) + (HEIGHT - FX(1.1)) * (camera->back / 64) / (DISTANCE / 64); // Közelről laposabban néz
    int32_t ground = world_height(camera->x, camera->z) + FX(0.6);
    if (wanted_y < ground)
        wanted_y = ground;
    camera->y += (wanted_y - camera->y) / 8;
    if(camera->y<ground) camera->y=ground;
}

void camera_apply(const Camera *camera, int32_t x, int32_t y, int32_t z)
{
    gfx_set_billboard(camera->yaw);
    gfx_set_view(camera->x, camera->z, camera->yaw);
    x -= fx_mul(cosLerp(camera->yaw), camera->shift * 3 / 4);
    z += fx_mul(sinLerp(camera->yaw), camera->shift * 3 / 4);
    gluLookAtf32(VIEW_X(camera->x), VIEW_Y(camera->y), VIEW_Z(camera->z),
                 VIEW_X(x), VIEW_Y(y + LOOK_UP), VIEW_Z(z), 0, FX_ONE, 0);
}
