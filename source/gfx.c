#include "gfx.h"

#include "atlas.h"

int32_t gfx_origin[3];

static int texture;
static int light_r = 31, light_g = 31, light_b = 31;
static bool glowing;
static int32_t right_x, right_z;

bool gfx_init(void)
{
    glInit();
    glEnable(GL_TEXTURE_2D | GL_BLEND | GL_ANTIALIAS | GL_FOG);
    glClearPolyID(0);
    glClearDepth(0x7FFF);
    glClearFogEnable(true);
    glViewport(0, 0, 255, 191);
    glMatrixMode(GL_TEXTURE);
    glLoadIdentity();

    vramSetBankA(VRAM_A_TEXTURE);
    vramSetBankF(VRAM_F_TEX_PALETTE);

    glGenTextures(1, &texture);
    glBindTexture(0, texture);
    return glTexImageNtr2D(GL_RGB256, 128, 128,
                           TEXGEN_TEXCOORD | GL_TEXTURE_COLOR0_TRANSPARENT,
                           atlasBitmap, NULL) != 0
        && glColorTableNtr(atlasPalLen / 2, atlasPal) != 0;
}

void gfx_exit(void)
{
    glDeleteTextures(1, &texture);
    glDisable(GL_FOG);
}

void gfx_begin_frame(void)
{
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspectivef32(degreesToAngle(52), 4 * FX_ONE / 3, FX(0.15), FX(12));
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glBindTexture(0, texture);
}

void gfx_set_origin(int32_t x, int32_t y, int32_t z)
{
    gfx_origin[0] = x;
    gfx_origin[1] = y;
    gfx_origin[2] = z;
}

void gfx_translate(int32_t x, int32_t y, int32_t z)
{
    glTranslatef32(VIEW_X(x), VIEW_Y(y), VIEW_Z(z));
}

void gfx_set_light(int r, int g, int b)
{
    light_r = r;
    light_g = g;
    light_b = b;
}

void gfx_glow(bool on)
{
    glowing = on;
}

void gfx_color(rgb tint, int shade)
{
    int r = tint & 31, g = (tint >> 5) & 31, b = (tint >> 10) & 31;
    if (!glowing)
    {
        r = r * light_r * shade / 961;
        g = g * light_g * shade / 961;
        b = b * light_b * shade / 961;
    }
    glColor(RGB15(r, g, b));
}

rgb gfx_mix(rgb a, rgb b, int t)
{
    int out = 0;
    for (int shift = 0; shift <= 10; shift += 5)
    {
        int from = (a >> shift) & 31, to = (b >> shift) & 31;
        out |= (from + (to - from) * t / 31) << shift;
    }
    return out;
}

void gfx_box(const Box *box, rgb tint)
{
    int x = box->x * UNIT, z = box->z * UNIT;
    int w = box->w * UNIT, d = box->d * UNIT;
    int y0 = box->y * UNIT, y1 = y0 + box->h * UNIT;
    int tw = w * box->top / 32, td = d * box->top / 32;
    // Körbejárás felülről: a sarkok előbb alul, aztán felül.
    v16 bx[4] = { x - w, x + w, x + w, x - w };
    v16 bz[4] = { z + d, z + d, z - d, z - d };
    v16 cx[4] = { x - tw, x + tw, x + tw, x - tw };
    v16 cz[4] = { z + td, z + td, z - td, z - td };
    static const uint8_t shades[4] = { 28, 22, 25, 30 };

    glBegin(GL_QUADS);
    for (int i = 0; i < 4; i++)
    {
        int j = (i + 1) & 3;
        int tile = i == 0 ? box->front : box->side;
        gfx_color(tint, shades[i]);
        gfx_uv(tile, 0, 16);
        glVertex3v16(bx[i], y0, bz[i]);
        gfx_uv(tile, 16, 16);
        glVertex3v16(bx[j], y0, bz[j]);
        gfx_uv(tile, 16, 0);
        glVertex3v16(cx[j], y1, cz[j]);
        gfx_uv(tile, 0, 0);
        glVertex3v16(cx[i], y1, cz[i]);
    }
    if (box->top > 0)
    {
        gfx_color(tint, 31);
        for (int i = 0; i < 4; i++)
        {
            gfx_uv(box->cap, (i == 1 || i == 2) ? 16 : 0, i < 2 ? 16 : 0);
            glVertex3v16(cx[i], y1, cz[i]);
        }
    }
    glEnd();
}

void gfx_set_billboard(int16_t camera_yaw)
{
    right_x = -cosLerp(camera_yaw);
    right_z = sinLerp(camera_yaw);
}

void gfx_billboard(int32_t x, int32_t y, int32_t z, int32_t half, int tile)
{
    int vx = VIEW_X(x), vy = VIEW_Y(y), vz = VIEW_Z(z);
    int h = half >> 1;
    int rx = fx_mul(right_x, h), rz = fx_mul(right_z, h);

    glBegin(GL_QUADS);
    gfx_uv(tile, 0, 16);
    glVertex3v16(vx - rx, vy - h, vz - rz);
    gfx_uv(tile, 16, 16);
    glVertex3v16(vx + rx, vy - h, vz + rz);
    gfx_uv(tile, 16, 0);
    glVertex3v16(vx + rx, vy + h, vz + rz);
    gfx_uv(tile, 0, 0);
    glVertex3v16(vx - rx, vy + h, vz - rz);
    glEnd();
}
