#include "ground.h"

#include "gfx.h"
#include "world.h"

static void ground_vertex(int32_t x, int32_t z, int32_t lift)
{
    glVertex3v16(VIEW_X(x), VIEW_Y(world_height(x, z) + lift), VIEW_Z(z));
}

#define SLICES 20

void ground_ring(int32_t x, int32_t z, int32_t inner, int32_t outer, int32_t lift, rgb color)
{
    if (!gfx_level(world_height(x, z)))
        return;
    gfx_color(color, 31);
    gfx_uv(TILE_PLAIN, 8, 8);
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= SLICES; i++)
    {
        int angle = (i % SLICES) * 32768 / SLICES;
        int32_t s = sinLerp(angle), c = cosLerp(angle);
        ground_vertex(x + fx_mul(s, inner), z + fx_mul(c, inner), lift);
        ground_vertex(x + fx_mul(s, outer), z + fx_mul(c, outer), lift);
    }
    glEnd();
}

void ground_arrow(int32_t x, int32_t z, int32_t dx, int32_t dz, int32_t size, int32_t lift, rgb color)
{
    if (!gfx_level(world_height(x, z)))
        return;
    int32_t ax = fx_mul(dx, size), az = fx_mul(dz, size); // Előre, oldalra -az, ax
    gfx_color(color, 31);
    gfx_uv(TILE_PLAIN, 8, 8);
    glBegin(GL_QUADS);
    for (int side = -1; side <= 1; side += 2)
    {
        ground_vertex(x + ax * 3 / 4, z + az * 3 / 4, lift);
        ground_vertex(x - ax / 2 - side * az, z - az / 2 + side * ax, lift);
        ground_vertex(x - ax - side * az, z - az + side * ax, lift);
        ground_vertex(x + ax / 4, z + az / 4, lift);
    }
    glEnd();
}

void ground_strip(int x0, int x1, int y0, int y1, int32_t lift, rgb color)
{
    if (!gfx_level(world_height(x0 * 256, y0 * 256)))
        return;
    gfx_color(color, 31);
    gfx_uv(TILE_PLAIN, 8, 8);
    glBegin(GL_QUAD_STRIP);
    for (int y = y0; ; y += 16)
    {
        if (y > y1)
            y = y1;
        ground_vertex(x0 * 256, y * 256, lift);
        ground_vertex(x1 * 256, y * 256, lift);
        if (y == y1)
            break;
    }
    glEnd();
}

void ground_warning(int32_t x, int32_t z, int32_t radius, int done, rgb color)
{
    int32_t grown = radius * done / 256;
    gfx_glow(true);
    glPolyFmt(POLY_ALPHA(9) | POLY_CULL_NONE | POLY_ID(62) | POLY_FOG);
    ground_ring(x, z, 0, radius, 240, color);
    glPolyFmt(POLY_ALPHA(16) | POLY_CULL_NONE | POLY_ID(63) | POLY_FOG);
    ground_ring(x, z, 0, grown, 290, color);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(7) | POLY_FOG);
    ground_ring(x, z, radius - FX(0.12), radius, 340, gfx_mix(color, WHITE, 8));
    gfx_glow(false);
}
