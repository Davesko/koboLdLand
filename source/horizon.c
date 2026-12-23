#include "horizon.h"

#include <nds.h>
#include <stdlib.h>
#include <string.h>

#include "land.h"

enum { WAYS = 64, LAYERS = 2, STEPS = WAYS * LAYERS }; // Közeli és távoli lánc
#define ANCHOR 16 // Ennyi mező után néz körül újra

static int16_t tops[LAYERS][WAYS]; // Emelkedés a távolsághoz képest, 4.12
static int anchor_x = -9999, anchor_z;
static int32_t anchor_y;
static int next = STEPS;
static int16_t fresh[LAYERS][WAYS]; // Készül: csak egészben cserélődik, hogy ne ugráljon a lánc

// Egy irány egy lánca: ennyi munka jut egy képkockára.
static void look(int step)
{
    static const int16_t reach[LAYERS][5] = { { 38, 50, 64, 80, 100 }, { 130, 165, 205, 255, 320 } };
    int way = step / LAYERS, layer = step % LAYERS, best = -200;
    int32_t dx = sinLerp(way * (32768 / WAYS)), dz = cosLerp(way * (32768 / WAYS));
    for (int i = 0; i < 5; i++)
    {
        int far = reach[layer][i];
        int up = (land_height(anchor_x + (dx * far >> 12), anchor_z + (dz * far >> 12)) - anchor_y) / far;
        // A messzi láncok valójában alig látszanának ki: a távolsággal nő a túlzás.
        if (up > 0)
            up = up * (30 + far) / 60;
        if (up > best)
            best = up;
    }
    fresh[layer][way] = fx_clamp(best, -200, layer ? 1700 : 2100);
}

void horizon_update(int32_t x, int32_t y, int32_t z)
{
    int cx = x >> 12, cz = z >> 12, moved = abs(cx - anchor_x) + abs(cz - anchor_z);
    bool jumped = moved > 60; // Kapun átlépve rögtön kész kell legyen
    if (moved > ANCHOR && (next >= STEPS || jumped))
    {
        anchor_x = cx;
        anchor_z = cz;
        anchor_y = y;
        next = 0;
    }
    if (next >= STEPS)
        return;
    do
        look(next++);
    while (jumped && next < STEPS);
    if (next == STEPS)
        memcpy(tops, fresh, sizeof(tops));
}

void horizon_draw(const Camera *camera, int32_t radius, rgb haze, rgb color)
{
    int ahead = ((camera->yaw & 32767) + 32768 / WAYS / 2) / (32768 / WAYS);
    glBegin(GL_QUADS);
    for (int layer = LAYERS - 1; layer >= 0; layer--)
    {
        int32_t away = radius - (layer ? 0 : FX(0.25));
        rgb near = layer ? gfx_mix(color, haze, 13) : color;
        for (int i = -8; i < 8; i++)
        {
            int a = (ahead + i + WAYS) % WAYS, b = (a + 1) % WAYS;
            int32_t ax = fx_mul(sinLerp(a * (32768 / WAYS)), away), az = fx_mul(cosLerp(a * (32768 / WAYS)), away);
            int32_t bx = fx_mul(sinLerp(b * (32768 / WAYS)), away), bz = fx_mul(cosLerp(b * (32768 / WAYS)), away);
            int32_t low = -FX(1.4), left = fx_mul(tops[layer][a], away), right = fx_mul(tops[layer][b], away);
            if (left < -FX(0.3) && right < -FX(0.3))
                continue;
            int slope = right - left; // Az egyik oldal árnyékos
            rgb face = slope > FX(0.05) ? gfx_mix(near, 0, 4) : near;
            gfx_uv(TILE_PLAIN, 8, 8);
            glColor(haze);
            glVertex3v16(ax, low, az);
            glVertex3v16(bx, low, bz);
            glColor(face);
            glVertex3v16(bx, right, bz);
            glVertex3v16(ax, left, az);
            gfx_count++;
        }
    }
    glEnd();
}
