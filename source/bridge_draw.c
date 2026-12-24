#define GFX_LISTS
#include "bridge_draw.h"

#include <stdlib.h>

#include "bridges.h"
#include "fx.h"
#include "gfx.h"

#define BAY    FX(2.2)  // Nagyjából ennyire vannak egymástól a cölöpök
#define BAYS   192      // Összesen, a többi lista nélkül rajzolódik
#define NEAR   FX(13)   // Eddig látszik a korlát minden kötele
#define POST   FX(0.13) // Fél szélesség
#define RAIL   FX(0.85)
#define FOOT   FX(-1.6) // A cölöpök alja, a víz fenekén

typedef struct { int32_t x, y, z; } Point;

static GfxList (*lists)[2]; // Szakaszonként: közeli, távoli
static const BridgeSpan *span;
static Point middle; // A lista e körül van

void bridge_draw_init(void)
{
    lists = list_works() ? calloc(BAYS, sizeof(*lists)) : NULL;
}

// A pálya egy pontja: along az elejétől, side a közepétől, up a deszkák fölött.
static Point at(int32_t along, int32_t side, int32_t up)
{
    return (Point){ span->x + fx_mul(along, span->ux) - fx_mul(side, span->uz), bridges_height(span, along) + up,
                    span->z + fx_mul(along, span->uz) + fx_mul(side, span->ux) };
}

static void corner(Point p, int tile, int u, int v)
{
    gfx_uv(tile, u, v);
    glVertex3v16((p.x - middle.x) >> 1, (p.y - middle.y) >> 1, (p.z - middle.z) >> 1);
}

// Szemből nézve balról alul kezdve, az óramutatóval szemben.
static void quad(Point a, Point b, Point c, Point d, int tile, rgb tint, int shade, int wide, int tall)
{
    gfx_color(tint, shade);
    corner(a, tile, 0, tall);
    corner(b, tile, wide, tall);
    corner(c, tile, wide, 0);
    corner(d, tile, 0, 0);
}

static void post(int32_t along, int32_t side, bool near)
{
    static const int8_t turn[4][2] = { { -1, 1 }, { 1, 1 }, { 1, -1 }, { -1, -1 } };
    static const uint8_t shades[4] = { 28, 22, 25, 30 };
    Point low[4], high[4];
    for (int i = 0; i < 4; i++)
    {
        high[i] = at(along, side + turn[i][1] * POST, RAIL + FX(0.12));
        high[i].x += turn[i][0] * fx_mul(POST, span->ux);
        high[i].z += turn[i][0] * fx_mul(POST, span->uz);
        low[i] = high[i];
        low[i].y = FOOT;
    }
    for (int i = 0; i < 4; i++)
        quad(low[i], low[(i + 1) & 3], high[(i + 1) & 3], high[i], TILE_LOG, WHITE, shades[i], 16, 16);
    if (near)
        quad(high[0], high[1], high[2], high[3], TILE_PLAIN, RGB15(25, 18, 10), 31, 16, 16);
}

// Belógó kötél két cölöp közt, mindkét oldaláról látszik.
static void rope(int32_t from, int32_t to, int32_t side, int32_t up, int parts)
{
    const rgb hemp = RGB15(28, 22, 13);
    int32_t thick = FX(0.09), sag = FX(0.14);
    for (int i = 0; i < parts; i++)
    {
        int32_t a = from + (to - from) * i / parts, b = from + (to - from) * (i + 1) / parts;
        int32_t ya = up - (parts > 1 ? sag * 4 * i * (parts - i) / (parts * parts) : 0);
        int32_t yb = up - (parts > 1 ? sag * 4 * (i + 1) * (parts - i - 1) / (parts * parts) : 0);
        Point p = at(a, side, ya), q = at(b, side, yb), r = q, s = p;
        r.y += thick;
        s.y += thick;
        quad(p, q, r, s, TILE_PLAIN, hemp, 29, 16, 4);
        quad(q, p, s, r, TILE_PLAIN, hemp, 24, 16, 4);
    }
}

static void bay(int i, int bays, bool near)
{
    int32_t from = span->length / bays * i, to = i == bays - 1 ? span->length : span->length / bays * (i + 1), half = span->half;
    glBegin(GL_QUADS);
    // A pálya: a deszkák keresztben fekszenek. A parton egy kicsit ráfekszik az útra.
    int32_t a = from - (!i && span->shore0 ? FX(0.45) : 0), b = to + (i == bays - 1 && span->shore1 ? FX(0.45) : 0);
    int rows = near ? 2 : 1;
    for (int k = 0; k < rows; k++)
        for (int side = 0; side < rows; side++)
        {
            int32_t p = a + (b - a) * k / rows, q = a + (b - a) * (k + 1) / rows;
            int32_t s = half - 2 * half * side / rows, t = half - 2 * half * (side + 1) / rows;
            // A deszkaminta függőleges: elfordítva keresztben fekszik.
            quad(at(q, s, FX(0.03)), at(q, t, FX(0.03)), at(p, t, FX(0.03)), at(p, s, FX(0.03)), TILE_PLANKS, WHITE, 31, 16, 16);
        }
    // Gerenda a két szélén
    quad(at(a, half, FX(-0.3)), at(b, half, FX(-0.3)), at(b, half, FX(0.03)), at(a, half, FX(0.03)), TILE_LOG, WHITE, 26, 16, 8);
    quad(at(b, -half, FX(-0.3)), at(a, -half, FX(-0.3)), at(a, -half, FX(0.03)), at(b, -half, FX(0.03)), TILE_LOG, WHITE, 22, 16, 8);
    for (int side = -1; side < 2; side += 2)
    {
        post(from, side * half, near);
        if (i == bays - 1)
            post(to, side * half, near);
        rope(from, to, side * half, RAIL - FX(0.06), near ? 4 : 1);
        if (near)
            rope(from, to, side * half, FX(0.42), 2);
    }
    glEnd();
}

void bridge_draw(void)
{
    int refresh = 1; // Más fényben készült szakaszból képenként egy készül újra
    for (int i = 0, first = 0; i < bridges_count(); i++)
    {
        span = bridges_span(i);
        int bays = (span->length + BAY / 2) / BAY;
        bays = bays ? bays : 1;
        int start = first;
        first += bays;
        middle = at(span->length / 2, 0, 0);
        if (!gfx_visible(middle.x, middle.z, span->length / 2 + FX(3)))
            continue;
        for (int k = 0; k < bays; k++)
        {
            middle = at(span->length / bays * k + span->length / bays / 2, 0, 0);
            if (!gfx_visible(middle.x, middle.z, FX(3.2)) || !gfx_level(middle.y))
                continue;
            bool near = fx_length(middle.x - gfx_origin[0], middle.z - gfx_origin[2]) < NEAR;
            GfxList *list = lists && start + k < BAYS ? &lists[start + k][!near] : NULL;
            if (list && (!list_ready(list) || (list->light != gfx_light() && refresh-- > 0)))
            {
                list_begin();
                bay(k, bays, near);
                list_end(list);
            }
            glPushMatrix();
            gfx_translate(middle.x, middle.y, middle.z);
            if (list && list_ready(list))
                list_draw(list);
            else
                bay(k, bays, near);
            glPopMatrix(1);
        }
    }
}
