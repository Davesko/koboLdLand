#include "weapons.h"

#define GFX_LISTS
#include "parts.h"
#include "gfx.h"

#include <nds.h>

#include "fx.h"
#include "gear.h"
#include "paint.h"

// A modellek fél Box-egységben készülnek, így vékonyabb részek is kiférnek.
#define WOOD RGB15(27, 21, 15)
#define FIRE RGB15(31, 17, 3)
#define PALE RGB15(29, 27, 22)

static void box(int x, int y, int z, int w, int h, int d, int top, int tile, rgb tint)
{
    gfx_box(&(Box){ x, y, z, w, h, d, top, tile, tile, tile }, tint);
}

// Ugyanaz, elfordítva az aljánál. Szög: 32768 a teljes kör.
static void turned(int x, int y, int z, int ax, int az, int w, int h, int d, int top, int tile, rgb tint)
{
    glPushMatrix();
    glTranslatef32(x * UNIT, y * UNIT, z * UNIT);
    if (az)
        glRotateZi(az);
    if (ax)
        glRotateXi(ax);
    box(0, 0, 0, w, h, d, top, tile, tint);
    glPopMatrix(1);
}

// Rúd két pont között a fegyver y-z síkjában. Tizenhatod egységek, a half is.
static void rod(int y0, int z0, int y1, int z1, int half, int tile, rgb tint)
{
    int dy = y1 - y0, dz = z1 - z0, length = fx_length(dy * 64, dz * 64) / 64;
    glPushMatrix();
    glTranslatef32(0, y0 * UNIT / 16, z0 * UNIT / 16);
    glRotateXi(fx_heading(dz, dy));
    glScalef32(half * FX_ONE / 16, length * FX_ONE / 256, half * FX_ONE / 16);
    box(0, 0, 0, 1, 16, 1, 32, tile, tint);
    glPopMatrix(1);
}

static rgb heat(rgb base, rgb gem, const Grip *g) // A töltés átszínezi az élét
{
    return g->ready ? WHITE : gfx_mix(base, gfx_mix(gem, FIRE, 12), g->pull * 22 / GRIP_PULL);
}

// Az erő gyűlik a fegyver végén: két kis kő kering, felvillanáskor kinyílik.
static void aura(const Grip *grip, int y, int wide, rgb gem, int frame)
{
    if (grip->pull < 8)
        return;
    int size = grip->ready ? 3 : 1 + grip->pull / 16;
    gfx_glow(true);
    glPushMatrix();
    glTranslatef32(0, y * UNIT, 0);
    glRotateYi((frame * (300 + grip->pull * 20)) & 32767);
    for (int s = -1; s <= 1; s += 2)
        box(s * (wide + 3), s * 3, 0, size, size * 2 + 1, size, 0, TILE_GEM, grip->ready ? WHITE : gem);
    glPopMatrix(1);
    gfx_glow(false);
}

// --- Fajtánként --------------------------------------------------------------

// Tekercsek a markolaton.
static void wraps(int y, int count, int step, int w, int d, rgb tint)
{
    for (int i = 0; i <= count; i++)
        box(0, y + i * (step + 1), 0, w - 1, 1, d, 32, TILE_LEATHER, tint);
}

static void sword(const Gear *g, const Grip *grip)
{
    int more = g->size * 2, wide = 3 + (g->shape & 1);
    box(0, -10, 0, 2, 4, 2, 22, TILE_PLATE, g->cuff ? g->gem : g->trim);
    box(0, -6, 0, 1, 12, 2, 32, TILE_LEATHER, g->gem);
    wraps(-4, 2, 2, 3, 3, gfx_mix(g->gem, 0, 12));
    box(0, 5, 0, 2, 3, 8 + more / 2, 32, TILE_PLATE, g->trim);
    for (int s = -1; s <= 1; s += 2) // A keresztvas gombjai
        box(0, 4, s * (8 + more / 2), 3, 5, 2, 24, TILE_PLATE, gfx_mix(g->trim, WHITE, 7));
    box(0, 4, 0, 3, 5, 3, 28, TILE_ENGRAVED, g->trim);
    if (g->spikes)
        for (int s = -1; s <= 1; s += 2)
            box(0, 7, s * (7 + more / 2), 1, 5, 2, 8, TILE_BLADE, g->trim);
    gfx_glow(g->glow || grip->pull > 16);
    rgb steel = heat(g->glow ? g->trim : g->main, g->gem, grip);
    box(0, 8, 0, 2, 26 + more, wide, 28, TILE_BLADE, steel);
    box(0, 34 + more, 0, 2, 8, wide * 28 / 32 + 1, 0, TILE_BLADE, steel);
    if (g->shape > 2) // Vércsatorna
        box(0, 10, 0, 3, 18 + more, 1, 16, TILE_PLAIN, g->gem);
}

static void axe(const Gear *g, const Grip *grip)
{
    int more = g->size;
    box(0, -12, 0, 2, 46, 2, 30, TILE_LOG, WHITE);
    box(0, -5, 0, 3, 9, 3, 32, TILE_LEATHER, g->trim);
    box(0, 23, 0, 3, 11, 3, 30, TILE_PLATE, g->trim);
    box(0, -14, 0, 3, 4, 3, 24, TILE_PLATE, g->trim); // Nyélvég
    wraps(18, 2, 1, 3, 3, gfx_mix(g->trim, 0, 10));
    for (int s = -1; s <= 1; s += 2)
        box(s * 3, 27, 0, 1, 2, 1, 24, TILE_PLATE, WHITE); // Szegecs
    gfx_glow(g->glow || grip->pull > 16);
    rgb steel = heat(g->glow ? g->trim : g->main, g->gem, grip);
    turned(0, 28, 2, 8192, 0, 1, 11 + more, 5, 76, TILE_BLADE, steel);
    if (g->shape & 1) // Kétélű
        turned(0, 28, -2, -8192, 0, 1, 10 + more, 5, 70, TILE_BLADE, steel);
    else
        turned(0, 28, -2, -8192, 0, 2, 6, 2, 0, TILE_BLADE, steel);
    if (g->spikes)
        box(0, 34, 0, 1, 6 + more, 2, 0, TILE_BLADE, g->trim);
}

static void mace(const Gear *g, const Grip *grip)
{
    int half = 5 + g->size / 2;
    box(0, -11, 0, 2, 36, 2, 32, TILE_LOG, WHITE);
    box(0, -5, 0, 3, 9, 3, 32, TILE_LEATHER, g->trim);
    box(0, 20, 0, 4, 3, 4, 32, TILE_PLATE, g->trim);
    box(0, -13, 0, 3, 4, 3, 24, TILE_PLATE, g->trim);
    wraps(-3, 2, 2, 4, 4, gfx_mix(g->trim, 0, 11));
    box(0, 28, 0, half + 1, 2, half + 1, 32, TILE_RIVET, g->trim); // Vaspánt a fején
    gfx_glow(grip->pull > 16);
    box(0, 23, 0, half, 12, half, 28, g->tile, heat(g->main, g->gem, grip));
    box(0, 35, 0, 2, 5, 2, 0, TILE_BLADE, g->trim);
    for (int k = 0; k < 4 && g->spikes; k++) // Tüskék körben
    {
        glPushMatrix();
        glTranslatef32(0, 29 * UNIT, 0);
        glRotateYi(k * 8192);
        glRotateXi(8192);
        box(0, half - 1, 0, 2, 5 + g->spikes, 2, 0, TILE_BLADE, g->trim);
        glPopMatrix(1);
    }
}

static void dagger(const Gear *g, const Grip *grip)
{
    int more = g->size;
    box(0, -8, 0, 2, 3, 2, 20, TILE_PLATE, g->gem);
    box(0, -5, 0, 1, 10, 2, 32, TILE_LEATHER, g->gem);
    box(0, 4, 0, 2, 2, 5 + (more & 1), 32, TILE_PLATE, g->trim);
    wraps(-4, 2, 2, 2, 3, gfx_mix(g->gem, 0, 12));
    for (int s = -1; s <= 1; s += 2)
        turned(0, 5, s * (4 + (more & 1)), s * 2600, 0, 1, 4, 1, 10, TILE_PLATE, g->trim); // Fölhajló vas
    gfx_glow(g->glow || grip->pull > 16);
    rgb steel = heat(g->main, g->gem, grip);
    box(0, 6, 0, 1, 9 + more, 3, 26, TILE_BLADE, steel);
    if (g->shape & 1) // Ívelt hegy
        turned(0, 15 + more, 0, 2200, 0, 1, 9, 2, 0, TILE_BLADE, steel);
    else
        box(0, 15 + more, 0, 1, 7, 2, 0, TILE_BLADE, steel);
}

static void bow(const Gear *g, const Grip *grip, bool line)
{
    // Tizenhatodban. A karjai a húzástól hátrahajlanak és összébb jönnek.
    int bend = grip->pull * 16 * 5 / GRIP_PULL, tip = (30 + g->size) * 16 - bend, back = -6 * 16;
    int nock = -(6 * 16 + grip->pull * 20 * 16 / GRIP_PULL);
    rgb wood = line ? RGB15(28, 23, 17) : heat(g->trim, g->gem, grip);
    box(0, -6, 0, 2, 12, 2, 32, TILE_LEATHER, g->gem);
    for (int s = -1; s <= 1; s += 2)
        box(0, s * 6 - 1, 0, 3, 2, 3, 32, TILE_PLATE, g->main); // Gyűrűk a markolat két végén
    gfx_glow(g->glow || grip->pull > 24);
    for (int s = -1; s <= 1; s += 2)
    {
        rod(s * 5 * 16, 0, s * (18 * 16 - bend / 3), 24 - bend / 2, 30, TILE_STEM, wood);
        rod(s * (18 * 16 - bend / 3), 24 - bend / 2, s * tip, back - bend, 20, TILE_STEM, wood);
    }
    gfx_glow(true);
    for (int s = -1; s <= 1; s += 2)
    {
        rod(s * tip, back - bend, s * (tip + 44), back - bend + 28, 22, TILE_BLADE, g->main); // A karja vége
        rod(s * tip, back - bend, 0, grip->pull ? nock : back, 7, TILE_PLAIN, grip->ready ? WHITE : RGB15(29, 28, 24));
    }
    gfx_glow(false);
    if (line) // Ruhaszárító: zoknik a húron
        for (int s = -1; s <= 1; s += 2)
            box(0, s * 12 - 8, (back - bend) / 16, 1, 9, 3, 28, TILE_CLOTH, s < 0 ? RGB15(28, 9, 9) : RGB15(9, 17, 28));
    if (!grip->pull)
        return;
    // A vessző a húron ül, a hegye a markolat előtt.
    int point = nock + 32 * 16;
    rod(0, nock, 0, point, 9, TILE_LOG, WHITE);
    for (int s = -1; s <= 1; s += 2)
        rod(s * 14, nock + 16, 0, nock + 96, 14, TILE_STRANDS, g->gem);
    gfx_glow(true);
    int tipped = grip->ready ? 4 : 2 + grip->pull / 16;
    turned(0, 0, point / 16, 8192, 0, tipped, tipped * 3, tipped, 0, TILE_BLADE, heat(g->main, g->gem, grip));
    gfx_glow(false);
}

static void crossbow(const Gear *g, const Grip *grip, bool goose)
{
    // A -z van fölül, mert előre fordítva a z lefelé néz.
    int bend = grip->pull * 5 / GRIP_PULL, string = 14 - grip->pull * 12 / GRIP_PULL, wide = 15 + g->size;
    box(0, -14, 1, 2, 10, 4, 26, TILE_LOG, WHITE);
    box(0, -5, 0, 2, 27, 2, 32, goose ? TILE_STRANDS : TILE_LOG, WHITE);
    box(0, -2, 4, 1, 2, 3, 32, TILE_PLATE, g->trim); // Ravasz
    gfx_glow(grip->pull > 24);
    for (int s = -1; s <= 1; s += 2)
        turned(0, 19, -2, 0, s * (-8192 - 900 - bend * 260), 2, wide, 2, 18, goose ? TILE_STRANDS : TILE_PLATE,
               goose ? WHITE : heat(g->trim, g->gem, grip));
    gfx_glow(true);
    int tip = 16 - bend; // Ahová a karok vége ér
    for (int s = -1; s <= 1; s += 2)
    {
        glPushMatrix();
        glTranslatef32(0, string * UNIT, -3 * UNIT);
        glRotateZi(-fx_heading(s * wide * 64, (tip - string) * 64));
        glScalef32(FX_ONE / 2, FX_ONE, FX_ONE / 2);
        box(0, 0, 0, 1, fx_length(wide * 64, (tip - string) * 64) / 64, 1, 32, TILE_PLAIN, RGB15(29, 28, 24));
        glPopMatrix(1);
    }
    gfx_glow(false);
    if (goose)
    {
        box(0, 20, -3, 2, 14, 2, 28, TILE_STRANDS, WHITE);
        box(0, 33, -4, 4, 8, 4, 26, TILE_STRANDS, WHITE);
        for (int s = -1; s <= 1; s += 2)
            box(s * 4, 36, -5, 1, 2, 1, 32, TILE_PLAIN, RGB15(3, 3, 4));
        // A csőre a húzással kinyílik.
        turned(0, 40, -5, -grip->pull * 70, 0, 3, 7, 1, 14, TILE_PLAIN, FIRE);
        turned(0, 40, -3, grip->pull * 70, 0, 3, 6, 1, 14, TILE_PLAIN, RGB15(27, 13, 3));
        return;
    }
    if (!grip->loosed)
    {
        gfx_glow(grip->pull > 8);
        box(0, string, -4, 1, 18, 1, 32, TILE_LOG, WHITE);
        box(0, string + 18, -4, 2, 6, 2, 0, TILE_BLADE, heat(g->main, g->gem, grip));
    }
}

static void staff(const Gear *g, const Grip *grip, int frame)
{
    box(0, -19, 0, 2, 62, 2, 30, TILE_LOG, WHITE);
    box(0, -5, 0, 3, 10, 3, 32, TILE_LEATHER, g->trim);
    box(0, -21, 0, 3, 5, 3, 26, TILE_PLATE, g->trim);
    wraps(24, 2, 4, 3, 3, gfx_mix(g->trim, 0, 6));
    turned(3, 38, 0, 0, 16384 + 900, 1, 9, 1, 28, TILE_LEATHER, g->trim); // Zsinóron lógó dísz
    box(4, 26, 0, 2, 4, 1, 10, TILE_STRANDS, g->gem);
    box(0, 40, 0, 3 + g->shape / 2, 4, 3 + g->shape / 2, 44, TILE_PLATE, g->trim);
    for (int s = -1; s <= 1; s += 2) // Karmok a kő körül
    {
        turned(0, 43, s * 4, s * 1500, 0, 1, 9 + g->size, 2, 16, TILE_STEM, g->trim);
        turned(s * 4, 43, 0, 0, s * -1500, 2, 9 + g->size, 1, 16, TILE_STEM, g->trim);
    }
    gfx_glow(true);
    int grow = grip->pull * 3 / GRIP_PULL, float_by = sinLerp((frame * 300) & 32767) / 2100;
    box(0, 45 + float_by, 0, 3 + grow, 9 + g->size + grow * 2, 3 + grow, 6, TILE_GEM, grip->ready ? WHITE : g->gem);
}

static void wand(const Gear *g, const Grip *grip)
{
    box(0, -7, 0, 2, 9, 2, 26, TILE_LEATHER, g->trim);
    box(0, 2, 0, 1, 18, 1, 32, TILE_LOG, WHITE);
    box(0, 18, 0, 2, 3, 2, 44, TILE_PLATE, g->trim);
    box(0, -9, 0, 3, 3, 3, 22, TILE_PLATE, g->trim);
    box(0, 2, 0, 3, 2, 3, 26, TILE_ENGRAVED, g->trim);
    for (int k = 0; k < 2; k++) // Rátekeredő inda
        turned(k ? 1 : -1, 6 + k * 6, 1, 0, k ? 4200 : -4200, 1, 5, 1, 24, TILE_STEM, gfx_mix(g->gem, WOOD, 16));
    gfx_glow(true);
    int grow = grip->pull * 3 / GRIP_PULL;
    box(0, 21, 0, 2 + grow, 7 + g->size + grow * 2, 2 + grow, 8, TILE_GEM, grip->ready ? WHITE : g->gem);
}

static void spear(const Gear *g, const Grip *grip)
{
    box(0, -19, 0, 2, 58, 2, 32, TILE_LOG, WHITE);
    box(0, -4, 0, 3, 8, 3, 32, TILE_LEATHER, g->trim);
    box(0, 36, 0, 3, 5, 3, 24, TILE_PLATE, g->trim);
    if (g->cuff) // Szalag
        turned(0, 37, -2, -11000, 0, 1, 12, 2, 40, TILE_CLOTH, g->gem);
    if (g->spikes)
        for (int s = -1; s <= 1; s += 2)
            turned(0, 39, s * 2, s * 4500, 0, 1, 9, 2, 0, TILE_BLADE, g->trim);
    gfx_glow(g->glow || grip->pull > 16);
    rgb steel = heat(g->main, g->gem, grip);
    box(0, 41, 0, 1, 5, 2, 64, TILE_BLADE, steel);
    box(0, 46, 0, 2, 13 + g->size * 2, 4, 0, TILE_BLADE, steel);
}

static void hammer(const Gear *g, const Grip *grip)
{
    int more = g->size, long_by = 11 + more;
    box(0, -14, 0, 2, 50, 2, 32, TILE_LOG, WHITE);
    box(0, -12, 0, 3, 16, 3, 32, TILE_LEATHER, g->trim);
    gfx_glow(grip->pull > 16);
    rgb steel = heat(g->main, g->gem, grip);
    box(0, 27, 0, 6 + more / 2, 13, long_by - 2, 32, g->tile, steel);
    gfx_glow(false);
    for (int s = -1; s <= 1; s += 2)
        box(0, 26, s * long_by, 7 + more / 2, 15, 3, 32, TILE_PLATE, g->trim);
    gfx_glow(true);
    box(0, 40, 0, 3, 5, 3, 0, TILE_GEM, g->gem);
}

static void totem(const Gear *g, const Grip *grip, int frame)
{
    box(0, -19, 0, 3, 48, 3, 32, TILE_LOG, WHITE);
    box(0, 27, 0, 6, 13, 6, 30, TILE_LOG, gfx_mix(WHITE, g->trim, 14)); // Faragott arc
    box(0, 39, 0, 8 + g->size, 3, 5, 26, TILE_LOG, g->trim);
    for (int s = -1; s <= 1; s += 2)
        turned(s * 6, 40, 0, 0, s * -4200, 2, 10, 2, 8, TILE_STEM, PALE);
    gfx_glow(true);
    rgb eyes = grip->ready ? WHITE : gfx_mix(g->gem, FIRE, grip->pull / 2);
    for (int s = -1; s <= 1; s += 2)
        box(s * 3, 33, 6, 1 + grip->pull / 20, 3, 1, 26, TILE_PLAIN, eyes);
    box(0, 42 + sinLerp((frame * 300) & 32767) / 2100, 0, 3 + grip->pull / 12, 9 + grip->pull / 6, 3 + grip->pull / 12, 6,
        TILE_GEM, eyes);
}

static void chakram(const Gear *g, const Grip *grip)
{
    if (grip->loosed)
        return;
    // A peremén fogja, a gyűrű közepe a keze fölött van.
    rgb steel = heat(g->main, g->gem, grip);
    box(0, -3, 0, 2, 5, 5, 32, TILE_LEATHER, g->gem);
    gfx_glow(g->glow || grip->pull > 16);
    glPushMatrix();
    glTranslatef32(0, 12 * UNIT, 0);
    for (int k = 0; k < 8; k++)
    {
        glPushMatrix();
        glRotateXi(k * 4096);
        box(0, 11, 0, 1, 3, 6, 32, TILE_BLADE, k & 1 ? g->trim : steel);
        if (k & 1)
            turned(0, 13, 2, -3500, 0, 1, 8 + g->size, 2, 0, TILE_BLADE, steel);
        glPopMatrix(1);
    }
    glPopMatrix(1);
}

static void orb(const Gear *g, const Grip *grip, int frame)
{
    if (grip->loosed)
        return;
    int grow = grip->pull * 4 / GRIP_PULL, half = 6 + g->size / 2 + grow;
    int lift = 8 + sinLerp((frame * 260) & 32767) / 1400;
    glPushMatrix();
    glTranslatef32(0, (lift + half) * UNIT, 0);
    glRotateYi((frame * (120 + grip->pull * 24)) & 32767);
    glRotateZi(1500);
    gfx_glow(true);
    rgb gem = grip->ready ? WHITE : g->gem;
    box(0, 0, 0, half, half, half, 14, TILE_GEM, gem);
    glRotateXi(16384);
    box(0, 0, 0, half, half, half, 14, TILE_GEM, gem);
    gfx_glow(false);
    box(0, -1, 0, half + 3, 2, half + 3, 32, TILE_PLATE, g->trim); // Gyűrű
    glPopMatrix(1);
}

// --- Az egyedi fegyverek -----------------------------------------------------

static bool special(int id, const Gear *g, const Grip *grip, int frame)
{
    bool hot = grip->pull > 16;
    switch (id)
    {
        case ITEM_STOOL: // Az egyik lábánál fogja
            for (int k = 0; k < 4; k++)
                turned(k & 1 ? 9 : 0, k ? 4 : -10, k & 2 ? 9 : 0, 0, 0, 2, k ? 18 : 32, 2, 32, TILE_LOG, WHITE);
            box(4, 10, 5, 5, 2, 6, 32, TILE_LOG, WOOD);
            gfx_glow(hot);
            box(4, 22, 4, 9, 4, 9, 32, TILE_LOG, heat(WOOD, FIRE, grip));
            box(4, 26, 4, 8, 3, 8, 26, TILE_LEATHER, RGB15(28, 8, 8));
            return true;
        case ITEM_CORKSCREW:
            box(0, -19, 0, 2, 40, 2, 32, TILE_LOG, WHITE);
            box(0, -20, 0, 3, 4, 9, 30, TILE_LOG, RGB15(26, 12, 7)); // Keresztfa
            box(0, 20, 0, 3, 3, 3, 28, TILE_PLATE, g->trim);
            gfx_glow(hot);
            for (int k = 0; k < 8; k++) // Csavarmenet, töltéskor pörög
            {
                glPushMatrix();
                glRotateYi((k * 8192 + frame * grip->pull * 40) & 32767);
                box(3, 23 + k * 3, 0, 1, 4, 3, 28, TILE_BLADE, heat(g->main, g->gem, grip));
                glPopMatrix(1);
            }
            box(0, 47, 0, 2, 9, 2, 0, TILE_BLADE, heat(g->main, g->gem, grip));
            return true;
        case ITEM_LAST_MATCH:
            box(0, -8, 0, 1, 32, 1, 32, TILE_PLAIN, PALE);
            box(0, 22, 0, 2, 6, 2, 26, TILE_PLAIN, RGB15(26, 5, 5));
            gfx_glow(true);
            {
                int flame = 7 + grip->pull / 4 + (sinLerp((frame * 1700) & 32767) >> 11);
                box(0, 26, 0, 3 + grip->pull / 11, flame, 3 + grip->pull / 11, 0, TILE_PLAIN, grip->ready ? WHITE : FIRE);
                box(0, 26, 0, 1 + grip->pull / 11, flame / 2, 4 + grip->pull / 11, 0, TILE_PLAIN, RGB15(31, 28, 8));
            }
            return true;
        case ITEM_HARMONICA: // Kézben tartja, a hangjegyek töltéskor kijönnek belőle
            box(0, 2, 0, 11, 3, 4, 32, TILE_PLATE, g->main);
            box(0, 5, 0, 10, 2, 3, 32, TILE_LOG, RGB15(26, 10, 6));
            box(0, 7, 0, 11, 3, 4, 32, TILE_PLATE, g->main);
            gfx_glow(true);
            for (int s = -1; s <= 1; s += 2) // Víz csöpög belőle, töltéskor fölfelé
                box(s * 5, 10 + grip->pull * (2 + s) / 8, 0, 1 + grip->pull / 12, 4 + grip->pull / 10, 1 + grip->pull / 12, 0,
                    TILE_GEM, grip->ready ? WHITE : RGB15(9, 21, 31));
            return true;
        case ITEM_LADLE:
            box(0, -19, 0, 2, 56, 1, 32, TILE_PLATE, g->main);
            box(0, -20, 0, 2, 4, 3, 26, TILE_PLATE, g->trim);
            box(0, 35, 6, 6, 9, 7, 42, TILE_PLATE, g->main);
            gfx_glow(true); // A leves töltéskor felforr
            box(0, 43, 6, 7, 2 + grip->pull / 6, 8, 32 - grip->pull / 3, TILE_PLAIN, grip->ready ? WHITE : RGB15(29, 16, 4));
            return true;
        case ITEM_LAST_CALL:
            box(0, -19, 0, 2, 58, 2, 32, TILE_LOG, WHITE);
            box(0, 38, 0, 6, 2, 6, 32, TILE_LOG, WOOD);
            gfx_glow(true);
            box(0, 40, 0, 5, 11, 5, 34, TILE_PLAIN, RGB15(30, 19, 3));
            gfx_glow(hot);
            box(0, 51, 0, 6, 4 + grip->pull / 5, 6, 26, TILE_PLAIN, WHITE); // A hab feljön
            gfx_glow(false);
            box(0, 42, 7, 1, 7, 2, 32, TILE_PLATE, g->trim);
            return true;
        case ITEM_BOTTLE:
            box(0, -9, 0, 2, 13, 2, 32, TILE_PLAIN, RGB15(6, 20, 8));
            box(0, -11, 0, 3, 3, 3, 32, TILE_PLAIN, RGB15(5, 16, 7));
            gfx_glow(hot);
            box(0, 4, 0, 3, 3, 3, 52, TILE_PLAIN, RGB15(7, 23, 9));
            for (int s = -1; s <= 1; s += 2) // Törött szélek
            {
                box(s * 3, 7, s, 2, 9 + s * 3, 3, 0, TILE_GEM, heat(RGB15(9, 28, 12), g->gem, grip));
                box(-s, 7, s * 3, 3, 7 + s, 2, 0, TILE_GEM, heat(RGB15(9, 28, 12), g->gem, grip));
            }
            return true;
        case ITEM_TRAY:
            if (grip->loosed)
                return true;
            gfx_glow(hot);
            glPushMatrix();
            glTranslatef32(0, 11 * UNIT, 0);
            for (int k = 0; k < 2; k++) // Két elforgatott lap: nyolcszög
            {
                glRotateXi(4096);
                box(0, -11, 0, 1, 22, 11, 32, TILE_PLATE, heat(g->main, g->gem, grip));
            }
            gfx_glow(false);
            box(0, -5, 0, 2, 10, 5, 32, TILE_ENGRAVED, g->trim);
            glPopMatrix(1);
            return true;
        case ITEM_PIANO_LEG:
            box(0, -14, 0, 2, 22, 2, 60, TILE_LOG, RGB15(14, 9, 8));
            box(0, 8, 0, 4, 3, 4, 32, TILE_PLATE, g->trim);
            box(0, 11, 0, 4, 18, 4, 54, TILE_LOG, RGB15(14, 9, 8));
            box(0, 29, 0, 8, 3, 8, 32, TILE_PLATE, g->trim);
            gfx_glow(hot);
            box(0, 32, 0, 9, 11, 9, 32, TILE_LOG, heat(RGB15(12, 8, 7), g->gem, grip));
            gfx_glow(false);
            for (int k = -1; k <= 1; k++) // Rajta maradt billentyűk
                box(k * 5, 33, 9, 2, 9, 1, 32, TILE_PLAIN, k ? WHITE : RGB15(4, 4, 5));
            return true;
        case ITEM_STAMP:
            box(0, -10, 0, 2, 30, 2, 32, TILE_LOG, RGB15(26, 11, 7));
            box(0, -13, 0, 4, 5, 4, 24, TILE_LOG, RGB15(26, 11, 7));
            box(0, 18, 0, 5, 5, 5, 48, TILE_PLATE, g->trim);
            box(0, 23, 0, 8, 7, 8, 32, TILE_LOG, RGB15(22, 10, 6));
            gfx_glow(true);
            box(0, 30, 0, 7, 3, 7, 32, TILE_CHECKS, heat(RGB15(28, 5, 8), FIRE, grip)); // A tinta
            return true;
        default:
            return false;
    }
}

// A rúnafegyverek kövei a markolat fölött, a legendásoknak saját dísze van.
static void runes(int id, const Gear *g, int reach)
{
    gfx_glow(true);
    for (int s = -1; s <= 1; s += 2)
        box(s * 3, 5, 0, 1, 7, 2, 6, TILE_GEM, g->gem);
    switch (id)
    {
        case ITEM_GLACIER:
            for (int s = -1; s <= 1; s += 2)
                turned(s * 4, reach - 14, 0, 0, s * -2600, 3, 18, 3, 0, TILE_GEM, g->gem);
            break;
        case ITEM_QUAKE:
            for (int s = -1; s <= 1; s += 2)
                box(0, reach - 14, s * 15, 5, 13, 3, 22, TILE_RIBS, g->gem);
            break;
        case ITEM_COMET:
            for (int s = -1; s <= 1; s += 2)
                box(0, s * 19 - 4, 2, 3, 9, 3, 8, TILE_GEM, g->gem);
            break;
        case ITEM_SUNEDGE:
            box(0, 9, 0, 3, 27, 1, 12, TILE_PLAIN, RGB15(31, 26, 6));
            break;
        case ITEM_ORBIT:
            box(0, 8, 0, 3, 8, 3, 0, TILE_GEM, g->gem);
            break;
        default:
            break;
    }
}

void weapon_draw(const Item *item, const Grip *grip, int frame)
{
    // Hol a fegyver vége, fél egységben: ott gyűlik a fény.
    static const uint8_t reach[] = {
        [KIND_SWORD] = 40, [KIND_AXE] = 30, [KIND_BOW] = 0, [KIND_DAGGER] = 20, [KIND_STAFF] = 50, [KIND_WAND] = 26,
        [KIND_MACE] = 30, [KIND_SPEAR] = 54, [KIND_CROSSBOW] = 22, [KIND_ORB] = 16, [KIND_TOTEM] = 44, [KIND_CHAKRAM] = 12,
        [KIND_HAMMER] = 34,
    };
    const ItemDef *def = content_item(item->base_id);
    if (!def || def->slot != SLOT_WEAPON)
        return;
    Gear g = gear_of(item);
    int id = item->base_id, end = reach[def->kind];
    if (grip->stowed && (def->kind == KIND_ORB || def->kind == KIND_DAGGER || def->kind == KIND_WAND))
        end = 20;

    // Az egykezesek és az íjak nagyobbak, hogy a koboldhoz képest is mutassanak.
    bool light = def->kind == KIND_SWORD || def->kind == KIND_AXE || def->kind == KIND_MACE || def->kind == KIND_DAGGER
                 || def->kind == KIND_WAND || def->kind == KIND_CROSSBOW || def->kind == KIND_BOW;
    int scale = light ? FX_ONE * 5 / 8 : FX_ONE / 2;
    glPushMatrix();
    glScalef32(scale, scale, scale);
    if (!special(id, &g, grip, frame))
        switch (def->kind)
        {
            case KIND_SWORD: sword(&g, grip); break;
            case KIND_AXE: axe(&g, grip); break;
            case KIND_MACE: mace(&g, grip); break;
            case KIND_DAGGER: dagger(&g, grip); break;
            case KIND_BOW: bow(&g, grip, id == ITEM_CLOTHESLINE); break;
            case KIND_CROSSBOW: crossbow(&g, grip, id == ITEM_GOOSE_NECK); break;
            case KIND_STAFF: staff(&g, grip, frame); break;
            case KIND_WAND: wand(&g, grip); break;
            case KIND_SPEAR: spear(&g, grip); break;
            case KIND_HAMMER: hammer(&g, grip); break;
            case KIND_TOTEM: totem(&g, grip, frame); break;
            case KIND_CHAKRAM: chakram(&g, grip); break;
            case KIND_ORB: orb(&g, grip, frame); break;
            default: break;
        }
    int knack = item_knack(item); // Az elemes készített fegyver is izzik
    if (((id >= ITEM_RIME && id <= ITEM_QUAKE) || item_calling(id) || (knack >= KNACK_FIRE && knack <= KNACK_VENOM)) && !(grip->loosed && (def->kind == KIND_CHAKRAM || def->kind == KIND_ORB)))
        runes(id, &g, end);
    aura(grip, end, def->kind == KIND_HAMMER || def->kind == KIND_ORB || def->kind == KIND_CHAKRAM ? 13 : 6, g.gem, frame);
    gfx_glow(false);
    glPopMatrix(1);
}

// --- Bal kéz -----------------------------------------------------------------

static void shield(const Item *item)
{
    // Kívül a +x oldala látszik, az a festhető eleje.
    static const int8_t faces[5] = { FACE_LEFT, FACE_FRONT, FACE_RIGHT, FACE_BACK, FACE_EXTRA };
    Gear g = gear_of(item);
    int round = g.shape % 3;
    bool forged = item->base_id >= ITEM_BRASS_SHIELD && item->base_id <= ITEM_SUN_SHIELD;
    Box plate = { 3, -8 - g.size / 2, 0, 1, 17 + g.size, 8 + (round == 1), round == 2 ? 20 : 28,
                  g.emblem == EMBLEM_NONE ? TILE_SHIELD : g.tile, g.tile, g.tile };
    if (forged)
    {
        plate.d = 6 + g.size;
        plate.h = 14 + g.size * 3;
        plate.y = -(int)plate.h / 2;
        plate.top = item->base_id == ITEM_SUN_SHIELD ? 32 : 22;
        plate.side = g.tile;
    }
    else if (g.shape & 1)
        plate.side = TILE_SHIELD;
    glRotateYi(-3400); // Kifelé és kicsit előre néz
    box(1, -1, 0, 1, 2, 3, 32, TILE_LEATHER, g.trim); // Fogantyú a tenyerében
    gfx_box(&plate, g.main);
    gfx_paint_box(&plate, PAINT_SHIELD, faces);
    if (!forged) // Vasalt perem, sarkain szegecsekkel
    {
        int up = plate.d * plate.top / 32;
        box(3, plate.y - 1, 0, 2, 2, plate.d + 1, 32, TILE_PLATE, g.trim);
        box(3, plate.y + plate.h - 1, 0, 2, 2, up + 1, 32, TILE_PLATE, g.trim);
        for (int s = -1; s <= 1; s += 2)
            turned(3, plate.y, s * plate.d, -s * (plate.d - up) * 5215 / plate.h, 0, 2, plate.h, 1, 32, TILE_PLATE, g.trim);
    }
    if (forged)
    {
        box(3, plate.y, 0, 2, 2, plate.d, 32, TILE_PLATE, g.trim);
        box(3, plate.y + plate.h - 1, 0, 2, 2, plate.d * plate.top / 32, 32, TILE_PLATE, g.trim);
    }
    if (gfx_face_painted(PAINT_SHIELD, FACE_FRONT))
        return; // A címer teljes felülete látszódjon.
    box(4, -4, 0, 1, 8, 4, 30, TILE_ENGRAVED, gfx_mix(g.main, 0, 6)); // Dudor
    box(5, -2, 0, 1, 4, 2, 26, TILE_PLATE, g.trim);
    if (g.emblem == EMBLEM_GEM)
        box(6, -1, 0, 1, 2, 1, 26, TILE_PLAIN, g.gem);
    else if (g.emblem == EMBLEM_CROSS || g.emblem == EMBLEM_STRIPE)
        box(4, plate.y + 2, 0, 1, plate.h - 4, 1, 32, TILE_PLATE, g.trim);
    if (g.spikes)
        turned(5, 0, 0, 0, -8192, 1, 4 + g.spikes, 1, 0, TILE_BLADE, g.trim);
}

void weapon_offhand(const Item *item, int frame)
{
    const ItemDef *def = content_item(item->base_id);
    if (!def || def->slot != SLOT_OFFHAND)
        return;
    glPushMatrix();
    if (def->kind == KIND_SHIELD)
    {
        shield(item);
        glPopMatrix(1);
        return;
    }
    Gear g = gear_of(item);
    glScalef32(FX_ONE / 2, FX_ONE / 2, FX_ONE / 2);
    switch (item->base_id)
    {
        case ITEM_FLASK: // A nyakánál fogja, benne lötyög a lé
            box(0, -1, 0, 2, 8, 2, 32, TILE_PLAIN, RGB15(22, 28, 29));
            box(0, 7, 0, 3, 3, 3, 28, TILE_LOG, WOOD);
            box(0, -13, 0, 7, 12, 7, 10, TILE_PLAIN, RGB15(20, 27, 29));
            gfx_glow(true);
            box(0, -14, 0, 8, 6, 8, 24, TILE_GEM, g.gem);
            break;
        case ITEM_TABLET:
            box(0, -6, 5, 8, 20, 2, 30, TILE_ROCK, WHITE);
            gfx_glow(true);
            for (int k = 0; k < 3; k++)
                box(k & 1 ? 1 : -1, k * 5 - 2, 7, 4, 2, 1, 32, TILE_PLAIN, g.gem);
            break;
        case ITEM_SPOON:
            box(0, -10, 0, 1, 30, 2, 32, TILE_LOG, WHITE);
            box(0, 19, 0, 2, 5, 3, 64, TILE_LOG, WHITE);
            box(0, 24, 0, 3, 8, 6, 18, TILE_LOG, WHITE);
            break;
        case ITEM_POCKET_WATCH: // Láncon lóg, visszafelé jár a mutatója
            glTranslatef32(0, 6 * UNIT, 0);
            box(0, -10, 0, 1, 10, 1, 32, TILE_PLATE, g.trim);
            box(0, -22, 0, 7, 13, 2, 32, TILE_PLATE, g.trim);
            box(0, -20, 2, 5, 9, 1, 32, TILE_PLAIN, PALE);
            glTranslatef32(0, -16 * UNIT, 4 * UNIT);
            glRotateZi((frame * 60) & 32767);
            box(0, 0, 0, 1, 5, 1, 12, TILE_PLAIN, RGB15(4, 4, 6));
            break;
        default: // Talizmán: zsinóron lógó, izzó kő
            box(0, -8, 0, 1, 8, 1, 32, TILE_LEATHER, g.trim);
            box(0, -11, 0, 3 + g.size / 2, 3, 3 + g.size / 2, 26, TILE_PLATE, g.trim);
            gfx_glow(true);
            glTranslatef32(0, -11 * UNIT, 0);
            glRotateXi(16384);
            box(0, 0, 0, 3, 10 + g.size * 2, 3, 6, g.shape & 1 ? TILE_GEM : TILE_PLAIN, g.gem);
            break;
    }
    gfx_glow(false);
    glPopMatrix(1);
}
