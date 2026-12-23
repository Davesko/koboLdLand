#include "gfx.h"

#include "atlas.h"

int32_t gfx_origin[3];
int gfx_count;

static int texture;
static int light_r = 31, light_g = 31, light_b = 31;
static bool glowing;
static rgb haze;
static int haze_amount;
static int32_t right_x, right_z;
static int32_t eye_x, eye_z, eye_sin, eye_cos;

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
    gfx_count = 0;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspectivef32(degreesToAngle(56), 4 * FX_ONE / 3, FX(0.15), FX(18));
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
    // Teljes szélességgel: 16 mezőnél messzebb is helyes.
    glTranslatef32((x - gfx_origin[0]) >> 1, (y - gfx_origin[1]) >> 1, (z - gfx_origin[2]) >> 1);
}

void gfx_set_view(int32_t x, int32_t z, int16_t yaw)
{
    eye_x = x;
    eye_z = z;
    eye_sin = sinLerp(yaw);
    eye_cos = cosLerp(yaw);
}

bool gfx_visible(int32_t x, int32_t z, int32_t margin)
{
    int32_t dx = x - eye_x, dz = z - eye_z;
    int32_t side = fx_mul(dx, eye_cos) - fx_mul(dz, eye_sin);
    int32_t depth = fx_mul(dx, eye_sin) + fx_mul(dz, eye_cos);
    if (side < 0)
        side = -side;
    // Vízszintesen kb. 71 fok látszik.
    return depth > -margin && depth < GFX_FAR + margin && side < fx_mul(depth, FX(0.73)) + margin * 5 / 4;
}

void gfx_set_light(int r, int g, int b)
{
    light_r = r;
    light_g = g;
    light_b = b;
}

void gfx_haze(rgb color, int amount)
{
    haze = color;
    haze_amount = amount;
}

void gfx_glow(bool on)
{
    glowing = on;
}

// Minden csúcsnál lefut, ezért a gyors memóriában van.
ITCM_CODE void gfx_color(rgb tint, int shade)
{
    int r = tint & 31, g = (tint >> 5) & 31, b = (tint >> 10) & 31;
    if (!glowing)
    {
        r = r * light_r * shade / 961;
        g = g * light_g * shade / 961;
        b = b * light_b * shade / 961;
    }
    glColor(haze_amount ? gfx_mix(RGB15(r, g, b), haze, haze_amount) : RGB15(r, g, b));
}

ITCM_CODE rgb gfx_mix(rgb a, rgb b, int t)
{
    int out = 0;
    for (int shift = 0; shift <= 10; shift += 5)
    {
        int from = (a >> shift) & 31, to = (b >> shift) & 31;
        out |= (from + (to - from) * t / 31) << shift;
    }
    return out;
}

ITCM_CODE void gfx_box(const Box *box, rgb tint)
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
    gfx_count += box->top ? 3 : 2; // A többi oldal háttal áll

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

ITCM_CODE void gfx_billboard(int32_t x, int32_t y, int32_t z, int32_t half, int tile)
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

void gfx_beam(const int32_t from[3], const int32_t to[3], int32_t half, int tile)
{
    int ax = VIEW_X(from[0]), ay = VIEW_Y(from[1]), az = VIEW_Z(from[2]);
    int bx = VIEW_X(to[0]), by = VIEW_Y(to[1]), bz = VIEW_Z(to[2]);
    // A szélessége merőleges a képernyőn látszó irányára.
    int along = fx_mul(bx - ax, right_x) + fx_mul(bz - az, right_z), up = by - ay;
    int length = fx_length(along, up);
    if (length == 0)
        length = 1;
    int side = half / 2 * up / length, rise = half / 2 * along / length;
    int wx = fx_mul(right_x, side), wz = fx_mul(right_z, side);

    glBegin(GL_QUADS);
    gfx_uv(tile, 0, 16);
    glVertex3v16(ax - wx, ay + rise, az - wz);
    gfx_uv(tile, 16, 16);
    glVertex3v16(ax + wx, ay - rise, az + wz);
    gfx_uv(tile, 16, 0);
    glVertex3v16(bx + wx, by - rise, bz + wz);
    gfx_uv(tile, 0, 0);
    glVertex3v16(bx - wx, by + rise, bz - wz);
    glEnd();
}

void gfx_number(int32_t x, int32_t y, int32_t z, int32_t half, int value)
{
    int digit[5], count = 0;
    do
        digit[count++] = value % 10;
    while ((value /= 10) && count < 5);

    int vx = VIEW_X(x), vy = VIEW_Y(y), vz = VIEW_Z(z), h = half >> 1;
    glBegin(GL_QUADS);
    for (int i = 0; i < count; i++)
    {
        int d = digit[count - 1 - i], tile = TILE_DIGITS + d / 4;
        int u = d % 2 * 8, v = d % 4 / 2 * 8;
        int left = (2 * i - count) * h * 7 / 8, right = left + 2 * h;
        gfx_uv(tile, u, v + 8);
        glVertex3v16(vx + fx_mul(right_x, left), vy - h, vz + fx_mul(right_z, left));
        gfx_uv(tile, u + 8, v + 8);
        glVertex3v16(vx + fx_mul(right_x, right), vy - h, vz + fx_mul(right_z, right));
        gfx_uv(tile, u + 8, v);
        glVertex3v16(vx + fx_mul(right_x, right), vy + h, vz + fx_mul(right_z, right));
        gfx_uv(tile, u, v);
        glVertex3v16(vx + fx_mul(right_x, left), vy + h, vz + fx_mul(right_z, left));
    }
    glEnd();
}
