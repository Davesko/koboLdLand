#include "delve_draw.h"

#include "delve.h"
#include "floor_draw.h"
#include "world.h"

#define DANGER RGB15(31, 6, 3)
#define IRON   RGB15(17, 18, 22)
#define NEAR_BY FX(9) // Eddig rajzoljuk ki a csapdák lapjait

static void box(int x, int y, int z, int w, int h, int d, int top, int tile, rgb color)
{
    gfx_box(&(Box){ x, y, z, w, h, d, top, tile, tile, tile }, color);
}

// Négy mező széles rács a folyosóban. A boss kapuján koponya, a feladatén lakat.
static void bars(bool boss, int frame)
{
    for (int i = -3; i <= 3; i++)
        box(i * 18, -4, 0, 3, 88, 3, 26, TILE_PLATE, IRON);
    for (int k = 0; k < 2; k++)
        box(0, 22 + k * 36, 0, 62, 4, 4, 32, TILE_RIVET, IRON);
    gfx_glow(true);
    rgb light = gfx_mix(boss ? RGB15(31, 7, 5) : RGB15(31, 24, 6), WHITE, 5 + (sinLerp(frame * 260 & 32767) >> 10));
    for (int s = -1; s <= 1; s += 2)
        box(0, 34, s * 5, 9, 16, 2, boss ? 20 : 32, TILE_PLAIN, light);
    if (boss)
        for (int s = -1; s <= 1; s += 2)
            for (int e = -1; e <= 1; e += 2)
                box(e * 4, 42, s * 7, 2, 4, 1, 32, TILE_PLAIN, RGB15(3, 2, 3));
    gfx_glow(false);
}

static void cracked(int frame)
{
    for (int i = -1; i <= 1; i++)
        box(i * 42, -4, (i & 1) * 3, 23, 104 + i * 9, 13, 29, TILE_ROCK, RGB15(24, 21, 20));
    gfx_glow(true);
    rgb light = RGB15(31, 21, 6 + (sinLerp(frame * 200 & 32767) >> 10));
    static const int8_t cracks[6][4] = { { -12, 20, 2, 20 }, { -5, 38, 9, 2 }, { 4, 40, 2, 18 }, { 12, 56, 9, 2 }, { 20, 30, 2, 26 }, { -18, 14, 7, 2 } };
    for (int s = -1; s <= 1; s += 2)
        for (int k = 0; k < 6; k++)
            box(cracks[k][0], cracks[k][1], s * 18, cracks[k][2] / 2 + 1, cracks[k][3], 1, 32, TILE_PLAIN, light);
    gfx_glow(false);
}

static void chest(bool locked, int frame)
{
    rgb wood = locked ? RGB15(18, 12, 24) : RGB15(27, 18, 10);
    box(0, 0, 0, 19, 13, 12, 32, TILE_PLANKS, wood);
    box(0, 13, 0, 20, 9, 13, 22, TILE_PLANKS, gfx_mix(wood, WHITE, 4));
    for (int s = -1; s <= 1; s += 2)
        box(s * 13, 0, 0, 2, 22, 14, 24, TILE_PLATE, RGB15(28, 21, 7));
    gfx_glow(true);
    box(0, 9, 13, 4, 7, 1, 32, TILE_PLATE, locked ? RGB15(31, 9, 7) : RGB15(31, 27, 8));
    box(0, 34 + sinLerp(frame * 300 & 32767) * 3 / FX_ONE, 0, 3, 6, 3, 0, TILE_GEM, RGB15(31, 26, 9));
    gfx_glow(false);
}

// A kivezető tündér: gömbölyű, füstös szemű, csillagos pálcával.
static void fairy(int frame)
{
    int bob = 26 + sinLerp(frame * 260 & 32767) * 5 / FX_ONE;
    rgb skin = RGB15(13, 25, 12), dress = RGB15(27, 10, 24), gold = RGB15(31, 27, 9);
    glPolyFmt(FLOOR_FLAT(12, 52));
    floor_ring(0, 0, 0, 20 + (sinLerp(frame * 200 & 32767) >> 11), 40, RGB15(12, 31, 20));
    glPolyFmt(FLOOR_FLAT(26, 53));
    floor_ring(0, 0, 21, 24, 60, gold);
    glPolyFmt(FLOOR_SOLID);
    for (int s = -1; s <= 1; s += 2)
    {
        box(s * 4, bob, 0, 3, 7, 3, 32, TILE_PLAIN, skin);
        box(s * 11, bob + 13, 1, 3, 9, 3, 32, TILE_PLAIN, skin);
        box(s * 11, bob + 34, 0, 5, 4, 3, 18, TILE_PLAIN, skin); // Fülek
        box(s * 4, bob + 32, 9, 2, 3, 1, 32, TILE_PLAIN, RGB15(31, 13, 11));
        box(s * 4, bob + 34, 10, 3, 2, 1, 32, TILE_PLAIN, gfx_mix(skin, 0, 8)); // Nehéz szemhéj
    }
    box(0, bob + 5, 0, 12, 5, 9, 24, TILE_PLAIN, gfx_mix(dress, WHITE, 8));
    box(0, bob + 10, 0, 9, 15, 7, 24, TILE_PLAIN, dress);
    box(0, bob + 25, 0, 10, 16, 9, 26, TILE_PLAIN, skin);
    box(0, bob + 30, 10, 2, 3, 2, 26, TILE_PLAIN, gfx_mix(skin, 0, 5));
    box(0, bob + 40, -1, 11, 5, 10, 22, TILE_PLAIN, RGB15(31, 18, 8)); // Haj
    box(0, bob + 45, 0, 7, 3, 7, 34, TILE_PLATE, gold);
    box(14, bob + 14, 6, 1, 22, 1, 32, TILE_PLAIN, RGB15(20, 13, 7));
    gfx_glow(true);
    box(14, bob + 35, 6, 4, 9, 4, 0, TILE_GEM, gold);
    for (int s = -1; s <= 1; s += 2)
    {
        glPushMatrix();
        glTranslatef32(s * 6 * UNIT, (bob + 14) * UNIT, -8 * UNIT);
        glRotateYi(s * (2600 + sinLerp(frame * 2400 & 32767) * 2200 / FX_ONE));
        box(s * 13, 4, 0, 12, 20, 1, 12, TILE_PLAIN, RGB15(20, 30, 31));
        box(s * 9, -10, 0, 8, 13, 1, 14, TILE_PLAIN, RGB15(29, 22, 31));
        glPopMatrix(1);
    }
    gfx_glow(false);
}

static bool start(int32_t x, int32_t z, int32_t from_x, int32_t from_z)
{
    if (fx_beyond(x - from_x, z - from_z, gfx_sight) || !gfx_visible(x, z, FX(3)))
        return false;
    glPushMatrix();
    gfx_translate(x, world_height(x, z), z);
    return true;
}

// Egy lap képe a szélétől: jelzéskor vörösödik, ütéskor megjelenik, ami fáj.
static void trap_cell(int trap, int stage, int x, int z, int frame)
{
    int cx = x * 16 + 8, cz = z * 16 + 8;
    if (trap == TRAP_CRUMBLE)
    {
        glPolyFmt(FLOOR_FLAT(stage == 1 ? 14 : 29, 50));
        floor_area(cx - 8, cz - 8, cx + 8, cz + 8, 40, stage == 1 ? RGB15(27, 17, 8) : RGB15(2, 1, 3));
        return;
    }
    if (stage == 1)
    {
        glPolyFmt(FLOOR_FLAT(trap == TRAP_JETS ? 20 : 13, 50));
        floor_area(cx - 7, cz - 7, cx + 7, cz + 7, 40, trap == TRAP_JETS ? RGB15(31, 18, 3) : DANGER);
        return;
    }
    glPushMatrix();
    glTranslatef32(cx * FLOOR_STEP, 0, cz * FLOOR_STEP);
    if (trap == TRAP_JETS)
    {
        glPolyFmt(FLOOR_FLAT(24, 51));
        box(0, 0, 0, 11, 52 + (frame * 7 + x * 13 + z * 5) % 17, 11, 6, TILE_FLAME, RGB15(31, 22, 9));
    }
    else
    {
        glPolyFmt(FLOOR_SOLID);
        box((x & 1) * 6 - 3, -2, (z & 1) * 6 - 3, 6, 34, 6, 0, TILE_BLADE, RGB15(25, 26, 29));
    }
    glPopMatrix(1);
}

static void barrel(int hall, int room, int clock, int frame)
{
    const DelveRoom *r = delve_room(hall, room);
    bool wide = r->w > r->h, low = !(clock >> 8 & 1);
    int half = (wide ? r->h : r->w) * 8, along = (wide ? r->w : r->h) * 8, at = trap_barrel(hall, room, clock) - along;
    int from = low ? -half : 0, to = low ? 0 : half;
    // Az a fél, amelyiken most gurul, végig jelezve van.
    glPolyFmt(FLOOR_FLAT(9, 50));
    if (wide)
        floor_area(-along, from, along, to, 40, DANGER);
    else
        floor_area(from, -along, to, along, 40, DANGER);
    glPolyFmt(FLOOR_SOLID);
    glPushMatrix();
    glTranslatef32((wide ? at : (from + to) / 2) * FLOOR_STEP, 20 * UNIT, (wide ? (from + to) / 2 : at) * FLOOR_STEP);
    if (wide)
        glRotateYi(8192);
    glRotateXi(frame * 700 & 32767);
    box(0, -17, 0, half * 2 - 6, 34, 17, 32, TILE_PLANKS, RGB15(26, 17, 9));
    for (int s = -1; s <= 1; s += 2)
        box(s * half, -19, 0, 4, 38, 19, 32, TILE_PLATE, IRON);
    glPopMatrix(1);
}

static void trap_room(const HostPacket *v, int hall, int room, int32_t x, int32_t z, int frame)
{
    const DelveRoom *r = delve_room(hall, room);
    int cx, cz, clock = v->sequence;
    delve_center(hall, room, &cx, &cz);
    int32_t mid_x = cx * FX_ONE, mid_z = cz * FX_ONE;
    if (fx_beyond(mid_x - x, mid_z - z, gfx_sight + FX(6)))
        return;
    glPushMatrix();
    gfx_translate(mid_x, world_height(mid_x, mid_z), mid_z);
    if (r->extra == TRAP_BARREL)
        barrel(hall, room, clock, frame);
    else
        for (int k = 0; k < r->w * r->h; k++)
        {
            int a = hall * HALL_PITCH + r->x + k % r->w, b = HALL_TOP + r->z + k / r->w;
            int32_t px = a * FX_ONE + FX_ONE / 2, pz = b * FX_ONE + FX_ONE / 2;
            int stage = trap_stage(hall, room, clock, a, b);
            // A tüskéből minden második mezőn van, a lapja mindnek piros.
            if (!stage || fx_beyond(px - x, pz - z, NEAR_BY) || !gfx_visible(px, pz, FX(1)))
                continue;
            if (stage == 2 && r->extra == TRAP_SPIKES && (a + b) & 1)
                continue;
            trap_cell(r->extra, stage, a - cx, b - cz, frame);
        }
    glPopMatrix(1);
}

void delve_draw(const HostPacket *v, int32_t x, int32_t z, int frame)
{
    const DelveView *d = &v->live.delve;
    int hall = delve_hall(x >> 12, z >> 12);
    const DelveRoom *r;
    if (hall < 0 || d->hall != hall + 1)
        return;
    int at_x, at_z;
    if (delve_fairy(hall, &at_x, &at_z) && start(at_x * FX_ONE + FX_ONE / 2, at_z * FX_ONE + FX_ONE / 2, x, z))
    {
        glRotateYi(fx_heading(x - at_x * FX_ONE - FX_ONE / 2, z - at_z * FX_ONE - FX_ONE / 2)); // A közeledő felé fordul
        fairy(frame);
        glPopMatrix(1);
    }
    for (int i = 0; (r = delve_room(hall, i)); i++)
    {
        int cx, cz;
        if (r->key && !(d->open >> i & 1))
        {
            bool across;
            delve_gate(hall, i, &cx, &cz, &across);
            // A folyosó négy mező széles, a közepe két mező határa.
            if (start(cx * FX_ONE + (across ? 0 : FX_ONE / 2), cz * FX_ONE + (across ? FX_ONE / 2 : 0), x, z))
            {
                glPolyFmt(FLOOR_SOLID);
                if (!across)
                    glRotateYi(8192);
                if (r->key == DELVE_CRACK)
                    cracked(frame);
                else
                    bars(r->kind == DELVE_MAIN || r->kind == DELVE_MINI, frame);
                glPopMatrix(1);
            }
        }
        if (delve_has_chest(r) && !(d->looted >> i & 1))
        {
            delve_chest(hall, i, &cx, &cz);
            if (start(cx * FX_ONE + FX_ONE / 2, cz * FX_ONE + FX_ONE / 2, x, z))
            {
                glPolyFmt(FLOOR_SOLID);
                chest(r->kind != DELVE_SECRET && !(d->state[hall] & (DELVE_BOSSES | DELVE_WON)), frame);
                glPopMatrix(1);
            }
        }
        if (delve_trap(r))
            trap_room(v, hall, i, x, z, frame);
    }
}
