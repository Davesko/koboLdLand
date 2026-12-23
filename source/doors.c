#include "doors.h"

#include <nds.h>
#include <stddef.h>

#include "gfx.h"
#include "story.h"
#include "world.h"

#define SEEN FX(21)

static int32_t middle(int cell) { return cell * FX_ONE + FX_ONE / 2; }

const Passage *doors_walked(int32_t x, int32_t z)
{
    const Passage *gate = near_gate(x >> 12, z >> 12);
    if (!gate || gate->kind == PASS_FERRY || gate->kind == PASS_HALL)
        return NULL;
    int32_t dx = x - middle(gate->x), dz = z - middle(gate->z);
    if (dx < -FX(0.65) || dx > FX(0.65))
        return NULL;
    // Bent délre van a kijárat, kint északra a ház fala vagy a portál.
    if (indoor(gate->z))
        return dz > FX(0.35) ? gate : NULL;
    int32_t from = gate->kind == PASS_DOOR || gate->kind == PASS_CAVE ? -FX(0.45) : -FX(0.9);
    return dz < from && dz > -FX(2) ? gate : NULL;
}

static void lit(int x, int y, int z, int w, int h, int d, int top, int tile, rgb color)
{
    gfx_glow(true);
    gfx_box(&(Box){ x, y, z, w, h, d, top, tile, tile, tile }, color);
    gfx_glow(false);
}

static void stone(int x, int y, int z, int w, int h, int d, int top, rgb color)
{
    gfx_box(&(Box){ x, y, z, w, h, d, top, TILE_ROCK, TILE_ROCK, TILE_ROCK }, color);
}

// Lefelé mutató, lebegő nyíl.
static void arrow(int y, int frame, rgb color)
{
    glPushMatrix();
    glTranslatef32(0, y * UNIT + sinLerp((frame * 260) & 32767) / 12, 0);
    glRotateYi((frame * 130) & 32767);
    glRotateXi(16384);
    lit(0, 0, 0, 7, 13, 7, 0, TILE_PLAIN, color);
    glPopMatrix(1);
}

static void dungeon_mouth(int frame)
{
    rgb rock = RGB15(18, 16, 20);
    for (int s = -1; s <= 1; s += 2)
    {
        stone(s * 34, -4, -30, 13, 70, 14, 22, rock);
        lit(s * 34, 66, -30, 4, 11, 4, 0, TILE_GEM, RGB15(25, 11, 31));
    }
    stone(0, 56, -30, 40, 16, 12, 26, rock);
    stone(0, -4, -46, 40, 60, 10, 30, RGB15(12, 11, 14));
    int beat = 11 + sinLerp((frame * 190) & 32767) * 4 / FX_ONE;
    lit(0, 0, -34, 20, 52, 1, 24, TILE_PLAIN, RGB15(beat + 5, 4, beat + 11));
}

void doors_draw(int32_t x, int32_t z, int frame)
{
    static const rgb gold = RGB15(31, 25, 7), shut = RGB15(14, 13, 15);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(3) | POLY_FOG);
    for (int i = 0; i < gate_count; i++)
    {
        const Passage *g = &gates[i];
        int32_t gx = middle(g->x), gz = middle(g->z), dx = gx - x, dz = gz - z;
        if (g->kind == PASS_FERRY || dx < -SEEN || dx > SEEN || dz < -SEEN || dz > SEEN
            || indoor(g->z) != indoor(z >> 12) || fx_length(dx, dz) > SEEN)
            continue;
        // Másik szoba kijárata nem látszhat át.
        if (indoor(g->z) && area_at(g->x, g->z).x != area_at(x >> 12, z >> 12).x)
            continue;
        bool open = story_open(g);
        glPushMatrix();
        gfx_translate(gx, world_height(gx, gz), gz);
        if (g->kind == PASS_HALL)
        {
            dungeon_mouth(frame);
            arrow(92, frame, open ? RGB15(25, 11, 31) : shut);
        }
        else
        {
            rgb color = !open ? shut : indoor(g->z) ? RGB15(14, 31, 17) : gold;
            // Lábtörlő a küszöb előtt, fölötte a nyíl.
            int step = indoor(g->z) ? 12 : g->kind == PASS_DOOR ? -8 : -14;
            lit(0, 0, step, 17, 1, 9, 32, TILE_PLAIN, gfx_mix(color, 0, 6 + (sinLerp((frame * 300) & 32767) >> 10)));
            if (g->kind == PASS_DOOR || g->kind == PASS_CAVE)
            {
                glTranslatef32(0, 0, step * UNIT);
                arrow(58, frame, color);
            }
        }
        glPopMatrix(1);
    }
}
