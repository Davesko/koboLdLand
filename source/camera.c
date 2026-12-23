#include "camera.h"

#include <nds.h>

#include "gfx.h"
#include "world.h"

#define DISTANCE  FX(3.7)
#define FAR_BACK  FX(7.2) // Repülve: a madár szárnya is elfér a képen
#define FAR_UP    FX(3.4)
#define CLEAR_SKY FX(4)   // Ennyivel a táj fölött már semmi nem takar
#define NEAREST   FX(1.1)
#define HEIGHT    FX(2.0)
#define LOOK_UP   FX(0.75) // A karakter feje fölé néz
#define TURN      330
#define SHOULDER  FX(0.95)
#define TOO_CLOSE FX(0.6) // Ilyen közel a célpont iránya már csak kapkodna
#define EASY      FX(2.4) // Eddig nő fel a követés teljes erőre
#define TURN_MAX  900     // Célpontváltáskor sem pördül ennél gyorsabban

static void place(Camera *camera, int32_t x, int32_t y, int32_t z)
{
    // Ház vagy fal elé gyorsan behúzódik, utána lassan enged vissza.
    int32_t s = sinLerp(camera->yaw), c = cosLerp(camera->yaw);
    int32_t usual = camera->zoom ? DISTANCE * camera->zoom / 100 : DISTANCE;
    int32_t away = usual + fx_mul(FAR_BACK - usual, camera->air);
    bool open = camera->air && y > world_rough(x, z) + CLEAR_SKY;
    int32_t clear = open ? away : world_clear_view(x, z, -s, -c, away);
    if (clear < NEAREST)
        clear = NEAREST;
    if (clear < camera->back)
        camera->back -= (camera->back - clear + 1) / 2; // Pár képkocka alatt, nem egy ugrással
    else
        camera->back += (clear - camera->back) / 12;
    camera->x = x - fx_mul(s, camera->back) - fx_mul(c, camera->shift);
    camera->z = z - fx_mul(c, camera->back) + fx_mul(s, camera->shift);
}

void camera_init(Camera *camera, int32_t x, int32_t y, int32_t z, int16_t yaw)
{
    *camera = (Camera){ .y = y + HEIGHT, .yaw = yaw, .back = DISTANCE, .follow = y };
    place(camera, x, y, z);
}

void camera_update(Camera *camera, int32_t x, int32_t y, int32_t z, int turn)
{
    if (camera->locked)
    {
        int32_t dx = camera->target_x - x, dz = camera->target_z - z;
        int32_t hold = fx_clamp(fx_length(dx, dz) - TOO_CLOSE, 0, EASY);
        int step = fx_turn(camera->yaw, fx_heading(dx, dz)) / 8;
        camera->yaw += fx_mul(fx_clamp(step, -TURN_MAX, TURN_MAX), hold * 5 / 12); // EASY * 5 / 12 = 1,0
    }
    else
        camera->yaw += turn * TURN;

    camera->shift += ((camera->locked ? SHOULDER : 0) - camera->shift) / 10;
    if (camera->aloft)
        camera->air += (FX_ONE - camera->air + 31) / 32;
    else
        camera->air -= (camera->air + 23) / 24;
    place(camera, x, y, z);

    // Domb mögött is a talaj felett marad.
    int32_t wanted_y = y + FX(1.1) + (HEIGHT - FX(1.1)) * (camera->back / 64) / (DISTANCE / 64); // Közelről laposabban néz
    wanted_y += fx_mul(FAR_UP - HEIGHT * 3 / 2, camera->air); // A messzebbi kamera magától is feljebb van
    int32_t ground = world_rough(camera->x, camera->z) + FX(0.6);
    if (wanted_y < ground)
        wanted_y = ground;
    // Repülve együtt emelkedik a hőssel, különben az ide-oda csúszna a képen.
    camera->y += fx_mul(y - camera->follow, camera->air);
    camera->follow = y;
    camera->y += (wanted_y - camera->y) / 8;
    if(camera->y<ground) camera->y=ground;
}

void camera_apply(const Camera *camera, int32_t x, int32_t y, int32_t z)
{
    gfx_set_billboard(camera->yaw);
    gfx_set_view(camera->x, camera->z, camera->yaw);
    x -= fx_mul(cosLerp(camera->yaw), camera->shift * 3 / 4);
    z += fx_mul(sinLerp(camera->yaw), camera->shift * 3 / 4);
    gfx_set_lookat((int32_t[]){ camera->x, camera->y, camera->z }, (int32_t[]){ x, y + LOOK_UP, z });
    gluLookAtf32(VIEW_X(camera->x), VIEW_Y(camera->y), VIEW_Z(camera->z),
                 VIEW_X(x), VIEW_Y(y + LOOK_UP), VIEW_Z(z), 0, FX_ONE, 0);
}
