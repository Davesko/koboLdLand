#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nds.h"

typedef struct { double m[16]; } Mat; // Oszlopvektorokhoz, soronként
typedef struct { double x, y, z, w, u, v, near; int r, g, b; } Vertex;
typedef struct { int type, w, h, colors; uint8_t *data; uint16_t palette[256]; } Texture;

int preview_polygons, preview_corners;
bool preview_blind; // A robot így siet: minden lefut, csak a képpontok maradnak el
uint16_t BG_PALETTE_SUB[256];
uint16_t preview_sub[256 * 256 / 2];

static Mat view, projection, stack[32], unused;
static int depth_of, mode = GL_MODELVIEW;
static Texture textures[64];
static bool flat; // Vetítés mélység nélkül: a z dönt, nem a w
static int texture_count = 1, bound;
static uint32_t format;
static Vertex quad[4], now;
static int corners;
static int width, height;
static uint8_t *pixels;
static double *depths;

static Mat identity(void)
{
    Mat r = { { 0 } };
    for (int i = 0; i < 4; i++)
        r.m[i * 5] = 1;
    return r;
}

static Mat times(Mat a, Mat b)
{
    Mat r;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
        {
            r.m[i * 4 + j] = 0;
            for (int k = 0; k < 4; k++)
                r.m[i * 4 + j] += a.m[i * 4 + k] * b.m[k * 4 + j];
        }
    return r;
}

static Mat *current(void) { return mode == GL_MODELVIEW ? &view : mode == GL_PROJECTION ? &projection : &unused; }
static double angle_of(int a) { return a * 2 * M_PI / 32768; }

void glMatrixMode(int m) { mode = m; }
void glPolyFmt(uint32_t f) { format = f; }
void glLoadIdentity(void) { *current() = identity(); }

void glPushMatrix(void)
{
    if (depth_of == 31) // A valódi verem is ekkora
        abort();
    stack[depth_of++] = view;
}

void glPopMatrix(int count)
{
    if (count > depth_of)
        abort();
    depth_of -= count;
    view = stack[depth_of];
}

void glTranslatef32(int x, int y, int z)
{
    Mat t = identity();
    t.m[3] = x / 4096.0, t.m[7] = y / 4096.0, t.m[11] = z / 4096.0;
    *current() = times(*current(), t);
}

void glScalef32(int x, int y, int z)
{
    Mat t = identity();
    t.m[0] = x / 4096.0, t.m[5] = y / 4096.0, t.m[10] = z / 4096.0;
    *current() = times(*current(), t);
}

static void rotate(int a, int b, int angle)
{
    Mat t = identity();
    double s = sin(angle_of(angle)), c = cos(angle_of(angle));
    t.m[a * 5] = t.m[b * 5] = c;
    t.m[a * 4 + b] = -s, t.m[b * 4 + a] = s;
    *current() = times(*current(), t);
}

void glRotateXi(int a) { rotate(1, 2, a); }
void glRotateYi(int a) { rotate(2, 0, a); }
void glRotateZi(int a) { rotate(0, 1, a); }
int sinLerp(int a) { return (int)lround(sin(angle_of(a)) * 4096); }
int cosLerp(int a) { return (int)lround(cos(angle_of(a)) * 4096); }

void gluPerspectivef32(int fovy, int aspect, int near, int far)
{
    double f = 1 / tan(angle_of(fovy) / 2), n = near / 4096.0, z = far / 4096.0;
    Mat p = { { f / (aspect / 4096.0), 0, 0, 0, 0, f, 0, 0, 0, 0, (z + n) / (n - z), 2 * z * n / (n - z), 0, 0, -1, 0 } };
    projection = p;
    flat = false;
}

void glOrthof32(int left, int right, int bottom, int top, int near, int far)
{
    double l = left / 4096.0, r = right / 4096.0, b = bottom / 4096.0, t = top / 4096.0, n = near / 4096.0, f = far / 4096.0;
    Mat p = { { 2 / (r - l), 0, 0, -(r + l) / (r - l), 0, 2 / (t - b), 0, -(t + b) / (t - b), 0, 0, -2 / (f - n), -(f + n) / (f - n), 0, 0, 0, 1 } };
    projection = p;
    flat = true;
}

void gluLookAtf32(int ex, int ey, int ez, int x, int y, int z, int ux, int uy, int uz)
{
    double f[3] = { x - ex, y - ey, z - ez }, u[3] = { ux, uy, uz }, s[3], t[3];
    double l = sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    for (int i = 0; i < 3; i++)
        f[i] /= l;
    s[0] = f[1] * u[2] - f[2] * u[1], s[1] = f[2] * u[0] - f[0] * u[2], s[2] = f[0] * u[1] - f[1] * u[0];
    l = sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
    for (int i = 0; i < 3; i++)
        s[i] /= l;
    t[0] = s[1] * f[2] - s[2] * f[1], t[1] = s[2] * f[0] - s[0] * f[2], t[2] = s[0] * f[1] - s[1] * f[0];
    Mat m = { { s[0], s[1], s[2], 0, t[0], t[1], t[2], 0, -f[0], -f[1], -f[2], 0, 0, 0, 0, 1 } };
    view = times(view, m);
    glTranslatef32(-ex, -ey, -ez);
}

void glGenTextures(int n, int *names)
{
    for (int i = 0; i < n; i++)
        names[i] = texture_count++;
}

void glDeleteTextures(int n, int *names) { (void)n; (void)names; }

int glBindTexture(int target, int name)
{
    (void)target;
    bound = name;
    return 1;
}

int glTexImageNtr2D(int type, int w, int h, int param, const void *data, const void *ext)
{
    (void)param; (void)ext;
    Texture *t = &textures[bound];
    int size = type == GL_RGB16 ? w * h / 2 : w * h;
    t->type = type, t->w = w, t->h = h;
    t->data = realloc(t->data, size);
    memcpy(t->data, data, size);
    return 1;
}

int glColorTableNtr(size_t count, const void *table)
{
    memcpy(textures[bound].palette, table, count * 2);
    return 1;
}

int glAssignColorTable(int target, int name)
{
    (void)target;
    memcpy(textures[bound].palette, textures[name].palette, sizeof(textures[0].palette));
    return 1;
}

void glColor(rgb c) { now.r = c & 31, now.g = c >> 5 & 31, now.b = c >> 10 & 31; }
void glTexCoord2t16(t16 u, t16 v) { now.u = u / 16.0, now.v = v / 16.0; }
static int kind;
void glBegin(int m) { kind = m; corners = 0; }
void glEnd(void) { }

static void triangle(const Vertex *a, const Vertex *b, const Vertex *c)
{
    double area = (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x);
    if (fabs(area) < 1e-9)
        return;
    int x0 = fmax(0, floor(fmin(a->x, fmin(b->x, c->x)))), x1 = fmin(width - 1, ceil(fmax(a->x, fmax(b->x, c->x))));
    int y0 = fmax(0, floor(fmin(a->y, fmin(b->y, c->y)))), y1 = fmin(height - 1, ceil(fmax(a->y, fmax(b->y, c->y))));
    const Texture *t = &textures[bound];
    int alpha = format >> 16 & 31;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
        {
            double px = x + 0.5, py = y + 0.5;
            double p = ((b->x - px) * (c->y - py) - (b->y - py) * (c->x - px)) / area;
            double q = ((c->x - px) * (a->y - py) - (c->y - py) * (a->x - px)) / area, r = 1 - p - q;
            if (p < 0 || q < 0 || r < 0)
                continue;
            double w = p / a->w + q / b->w + r / c->w; // 1/w
            double *z = &depths[y * width + x];
            double deep = flat ? p * a->near + q * b->near + r * c->near : w;
            if (deep <= *z)
                continue;
            int u = (int)((p * a->u / a->w + q * b->u / b->w + r * c->u / c->w) / w);
            int v = (int)((p * a->v / a->w + q * b->v / b->w + r * c->v / c->w) / w);
            u = u < 0 ? 0 : u >= t->w ? t->w - 1 : u;
            v = v < 0 ? 0 : v >= t->h ? t->h - 1 : v;
            int index = t->type == GL_RGB16 ? t->data[(v * t->w + u) / 2] >> (u & 1) * 4 & 15 : t->data[v * t->w + u];
            if (!index)
                continue;
            // A csúcsok színe közt átmenet van.
            int texel = t->palette[index];
            double tint[3] = { p * a->r + q * b->r + r * c->r, p * a->g + q * b->g + r * c->g, p * a->b + q * b->b + r * c->b };
            uint8_t *out = &pixels[(y * width + x) * 3];
            for (int k = 0; k < 3; k++)
            {
                int value = (int)((texel >> k * 5 & 31) * tint[k] * 255 / 961);
                out[k] = alpha == 31 ? value : out[k] + (value - out[k]) * alpha / 31;
            }
            if (alpha == 31)
                *z = deep;
        }
}

static void face(void)
{
    for (int i = 0; i < 4; i++)
        if (quad[i].w < 0.05)
            return;
    double area = 0;
    for (int i = 0; i < 4; i++)
        area += quad[i].x * quad[(i + 1) & 3].y - quad[(i + 1) & 3].x * quad[i].y;
    if (area >= 0 && !(format & 64)) // Háttal áll
        return;
    int out[4] = { 0 }; // Ami egészen kívül esik, azt a hardver is eldobja
    for (int i = 0; i < 4; i++)
        out[0] += quad[i].x < 0, out[1] += quad[i].x > width, out[2] += quad[i].y < 0, out[3] += quad[i].y > height;
    if (out[0] == 4 || out[1] == 4 || out[2] == 4 || out[3] == 4)
        return;
    preview_polygons++;
    // A szalagban a szomszédok közös csúcsai egyszer számítanak.
    preview_corners += kind == GL_QUAD_STRIP ? 2 : kind == GL_TRIANGLES ? 3 : 4;
    triangle(&quad[0], &quad[1], &quad[2]);
    triangle(&quad[0], &quad[2], &quad[3]);
}

// Mérés: a lapok kiterjedése a kobold magasságáig, a kép helyett.
bool preview_measure;
double preview_reach[4]; // -x, +x, -z, +z

static void measure(const double p[4][3], int n)
{
    double low = 1e9, high = -1e9;
    for (int i = 0; i < n; i++)
        low = fmin(low, p[i][1]), high = fmax(high, p[i][1]);
    if (low > 0.9 || high < 0.2)
        return; // Átfér alatta, vagy átlépi
    for (int i = 0; i < n; i++)
    {
        preview_reach[0] = fmax(preview_reach[0], -p[i][0]);
        preview_reach[1] = fmax(preview_reach[1], p[i][0]);
        preview_reach[2] = fmax(preview_reach[2], -p[i][2]);
        preview_reach[3] = fmax(preview_reach[3], p[i][2]);
    }
}

void glVertex3v16(v16 x, v16 y, v16 z)
{
    if (preview_blind)
        return;
    if (preview_measure)
    {
        static double p[4][3];
        double at[4] = { x / 4096.0, y / 4096.0, z / 4096.0, 1 };
        for (int i = 0; i < 3; i++)
        {
            p[corners][i] = 0;
            for (int k = 0; k < 4; k++)
                p[corners][i] += view.m[i * 4 + k] * at[k];
        }
        if (++corners == (kind == GL_TRIANGLES ? 3 : 4))
        {
            measure(p, corners);
            if (kind == GL_QUAD_STRIP)
                memcpy(p[0], p[2], sizeof(p[0]) * 2);
            corners = kind == GL_QUAD_STRIP ? 2 : 0;
        }
        return;
    }
    double in[4] = { x / 4096.0, y / 4096.0, z / 4096.0, 1 }, out[4] = { 0 };
    Mat m = times(projection, view);
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 4; k++)
            out[i] += m.m[i * 4 + k] * in[k];
    Vertex *v = &quad[corners++];
    *v = now;
    v->w = out[3];
    v->near = 2 - out[2];
    v->x = (out[0] / out[3] + 1) * width / 2;
    v->y = (1 - out[1] / out[3]) * height / 2;
    if (kind == GL_TRIANGLES && corners == 3)
    {
        quad[3] = quad[2];
        corners = 0;
        face();
    }
    if (corners < 4)
        return;
    corners = 0;
    if (kind != GL_QUAD_STRIP)
    {
        face();
        return;
    }
    // Szalag: a harmadik és a negyedik csúcs keresztben jön, és a következő laphoz is kell.
    Vertex third = quad[2], fourth = quad[3];
    quad[2] = fourth;
    quad[3] = third;
    face();
    quad[0] = third;
    quad[1] = fourth;
    corners = 2;
}

void preview_clear(int w, int h, uint32_t color)
{
    width = w, height = h;
    pixels = realloc(pixels, w * h * 3);
    depths = realloc(depths, w * h * sizeof(*depths));
    for (int i = 0; i < w * h; i++)
    {
        for (int k = 0; k < 3; k++)
            pixels[i * 3 + k] = color >> (16 - k * 8);
        depths[i] = 0;
    }
    preview_polygons = preview_corners = 0;
}

uint16_t BG_PALETTE[256], preview_main[64 * 1024 / 2];
int preview_banner;

// A felső képernyő feliratos rétege a kép fölé.
void preview_overlay(void)
{
    for (int y = 0; preview_banner && y < height; y++)
        for (int x = 0; x < width; x++)
        {
            int u = x * 256 / width, v = y * 192 / height;
            const uint8_t *tile = (const uint8_t *)(preview_main + 8192) + preview_main[v / 8 * 32 + u / 8] * 32;
            int color = tile[v % 8 * 4 + u % 8 / 2] >> u % 2 * 4 & 15;
            for (int k = 0; color && k < 3; k++)
                pixels[(y * width + x) * 3 + k] = (BG_PALETTE[color] >> k * 5 & 31) * 255 / 31;
        }
}

static void save(const char *path, const uint8_t *data, int w, int h)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        abort();
    fprintf(f, "P6 %d %d 255\n", w, h);
    fwrite(data, 3, w * h, f);
    fclose(f);
}

const uint8_t *preview_pixels(void) { return pixels; }
void preview_save(const char *path) { save(path, pixels, width, height); }

uint16_t SPRITE_PALETTE_SUB[256], preview_sheet[256 * 256 / 2], SPRITE_GFX_SUB[16 * 1024 / 2];
int preview_disc, oamSub;
static int turn[6];
static struct { int x, y, size; const uint8_t *gfx; } sprites[128];

void bgSetAffineMatrixScroll(int id, int hdx, int vdx, int hdy, int vdy, int x, int y)
{
    (void)id;
    memcpy(turn, (int[]){ hdx, vdx, hdy, vdy, x, y }, sizeof(turn));
}

void oamSet(int *oam, int id, int x, int y, int priority, int alpha, int size, int format, const void *gfx, int affine,
            bool twice, bool hide, bool hflip, bool vflip, bool mosaic)
{
    sprites[id].x = x;
    sprites[id].y = y;
    sprites[id].size = size;
    sprites[id].gfx = gfx;
}

void oamClear(int *oam, int start, int count)
{
    for (int i = start; i < start + count; i++)
        sprites[i].size = 0;
}

// Ahogy a videochip: felül a felület, ahol 0, ott a sprite-ok, alattuk a forgatott réteg.
void preview_save_sub(const char *path)
{
    static uint8_t out[256 * 192 * 3];
    for (int i = 0; i < 256 * 192; i++)
    {
        int x = i % 256, y = i / 256, color = ((uint8_t *)preview_sub)[i];
        const uint16_t *palette = BG_PALETTE_SUB;
        for (int k = 0; k < 128 && !color; k++)
        {
            int u = x - sprites[k].x, v = y - sprites[k].y, size = sprites[k].size;
            if (u >= 0 && v >= 0 && u < size && v < size)
                color = sprites[k].gfx[(v / 8 * (size / 8) + u / 8) * 64 + v % 8 * 8 + u % 8];
            if (color)
                palette = SPRITE_PALETTE_SUB;
        }
        if (!color && preview_disc)
            color = ((uint8_t *)preview_sheet)[((turn[5] + turn[2] * x + turn[3] * y) >> 8 & 255) * 256
                                               + ((turn[4] + turn[0] * x + turn[1] * y) >> 8 & 255)];
        for (int k = 0; k < 3; k++)
            out[i * 3 + k] = (palette[color] >> k * 5 & 31) * 255 / 31;
    }
    save(path, out, 256, 192);
}

// Csomagolt parancslista, ahogy a hardver olvassa: egy szóban négy parancs, utána az adataik.
void glCallList(const void *list)
{
    if (preview_blind)
        return;
    static Mat kept[32];
    const uint32_t *at = list, *end = at + 1 + at[0];
    at++;
    while (at < end)
    {
        uint32_t pack = *at++;
        for (int i = 0; i < 4; i++, pack >>= 8)
        {
            const int32_t *p = (const int32_t *)at;
            switch (pack & 255)
            {
                case 0: break;
                case 0x13: kept[p[0]] = view; at += 1; break;
                case 0x14: view = kept[p[0]]; at += 1; break;
                case 0x1A:
                {
                    Mat t = identity();
                    for (int k = 0; k < 9; k++)
                        t.m[k % 3 * 4 + k / 3] = p[k] / 4096.0;
                    view = times(view, t);
                    at += 9;
                    break;
                }
                case 0x1B: glScalef32(p[0], p[1], p[2]); at += 3; break;
                case 0x1C: glTranslatef32(p[0], p[1], p[2]); at += 3; break;
                case 0x20: glColor(p[0]); at += 1; break;
                case 0x22: glTexCoord2t16(p[0], p[0] >> 16); at += 1; break;
                case 0x23: glVertex3v16(p[0], p[0] >> 16, p[1]); at += 2; break;
                case 0x29: glPolyFmt(p[0]); at += 1; break;
                case 0x40: glBegin(p[0]); at += 1; break;
                default: fprintf(stderr, "Ismeretlen parancs a listában: %x\n", pack & 255); abort();
            }
        }
    }
}
