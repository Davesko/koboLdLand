#include "floor_draw.h"

#define SIDES 20

void floor_point(int x, int z, int lift)
{
    glVertex3v16(fx_clamp(x, -250, 250) * FLOOR_STEP, lift, fx_clamp(z, -250, 250) * FLOOR_STEP);
}

void floor_ring(int x, int z, int inner, int outer, int lift, rgb color)
{
    int sides = outer < 20 ? SIDES / 2 : SIDES; // A kicsin nem látszik a különbség
    gfx_color(color, 31);
    gfx_uv(TILE_PLAIN, 8, 8);
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= sides; i++)
    {
        int angle = i % sides * 32768 / sides;
        int32_t s = sinLerp(angle), c = cosLerp(angle);
        floor_point(x + (s * inner >> 12), z + (c * inner >> 12), lift);
        floor_point(x + (s * outer >> 12), z + (c * outer >> 12), lift);
    }
    glEnd();
}

void floor_area(int x0, int z0, int x1, int z1, int lift, rgb color)
{
    gfx_color(color, 31);
    gfx_uv(TILE_PLAIN, 8, 8);
    glBegin(GL_QUADS);
    floor_point(x0, z1, lift);
    floor_point(x1, z1, lift);
    floor_point(x1, z0, lift);
    floor_point(x0, z0, lift);
    glEnd();
}

void floor_pillar(int x, int z, int height, int size, int tile, rgb color)
{
    glPushMatrix();
    glTranslatef32(x * FLOOR_STEP, 0, z * FLOOR_STEP);
    gfx_box(&(Box){ 0, height, 0, size, size * 3, size, 6, tile, tile, tile }, color);
    glPopMatrix(1);
}
