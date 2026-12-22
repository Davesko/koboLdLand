#include "sky.h"

#include <nds.h>

#include "gfx.h"
#include "regions.h"

typedef struct
{
    rgb zenith, horizon, light;
} Phase;

static const Phase phases[4] = {
    { RGB15(13, 14, 25), RGB15(30, 21, 20), RGB15(29, 25, 25) },
    { RGB15(9, 18, 30),  RGB15(22, 28, 31), RGB15(31, 31, 31) },
    { RGB15(13, 7, 21),  RGB15(31, 17, 12), RGB15(31, 23, 19) },
    { RGB15(2, 2, 9),    RGB15(8, 8, 18),   RGB15(12, 13, 21) },
};

#define PHASE_FRAMES (DAY_FRAMES / 4)
#define RADIUS       FX(7.4)
#define SIDES        8

static int day_time;

void sky_init(void)
{
    day_time = PHASE_FRAMES;

    // A köd a 9. mezőnél kezdődik és a 13. mezőnél zár be mindent.
    glFogShift(6);
    glFogOffset(32100);
    for (int i = 0; i < 32; i++)
        glFogDensity(i, fx_clamp(i * 5, 0, 127));
    glFogDensity(31, 127);
}

void sky_update(void)
{
    day_time = (day_time + 1) % DAY_FRAMES;
}

void sky_skip(void)
{
    day_time = (day_time / PHASE_FRAMES + 1) % 4 * PHASE_FRAMES;
}

int sky_phase(void)
{
    return day_time / PHASE_FRAMES;
}

// Lent a köd színébe olvad, így nem látszik a terep széle.
static void mountains(int32_t low, int32_t high, rgb haze, rgb color)
{
    glBegin(GL_QUADS);
    for (int i = 0; i < SIDES; i++)
    {
        int a = i * 32768 / SIDES, b = (i + 1) * 32768 / SIDES;
        v16 ax = fx_mul(sinLerp(a), RADIUS), az = fx_mul(cosLerp(a), RADIUS);
        v16 bx = fx_mul(sinLerp(b), RADIUS), bz = fx_mul(cosLerp(b), RADIUS);
        int u = (i & 1) * 32;
        glColor(haze);
        glTexCoord2t16(inttot16(u), inttot16(127));
        glVertex3v16(ax, low, az);
        glTexCoord2t16(inttot16(u + 32), inttot16(127));
        glVertex3v16(bx, low, bz);
        glColor(color);
        glTexCoord2t16(inttot16(u + 32), inttot16(96));
        glVertex3v16(bx, high, bz);
        glTexCoord2t16(inttot16(u), inttot16(96));
        glVertex3v16(ax, high, az);
    }
    glEnd();
}

void sky_draw(const Camera *camera)
{
    // A napszak utolsó negyedében átúszik a következőbe.
    const Phase *now = &phases[day_time / PHASE_FRAMES];
    const Phase *next = &phases[(day_time / PHASE_FRAMES + 1) % 4];
    int left = PHASE_FRAMES - day_time % PHASE_FRAMES;
    int t = left < PHASE_FRAMES / 4 ? 31 - left * 31 / (PHASE_FRAMES / 4) : 0;
    rgb zenith = gfx_mix(now->zenith, next->zenith, t);
    rgb horizon = gfx_mix(now->horizon, next->horizon, t);
    rgb light = gfx_mix(now->light, next->light, t);

    if(indoor(gfx_origin[2]>>12))
    {
        horizon=RGB15(3,3,6);
        zenith=RGB15(6,5,9);
        light=RGB15(31,26,21);
    }
    else if(gfx_origin[0]>=FX(224))
    {
        zenith=gfx_mix(zenith,RGB15(8,24,27),9);
        horizon=gfx_mix(horizon,RGB15(19,23,31),10);
    }
    else if(gfx_origin[0]>=FX(128) && gfx_origin[0]<FX(200))
    {
        zenith=gfx_mix(zenith,RGB15(22,5,9),10);
        horizon=gfx_mix(horizon,RGB15(31,13,4),13);
    }
    gfx_set_light(light & 31, (light >> 5) & 31, (light >> 10) & 31);
    glClearColor(horizon & 31, (horizon >> 5) & 31, (horizon >> 10) & 31, 31);
    glFogColor(horizon & 31, (horizon >> 5) & 31, (horizon >> 10) & 31, 31);

    glPushMatrix();
    gfx_translate(camera->x, camera->y, camera->z);

    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(1));
    glBegin(GL_QUADS);
    for (int i = 0; i < SIDES; i++)
    {
        int a = i * 32768 / SIDES, b = (i + 1) * 32768 / SIDES;
        v16 ax = fx_mul(sinLerp(a), FX(7.7)), az = fx_mul(cosLerp(a), FX(7.7));
        v16 bx = fx_mul(sinLerp(b), FX(7.7)), bz = fx_mul(cosLerp(b), FX(7.7));
        gfx_uv(TILE_PLAIN, 8, 8);
        glColor(horizon);
        glVertex3v16(ax, FX(0.2), az);
        glVertex3v16(bx, FX(0.2), bz);
        glColor(zenith);
        glVertex3v16(bx, FX(4), bz);
        glVertex3v16(ax, FX(4), az);
    }
    glEnd();

    mountains(FX(-1.4), FX(1.4), horizon, gfx_mix(horizon, zenith, 14));
    glPopMatrix(1);
}
