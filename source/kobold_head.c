// A kobold feje: arc, orr, szarv, fül, haj, szakáll és a fejfedők.


#define GFX_LISTS
#include "gfx.h"
#include "gear.h"
#include "kobold.h"
#include "paint.h"

static void box(int x, int y, int z, int w, int h, int d, int top, int tile, rgb tint)
{
    gfx_box(&(Box){ x, y, z, w, h, d, top, tile, tile, tile }, tint);
}

// A fejfedő festhető doboza. A rajz v0-v1 sora kerül rá, a teteje csak a legfelsőnek van.
static void shell_part(int x, int y, int z, int w, int h, int d, int top, int tile, rgb tint, int v0, int v1, bool cap)
{
    const int8_t faces[5] = { FACE_FRONT, FACE_LEFT, FACE_BACK, FACE_RIGHT, cap ? FACE_EXTRA : -1 };
    Box b = { x, y, z, w, h, d, top, tile, tile, tile };
    gfx_box(&b, tint);
    gfx_paint_part(&b, PAINT_HEAD, faces, 0, h, v0, v1);
}

static void shell(int x, int y, int z, int w, int h, int d, int top, int tile, rgb tint)
{
    shell_part(x, y, z, w, h, d, top, tile, tint, 0, 16, true);
}

// Csak festék egy már kirajzolt dobozra.
static void skin_part(int x, int y, int z, int w, int h, int d, int top, const int8_t faces[5], int from, int to, int v0, int v1)
{
    gfx_paint_part(&(Box){ x, y, z, w, h, d, top, 0, 0, 0 }, PAINT_HEAD, faces, from, to, v0, v1);
}
static const int8_t around[5] = { FACE_FRONT, FACE_LEFT, FACE_BACK, FACE_RIGHT, -1 };
static const int8_t only_top[5] = { -1, -1, -1, -1, FACE_EXTRA };
static const int8_t all_top[5] = { FACE_EXTRA, FACE_EXTRA, FACE_EXTRA, FACE_EXTRA, FACE_EXTRA };

static bool head_painted(int face) { return gfx_face_painted(PAINT_HEAD, face); }

static void turned(int x, int y, int z, int rx, int rz)
{
    glPushMatrix();
    glTranslatef32(x * UNIT, y * UNIT, z * UNIT);
    if (rz)
        glRotateZi(rz);
    if (rx)
        glRotateXi(rx);
}

static void done(void) { glPopMatrix(1); }

// Egy csempe egy része az arcon. Fél szélesség és magasság GPU-egységben.
static void sticker(int tile, rgb tint, int half, int y0, int y1, int z0, int z1, int v0, int v1)
{
    gfx_count++;
    glBegin(GL_QUADS);
    gfx_color(tint, 31);
    gfx_uv(tile, 0, v1);
    glVertex3v16(-half, y0, z0);
    gfx_uv(tile, 16, v1);
    glVertex3v16(half, y0, z0);
    gfx_uv(tile, 16, v0);
    glVertex3v16(half, y1, z1);
    gfx_uv(tile, 0, v0);
    glVertex3v16(-half, y1, z1);
    glEnd();
}

// A fej eleje felfelé hátradől: a lap ezt követi. lift: hányadik réteg.
static void on_face(int tile, rgb tint, int half, int y0, int y1, int v0, int v1, int lift)
{
    int out = 7 * UNIT + 8 + 7 * lift;
    sticker(tile, tint, half, y0, y1, out - y0 * 7 / 96, out - y1 * 7 / 96, v0, v1);
}

static void draw_face(const KoboldLook *look)
{
    static const uint8_t widths[SIZES] = { 28, 22, 25, 30, 32 }; // Negyed egységben
    static const uint8_t heights[SIZES] = { 24, 15, 19, 28, 32 };
    int half = widths[look->eye_size % SIZES] * UNIT / 4, tall = heights[look->eye_size % SIZES] * UNIT / 4;
    // Az arcdísz a szem alatt, hogy a tekintet mindig látszódjon.
    if (look->marks)
        on_face(TILE_MARK + look->marks - 1, look_color(look, LOOK_MARK_COLOR), 7 * UNIT + 8, 0, 12 * UNIT, 0, 16, 0);
    int middle = 7 * UNIT, low = middle - tall * 9 / 16, high = middle + tall * 7 / 16 + UNIT;
    on_face(TILE_EYE + look->eyes, WHITE, half, low, high, 2, 14, 1);
    on_face(TILE_PUPIL + look->pupil, look_color(look, LOOK_EYE_COLOR), half, low, high, 2, 14, 2);
    if (look->brows < BROWS_COUNT - 1)
        on_face(TILE_BROW + look->brows, WHITE, 7 * UNIT, middle + tall / 4, middle + tall / 4 + 4 * UNIT, 0, 6, 3);
}

// Az orr fél egységekben készül, így a kis formák is lekerekíthetők.
// Gömbölyded rész: a közepe a legszélesebb, alul és felül szűkül.
static void bulb(int x, int y, int z, int w, int h, int d, rgb tint)
{
    int edge = (h + 2) / 4;
    box(x, y, z, w - 1, edge, d - 1, 32 * w / (w - 1), TILE_PLAIN, gfx_mix(tint, 0, 4));
    box(x, y + edge, z, w, h - 2 * edge, d, 31, TILE_PLAIN, tint);
    box(x, y + h - edge, z, w, edge, d, 21, TILE_PLAIN, tint);
}

static void nostrils(int x, int y, int z, rgb tint)
{
    for (int side = -1; side <= 1; side += 2)
        box(side * x, y, z, 1, 1, 1, 32, TILE_PLAIN, tint);
}

static void draw_nose(const KoboldLook *look, rgb skin)
{
    int size = FX_ONE * look_scale(look->nose_size) / 200;
    // Csak a bőr saját árnyalatai: idegen szín belekeverve sáros lenne.
    rgb tone = gfx_mix(skin, WHITE, 5), light = gfx_mix(skin, WHITE, 11), hole = gfx_mix(skin, 0, 22);
    glPushMatrix();
    glTranslatef32(0, 4 * UNIT + UNIT / 2, 11 * UNIT);
    glScalef32(size, size, size);
    switch (look->nose)
    {
        case NOSE_SNUB:
            bulb(0, -1, 1, 4, 4, 3, tone);
            nostrils(2, 0, 4, hole);
            break;
        case NOSE_BALL:
            bulb(0, -2, 3, 4, 7, 4, light);
            break;
        case NOSE_POTATO:
            for (int side = -1; side <= 1; side += 2)
                bulb(side * 5, -2, 2, 3, 5, 3, tone);
            bulb(0, -2, 4, 5, 7, 4, light);
            nostrils(2, 0, 8, hole);
            break;
        case NOSE_LONG:
            turned(0, 0, 0, 7600, 0);
            box(0, 0, 0, 3, 15, 3, 18, TILE_PLAIN, tone);
            done();
            break;
        case NOSE_HOOK:
            turned(0, 6, -8, 10400, 0);
            box(0, 0, 0, 2, 14, 2, 44, TILE_PLAIN, tone);
            glTranslatef32(0, 12 * UNIT, 0);
            glRotateXi(4200);
            box(0, 0, 0, 2, 5, 2, 10, TILE_PLAIN, light);
            done();
            break;
        case NOSE_PIG:
            turned(0, 0, 0, 8192, 0);
            box(0, 0, 0, 5, 5, 4, 28, TILE_PLAIN, light);
            done();
            nostrils(2, -1, 5, hole);
            break;
        case NOSE_BEAK:
            turned(0, -3, 0, 8800, 0);
            box(0, 0, 0, 4, 8, 2, 8, TILE_PLAIN, RGB15(24, 13, 2));
            done();
            turned(0, 0, -1, 8900, 0);
            box(0, 0, 0, 5, 13, 4, 5, TILE_PLAIN, RGB15(31, 21, 4));
            done();
            break;
        case NOSE_DOG:
            bulb(0, -1, 2, 4, 5, 3, RGB15(5, 4, 5));
            box(-1, 3, 3, 1, 1, 1, 24, TILE_PLAIN, RGB15(19, 19, 21)); // Csillogás
            break;
        case NOSE_HORN:
            bulb(0, -1, 1, 4, 4, 3, tone);
            turned(0, 1, 2, 4000, 0);
            box(0, 0, 0, 2, 12, 2, 0, TILE_STEM, look_color(look, LOOK_HORN_COLOR));
            done();
            break;
        case NOSE_TRUNK:
        {
            static const int16_t bends[3] = { 10500, 3000, -5000 };
            static const uint8_t lengths[3] = { 7, 8, 5 };
            glPushMatrix();
            glTranslatef32(0, UNIT, -UNIT);
            for (int i = 0; i < 3; i++)
            {
                glRotateXi(bends[i]);
                box(0, 0, 0, 4 - i, lengths[i], 4 - i, 26, TILE_PLAIN, i & 1 ? tone : light);
                glTranslatef32(0, (lengths[i] - 1) * UNIT, 0);
            }
            done();
            break;
        }
        case NOSE_FLAT:
            bulb(0, -1, 1, 6, 3, 2, tone);
            nostrils(3, -1, 3, hole);
            break;
        default:
            break;
    }
    glPopMatrix(1);
}

static void draw_ears(const KoboldLook *look, rgb skin)
{
    int tile = kobold_skin_tile(look);
    rgb inner = gfx_mix(skin, RGB15(31, 16, 17), 13), shade = gfx_mix(skin, 0, 8);
    for (int side = -1; side <= 1; side += 2)
        switch (look->ears)
        {
            case EARS_BIG:
                turned(side * 8, 7, 0, 0, side * -7000);
                box(0, 0, 0, 1, 12, 4, 0, tile, skin);
                done();
                break;
            case EARS_FLOPPY:
                turned(side * 9, 11, 0, 0, side * 1500);
                box(0, -11, 0, 1, 12, 4, 20, TILE_HAIR, shade);
                done();
                break;
            case EARS_CAT:
                turned(side * 5, 11, 1, 0, side * -1800);
                box(0, 0, 0, 3, 7, 1, 0, tile, skin);
                box(0, 0, 1, 2, 5, 1, 0, TILE_PLAIN, inner);
                done();
                break;
            case EARS_MOUSE:
                box(side * 9, 9, 0, 5, 8, 1, 26, tile, skin);
                box(side * 9, 10, 1, 3, 6, 1, 26, TILE_PLAIN, inner);
                break;
            case EARS_ELF:
                turned(side * 8, 6, 0, -2500, side * -5000);
                box(0, 0, 0, 1, 16, 2, 0, tile, skin);
                done();
                break;
            case EARS_BAT:
                turned(side * 7, 9, 0, 0, side * -4000);
                box(0, 0, 0, 5, 11, 1, 8, tile, shade);
                box(0, 1, 1, 3, 8, 1, 6, TILE_PLAIN, inner);
                done();
                break;
            case EARS_FIN:
                for (int i = 0; i < 3; i++)
                {
                    turned(side * 8, 4 + i * 3, -1, 0, side * (-10500 + i * 2800));
                    box(0, 0, 0, 1, 8, 1, 0, TILE_STRANDS, gfx_mix(skin, RGB15(8, 26, 28), 14));
                    done();
                }
                break;
            case EARS_TORN:
                turned(side * 8, 7, 0, 0, side * -6500);
                box(0, 0, 0, 1, side < 0 ? 12 : 6, 4, side < 0 ? 0 : 22, tile, skin);
                if (side < 0)
                    box(0, 5, 3, 2, 2, 1, 32, TILE_PLAIN, RGB15(31, 25, 6)); // Fülbevaló
                done();
                break;
            case EARS_RABBIT:
                turned(side * 4, 11, 0, -700, side * -900);
                box(0, 0, 0, 2, 17, 1, 20, tile, skin);
                box(0, 2, 1, 1, 13, 1, 16, TILE_PLAIN, inner);
                done();
                break;
            default:
                break;
        }
}

static void draw_horns(const KoboldLook *look)
{
    rgb color = look_color(look, LOOK_HORN_COLOR), tip = gfx_mix(color, WHITE, 12);
    switch (look->horns)
    {
        case HORNS_UNICORN:
            turned(0, 11, 5, 3500, 0);
            box(0, 0, 0, 2, 16, 2, 0, TILE_STRANDS, color);
            done();
            return;
        case HORNS_ROW:
            for (int i = 0; i < 4; i++)
                box(0, 11 - i, 4 - i * 4, 1, 7 - i, 2, 0, TILE_STEM, color);
            return;
        case HORNS_CROWN:
            for (int i = 0; i < 5; i++)
                box(-6 + i * 3, 11, i & 1 ? 3 : 1, 1, i & 1 ? 5 : 8, 1, 0, TILE_STEM, color);
            return;
        default:
            break;
    }
    for (int side = -1; side <= 1; side += 2)
        switch (look->horns)
        {
            case HORNS_SHORT:
                turned(side * 6, 11, 0, 0, side * -3000);
                box(0, 0, 0, 2, 9, 2, 0, TILE_STEM, color);
                done();
                break;
            case HORNS_CURVED:
                turned(side * 6, 10, 0, -3500, side * -2500);
                box(0, 0, 0, 2, 8, 2, 22, TILE_STEM, color);
                glTranslatef32(0, 8 * UNIT, 0);
                glRotateXi(-5000);
                box(0, -1, 0, 1, 9, 1, 0, TILE_STEM, tip);
                done();
                break;
            case HORNS_RAM:
                box(side * 9, 6, -3, 2, 5, 4, 28, TILE_STEM, color);
                box(side * 10, 1, -5, 2, 6, 2, 32, TILE_STEM, color);
                box(side * 11, 0, -1, 2, 3, 4, 28, TILE_STEM, color);
                box(side * 11, 2, 4, 1, 4, 1, 8, TILE_STEM, tip);
                break;
            case HORNS_DEVIL:
                turned(side * 4, 11, 4, 1800, side * -1200);
                box(0, 0, 0, 1, 7, 1, 4, TILE_PLAIN, color);
                done();
                break;
            case HORNS_ANTLER:
                turned(side * 5, 11, 0, 0, side * -3200);
                box(0, 0, 0, 1, 15, 1, 16, TILE_LOG, color);
                box(side * -3, 7, 0, 3, 1, 1, 32, TILE_LOG, color);
                box(side * -5, 7, 0, 1, 6, 1, 8, TILE_LOG, tip);
                done();
                break;
            case HORNS_BROKEN:
                turned(side * 6, 11, 0, 0, side * -3000);
                box(0, 0, 0, 2, side < 0 ? 4 : 11, 2, side < 0 ? 26 : 0, TILE_STEM, color);
                done();
                break;
            case HORNS_BULL:
                box(side * 11, 9, 0, 4, 3, 2, 30, TILE_STEM, color);
                box(side * 14, 11, 0, 1, 8, 1, 0, TILE_STEM, tip);
                break;
            default:
                break;
        }
}

// --- Haj ---------------------------------------------------------------------
// A fej 16 x 14 egység, felfelé kicsit szűkül. Minden hajdarab kívülről öleli körbe:
// ami a koponyával egy síkba esne, az átlátszana rajta.

// Egy lelógó tincs a tövétől. rx előre, rz oldalra dönti, a vége a top szerint vékonyodik.
static void lock(int x, int y, int z, int rx, int rz, int w, int length, int d, int top, int tile, rgb tint)
{
    turned(x, y, z, rx, 16384 + rz);
    box(0, 0, 0, w, length, d, top, tile, tint);
    done();
}

// Felfelé álló tincs vagy tüske.
static void spike(int x, int y, int z, int rx, int rz, int w, int length, int d, int top, rgb tint)
{
    turned(x, y, z, rx, rz);
    box(0, 0, 0, w, length, d, top, TILE_STRANDS, tint);
    done();
}

// A tarkó és a halánték haja. A sapka alól is ez lóg ki.
static void sides(int nape, int ears, int tile, rgb color, rgb dark, bool covered)
{
    int top = covered ? 10 : 12;
    box(0, nape, -7, 8, top - nape, 1, 31, tile, dark);
    for (int side = -1; side <= 1; side += 2)
        box(side * 8, ears, -3, 1, top - ears, 4, 31, tile, side < 0 ? color : dark);
}

// A fejtető két lépcsőben, hogy gömbölyödjön.
static void crown(int tile, rgb color, rgb light)
{
    box(0, 11, 0, 8, 3, 8, 29, tile, color);
    box(0, 14, -1, 6, 2, 6, 23, tile, light);
}

// Homlokba lógó tincsek: a szem fölött megállnak.
static void fringe(int part, rgb color, rgb light)
{
    lock(-5, 14, 7, 500, part * 900, 2, 4, 1, 18, TILE_STRANDS, color);
    lock(0, 14, 7, 600, part * 1300, 3, 3, 1, 20, TILE_STRANDS, light);
    lock(5, 14, 7, 500, part * 700, 2, 5, 1, 14, TILE_STRANDS, color);
}

// Két hajlított darabból álló varkocs a gumijával.
static void tail(int x, int y, int z, int rx, int rz, int w, int length, rgb color, rgb dark, rgb tie)
{
    turned(x, y, z, rx, 16384 + rz);
    box(0, -1, 0, w, 3, w, 28, TILE_PLAIN, tie);
    box(0, 1, 0, w, length / 2, w, 38, TILE_STRANDS, color);
    glTranslatef32(0, (length / 2) * UNIT, 0);
    glRotateXi(rx < 0 ? 2200 : -1500);
    box(0, 0, 0, w, length / 2 + 2, w, 6, TILE_STRANDS, dark);
    done();
}

// covered: fejfedő van rajta, csak az látszik, ami kilóg alóla.
static void draw_hair(const KoboldLook *look, bool covered)
{
    rgb color = look_color(look, LOOK_HAIR_COLOR), dark = gfx_mix(color, 0, 9), light = gfx_mix(color, WHITE, 5);
    static const rgb ties[] = { RGB15(29, 8, 14), RGB15(8, 20, 29), RGB15(30, 24, 7), RGB15(12, 25, 10) };
    rgb tie = ties[look->hair_color & 3];
    switch (look->hair)
    {
        case HAIR_SHORT:
            sides(6, 6, TILE_STRANDS, color, dark, covered);
            if (!covered)
            {
                crown(TILE_STRANDS, color, light);
                fringe(1, color, light);
            }
            break;
        case HAIR_SPIKY:
            sides(6, 7, TILE_STRANDS, color, dark, covered);
            if (covered)
                break;
            crown(TILE_STRANDS, dark, color);
            for (int i = 0; i < 3; i++)
            {
                spike(-5 + i * 5, 12, 6, 3600, 1600 - i * 1600, 2, 8, 2, 0, i == 1 ? light : color);
                spike(-5 + i * 5, 13, -3, -1800, 2600 - i * 2600, 3, 11 - (i != 1) * 2, 3, 0, i == 1 ? color : light);
            }
            spike(0, 14, 2, 900, 0, 3, 10, 3, 0, color);
            break;
        case HAIR_MOHAWK:
            if (covered)
                break;
            box(0, 11, 0, 2, 2, 8, 28, TILE_STRANDS, dark);
            for (int i = 0; i < 4; i++)
                spike(0, i == 3 ? 10 : 12, 6 - i * 4, 2300 - i * 2100, 0, 1, 11 - (i == 0) * 3, 3, 14, i & 1 ? light : color);
            lock(0, 10, -7, -700, 0, 1, 8, 1, 10, TILE_STRANDS, dark);
            break;
        case HAIR_DREADS:
            sides(5, 6, TILE_STRANDS, color, dark, covered);
            if (!covered)
            {
                crown(TILE_STRANDS, dark, color);
                lock(-6, 13, 7, 500, -500, 1, 6, 1, 28, TILE_STRANDS, light);
                lock(6, 13, 7, 500, 500, 1, 5, 1, 28, TILE_STRANDS, color);
            }
            for (int i = 0; i < 4; i++)
            {
                turned(-6 + i * 4, 9, -8, -900, 16384 - 450 + i * 300);
                box(0, 0, 0, 1, i & 1 ? 17 : 14, 1, 26, TILE_STRANDS, i & 1 ? light : color);
                box(0, i & 1 ? 13 : 10, 0, 2, 2, 2, 28, TILE_PLAIN, i == 2 ? tie : RGB15(28, 22, 9)); // Gyöngy
                done();
            }
            for (int side = -1; side <= 1; side += 2)
                lock(side * 9, 9, -4, -300, side * 700, 1, 14, 1, 26, TILE_STRANDS, side < 0 ? light : dark);
            break;
        case HAIR_LONG:
            box(0, -5, -8, 9, covered ? 14 : 17, 2, 28, TILE_STRANDS, color);
            for (int side = -1; side <= 1; side += 2)
            {
                box(side * 8, -3, -3, 1, covered ? 13 : 15, 4, 32, TILE_STRANDS, dark);
                lock(side * 5, -4, -8, -300, side * 500, 3, 6, 1, 4, TILE_STRANDS, side < 0 ? light : dark);
                if (!covered) // Az arcát keretező tincsek
                    lock(side * 8, 13, 5, 0, side * 250, 1, 14, 2, 14, TILE_STRANDS, light);
            }
            lock(0, -4, -8, -500, 0, 3, 8, 1, 4, TILE_STRANDS, color);
            if (!covered)
            {
                crown(TILE_STRANDS, color, light);
                lock(-3, 14, 7, 500, -1900, 3, 5, 1, 12, TILE_STRANDS, light);
                lock(3, 14, 7, 500, 1900, 3, 5, 1, 12, TILE_STRANDS, color);
            }
            break;
        case HAIR_PONYTAIL:
            sides(5, 7, TILE_STRANDS, color, dark, covered);
            if (!covered)
            {
                crown(TILE_STRANDS, color, light);
                fringe(-1, color, light);
            }
            tail(0, covered ? 7 : 12, -9, -1700, 0, 3, 18, color, dark, tie);
            break;
        case HAIR_PIGTAILS:
            sides(6, 7, TILE_STRANDS, color, dark, covered);
            if (!covered)
            {
                crown(TILE_STRANDS, color, light);
                fringe(1, light, color);
            }
            for (int side = -1; side <= 1; side += 2)
                tail(side * 10, 8, -4, 900, side * 1900, 2, 16, color, dark, tie);
            break;
        case HAIR_BUN:
            sides(5, 6, TILE_STRANDS, color, dark, covered);
            if (covered)
                break;
            crown(TILE_STRANDS, color, light);
            fringe(-1, color, light);
            box(0, 15, -3, 3, 2, 3, 30, TILE_PLAIN, tie);
            box(0, 17, -3, 5, 6, 5, 22, TILE_CURLS, color);
            turned(-9, 17, -3, 0, -7000); // Hajtű
            box(0, 0, 0, 1, 19, 1, 28, TILE_LOG, RGB15(27, 20, 11));
            done();
            break;
        case HAIR_AFRO:
            box(0, 1, -4, 11, 10, 6, 34, TILE_CURLS, dark);
            if (covered)
                break;
            box(0, 11, -1, 12, 7, 10, 30, TILE_CURLS, color);
            box(0, 18, -1, 10, 4, 8, 22, TILE_CURLS, light);
            box(11, 14, 4, 1, 7, 2, 32, TILE_STRIPES, tie); // Benne felejtett fésű
            break;
        case HAIR_BOWL:
            sides(3, 3, TILE_STRANDS, color, dark, covered);
            if (covered)
                break;
            box(0, 10, 0, 9, 4, 9, 30, TILE_STRANDS, color);
            box(0, 14, 0, 8, 2, 8, 22, TILE_STRANDS, light);
            break;
        case HAIR_SWEPT:
            sides(6, 7, TILE_STRANDS, dark, dark, covered);
            if (covered)
                break;
            crown(TILE_STRANDS, dark, color);
            spike(-7, 12, 6, 0, -6700, 3, 18, 2, 8, light);
            spike(-7, 14, 2, 0, -6300, 3, 17, 3, 6, color);
            spike(-6, 14, -3, 0, -6000, 3, 14, 3, 6, dark);
            break;
        case HAIR_BRAID:
            sides(5, 6, TILE_STRANDS, color, dark, covered);
            if (!covered)
            {
                crown(TILE_STRANDS, color, light);
                fringe(1, color, light);
            }
            for (int i = 0; i < 5; i++) // Lefelé szűkülő fonat, szemenként
                box(i & 1 ? 1 : -1, 4 - i * 4, -9, 3 - i / 3, 5, 1, 20, TILE_STRANDS, i & 1 ? dark : light);
            box(0, -15, -9, 2, 2, 2, 28, TILE_PLAIN, tie);
            lock(0, -15, -9, 0, 0, 1, 4, 1, 44, TILE_STRANDS, color);
            break;
        case HAIR_MONK:
            sides(5, 7, TILE_CURLS, color, dark, covered);
            if (covered)
                break;
            box(0, 10, 0, 9, 2, 8, 31, TILE_CURLS, color);
            box(0, 12, 0, 6, 1, 5, 26, TILE_PLAIN, gfx_mix(look_color(look, LOOK_SKIN), WHITE, 6)); // A fénylő feje búbja
            break;
        case HAIR_EMO:
            sides(2, 3, TILE_STRANDS, dark, color, covered);
            if (covered)
                break;
            crown(TILE_STRANDS, color, dark);
            lock(4, 14, 8, 0, -2300, 4, 13, 1, 10, TILE_STRANDS, color); // Fél szemét eltakarja
            lock(6, 14, 9, 0, -2100, 1, 12, 1, 8, TILE_STRANDS, gfx_mix(tie, WHITE, 5));
            lock(-8, 12, 4, 0, 300, 1, 13, 2, 8, TILE_STRANDS, dark);
            break;
        case HAIR_CURLY:
            sides(1, 2, TILE_CURLS, color, dark, covered);
            for (int side = -1; side <= 1; side += 2)
                box(side * 10, 0, -3, 2, 7, 4, 24, TILE_CURLS, side < 0 ? light : color);
            if (covered)
                break;
            box(0, 11, 0, 9, 4, 8, 27, TILE_CURLS, color);
            box(-1, 15, -1, 6, 3, 6, 22, TILE_CURLS, light);
            for (int i = -1; i <= 1; i++)
                box(i * 5, i ? 10 : 12, 8, 2, 4, 1, 24, TILE_CURLS, i ? light : dark);
            break;
        case HAIR_PUNK:
            if (covered)
                break;
            box(0, 11, 0, 2, 2, 7, 28, TILE_STRANDS, dark);
            for (int i = 0; i < 5; i++)
            {
                turned(0, i < 3 ? 12 : 16 - i * 2, 6 - i * 3 - (i == 4), 3400 - i * 2700, 0);
                box(0, 0, 0, 2, 9, 2, 18, TILE_STRANDS, color);
                box(0, 9, 0, 1, 6, 1, 0, TILE_STRANDS, gfx_mix(tie, WHITE, 6)); // Festett hegye
                done();
            }
            break;
        case HAIR_MANE:
            box(0, -4, -8, 11, covered ? 13 : 18, 3, 28, TILE_STRANDS, color);
            for (int side = -1; side <= 1; side += 2)
            {
                box(side * 9, -5, -1, 2, covered ? 14 : 17, 5, 26, TILE_STRANDS, dark);
                lock(side * 9, 0, 3, 700, side * 900, 2, 8, 2, 0, TILE_STRANDS, light);
                lock(side * 6, -3, -8, -600, side * 500, 4, 8, 2, 0, TILE_STRANDS, side < 0 ? light : dark);
            }
            lock(0, -3, -8, -900, 0, 4, 10, 2, 0, TILE_STRANDS, color);
            if (covered)
                break;
            crown(TILE_STRANDS, color, light);
            spike(-4, 13, 5, 3000, 900, 3, 6, 2, 0, light);
            spike(4, 13, 5, 3000, -900, 3, 6, 2, 0, color);
            break;
        case HAIR_SAMURAI:
            sides(5, 7, TILE_STRANDS, dark, dark, covered);
            if (covered)
                break;
            box(0, 11, -4, 7, 2, 5, 28, TILE_STRANDS, color);
            box(0, 13, -5, 2, 2, 2, 30, TILE_PLAIN, WHITE); // Fehér szalag
            box(0, 15, -5, 3, 3, 2, 28, TILE_STRANDS, color);
            turned(0, 17, -6, 6800, 0); // Előrehajtott varkocs
            box(0, 0, 0, 2, 10, 1, 40, TILE_STRANDS, light);
            done();
            break;
        case HAIR_MESSY:
            sides(4, 5, TILE_STRANDS, color, dark, covered);
            if (covered)
                break;
            crown(TILE_STRANDS, color, dark);
            spike(-5, 13, 1, 1500, 3300, 2, 7, 2, 4, light);
            spike(4, 13, -2, -2600, -2600, 3, 8, 2, 4, color);
            spike(-2, 14, -5, -4200, 900, 3, 7, 2, 4, light);
            spike(3, 14, 4, 2500, -900, 2, 6, 2, 4, light);
            lock(-5, 14, 7, 600, 1500, 2, 5, 1, 6, TILE_STRANDS, color);
            lock(1, 14, 7, 700, -1400, 3, 5, 1, 6, TILE_STRANDS, light);
            lock(6, 13, 7, 400, -700, 2, 6, 1, 6, TILE_STRANDS, dark);
            break;
        default:
            break;
    }
}

static void draw_beard(const KoboldLook *look)
{
    rgb color = look_color(look, LOOK_HAIR_COLOR), dark = gfx_mix(color, 0, 8), light = gfx_mix(color, WHITE, 5);
    switch (look->beard)
    {
        case BEARD_GOAT:
            lock(0, 1, 11, 300, 0, 3, 5, 2, 24, TILE_STRANDS, color);
            lock(0, -3, 11, 1300, 0, 2, 6, 1, 0, TILE_STRANDS, light);
            break;
        case BEARD_FULL:
            box(0, -4, 7, 7, 6, 4, 34, TILE_CURLS, color);
            lock(0, -3, 8, 300, 0, 6, 5, 3, 16, TILE_CURLS, dark);
            for (int side = -1; side <= 1; side += 2)
                box(side * 8, -2, 3, 1, 9, 4, 28, TILE_CURLS, dark);
            break;
        case BEARD_MUSTACHE:
            for (int side = -1; side <= 1; side += 2)
            {
                turned(side, 3, 13, 0, side * -9800);
                box(0, 0, 0, 1, 6, 1, 28, TILE_STRANDS, color);
                glTranslatef32(0, 5 * UNIT, 0);
                glRotateZi(side * 4200); // Kipödört vége
                box(0, 0, 0, 1, 4, 1, 4, TILE_STRANDS, light);
                done();
            }
            break;
        case BEARD_BRAIDED:
            box(0, -2, 8, 6, 3, 3, 34, TILE_STRANDS, color);
            for (int side = -1; side <= 1; side += 2)
            {
                lock(side * 3, -1, 9, 200, side * 300, 2, 8, 1, 24, TILE_STRANDS, light);
                box(side * 4, -9, 9, 2, 2, 2, 30, TILE_PLAIN, RGB15(30, 24, 7));
                lock(side * 4, -9, 9, 0, 0, 1, 3, 1, 40, TILE_STRANDS, dark);
            }
            break;
        case BEARD_SIDES:
            for (int side = -1; side <= 1; side += 2)
            {
                box(side * 8, -1, 3, 1, 11, 4, 28, TILE_CURLS, color);
                lock(side * 8, 1, 5, 300, side * 500, 2, 6, 3, 8, TILE_CURLS, dark);
            }
            break;
        case BEARD_CATFISH:
            for (int side = -1; side <= 1; side += 2)
            {
                turned(side * 4, 3, 12, 800, 16384 + side * 3600);
                box(0, 0, 0, 1, 7, 1, 28, TILE_PLAIN, dark);
                glTranslatef32(0, 6 * UNIT, 0);
                glRotateZi(side * -2600);
                box(0, 0, 0, 1, 8, 1, 6, TILE_PLAIN, color);
                done();
            }
            break;
        case BEARD_WIZARD:
            box(0, -3, 8, 6, 5, 3, 34, TILE_STRANDS, color);
            lock(-3, -2, 9, 300, -350, 3, 11, 2, 10, TILE_STRANDS, dark);
            lock(3, -2, 9, 300, 350, 3, 11, 2, 10, TILE_STRANDS, dark);
            lock(0, -2, 10, 250, 0, 3, 16, 2, 4, TILE_STRANDS, light);
            break;
        default:
            break;
    }
}

// --- Fejfedők ----------------------------------------------------------------
// Elöl a szem fölött kezdődnek, és minden oldalon kijjebb vannak a koponyánál.

static void jewel(const Gear *g, int y, int z)
{
    if (g->emblem != EMBLEM_GEM || head_painted(FACE_FRONT)) // A rajzot ne takarja
        return;
    box(0, y - 1, z, 2, 5, 1, 28, TILE_PLATE, g->trim); // Foglalat
    gfx_glow(g->glow);
    box(0, y, z + 1, 1, 3, 1, 20, TILE_PLAIN, g->gem);
    gfx_glow(false);
}

static void spikes(const Gear *g, int y)
{
    for (int i = 0; i < g->spikes; i++)
        spike(g->spikes == 1 ? 0 : (i * 2 - g->spikes + 1) * 4, y, 1, 0, g->spikes == 1 ? 0 : -(i * 2 - g->spikes + 1) * 1100, 1, 5 + g->size, 1, 0, g->trim);
}

// Sisakharang: alul egyenes, felül lekerekített, perem nélkül.
static void bowl(int tile, rgb tint, rgb top)
{
    shell_part(0, 10, 0, 9, 4, 8, 30, tile, tint, 7, 16, false);
    shell_part(0, 14, 0, 8, 3, 7, 20, tile, top, 0, 7, true);
}

static void rim(int tile, rgb tint) { box(0, 10, 0, 10, 1, 9, 32, tile, tint); }

// Tarkó- és arcvédő lemezek.
static void guards(int tile, rgb tint, int nape, int cheek)
{
    box(0, nape, -7, 9, 10 - nape, 2, 30, tile, tint);
    for (int side = -1; side <= 1 && cheek < 10; side += 2)
        box(side * 9, cheek, 1, 1, 10 - cheek, 4, 34, tile, tint);
}

// Taréj sörtékből, sínen, hátul lelógó véggel.
static void plume(const Gear *g, rgb tint, int tall)
{
    box(0, 16, 0, 1, 2, 7, 28, TILE_PLATE, g->trim);
    spike(0, 17, 4, 1300, 0, 1, tall, 3, 30, tint);
    spike(0, 17, -2, -700, 0, 1, tall + 1, 4, 30, gfx_mix(tint, 0, 5));
    lock(0, 17, -7, -1700, 0, 1, 10 + g->size * 2, 2, 12, TILE_STRANDS, tint);
}

static void plate_helm(const Gear *g)
{
    rgb light = gfx_mix(g->main, WHITE, 5), shade = gfx_mix(g->main, 0, 6);
    if (g->shape != HELM_CROWN)
        bowl(g->tile, g->main, light);
    switch (g->shape)
    {
        case HELM_HORNED:
            guards(g->tile, shade, 3, 3);
            box(0, 13, 0, 1, 5, 8, 26, TILE_PLATE, g->trim); // Gerinc
            for (int side = -1; side <= 1; side += 2)
            {
                turned(side * 8, 13, 0, 0, side * -7000);
                box(0, 0, 0, 3, 2, 3, 28, TILE_RIVET, g->trim);
                box(0, 2, 0, 2, 5, 2, 26, TILE_STEM, RGB15(27, 23, 16));
                glTranslatef32(0, 6 * UNIT, 0);
                glRotateZi(side * 4200);
                box(0, 0, 0, 2, 7 + g->size * 2, 2, 0, TILE_STEM, RGB15(30, 28, 22));
                done();
            }
            break;
        case HELM_SPIKED:
            guards(g->tile, shade, 2, 4);
            box(0, 16, 0, 4, 1, 4, 28, TILE_PLATE, g->trim);
            box(0, 17, 0, 2, 2, 2, 20, TILE_RIVET, g->trim);
            box(0, 18, 0, 1, 7 + g->size * 2, 1, 0, TILE_BLADE, light);
            for (int side = -1; side <= 1; side += 2)
                spike(side * 8, 14, 0, 0, side * -4200, 1, 6 + g->size, 1, 0, light);
            break;
        case HELM_WINGED:
            guards(g->tile, shade, 3, 10);
            for (int side = -1; side <= 1; side += 2)
            {
                box(side * 10, 9, 0, 1, 5, 3, 28, TILE_ENGRAVED, g->trim); // Kerek foglalat
                for (int i = 0; i < 3; i++) // Egyre rövidebb tollak, hátrafelé
                {
                    turned(side * 11, 11, -i, -2300 - i * 2200, side * (-900 - i * 500));
                    box(0, 0, 0, 1, 12 + g->size * 2 - i * 3, 2, 10, TILE_STRANDS, i == 1 ? gfx_mix(WHITE, g->trim, 12) : WHITE);
                    done();
                }
            }
            break;
        case HELM_CROWN:
            shell(0, 10, 0, 10, 3, 9, 32, TILE_ENGRAVED, gfx_mix(g->main, g->trim, 16));
            box(0, 11, 0, 8, 4 + g->size, 7, 18, TILE_QUILT, g->gem); // Bársony bélés
            skin_part(0, 11, 0, 8, 4 + g->size, 7, 18, only_top, 0, 4 + g->size, 0, 16);
            for (int i = 0; i < 5; i++)
                box(-8 + i * 4, 13, 8, 2, i == 2 ? 6 : i & 1 ? 3 : 4, 1, 4, TILE_PLATE, g->trim);
            for (int side = -1; side <= 1; side += 2)
            {
                box(side * 9, 13, 0, 1, 4, 3, 4, TILE_PLATE, g->trim);
                box(side * 8, 13, -8, 2, 4, 1, 4, TILE_PLATE, g->trim);
                box(side * 5, 11, 9, 1, 1, 1, 24, TILE_PLAIN, g->gem);
            }
            if (!head_painted(FACE_FRONT))
            {
                gfx_glow(g->glow);
                box(0, 11, 9, 1, 2, 1, 20, TILE_PLAIN, g->gem);
                gfx_glow(false);
            }
            return;
        case HELM_VISOR:
            guards(g->tile, shade, 1, 0);
            if (!head_painted(FACE_FRONT))
            {
                turned(0, 11, 0, -900, 0); // Felhajtott rostély
                box(0, 0, 8, 8, 5, 2, 26, TILE_RIBS, g->trim);
                done();
            }
            for (int side = -1; side <= 1; side += 2)
                box(side * 10, 10, 2, 1, 3, 2, 24, TILE_RIVET, g->trim); // Csukló
            if (g->crest)
                plume(g, g->gem, 5 + g->size);
            break;
        default:
            guards(g->tile, shade, 1, 1);
            box(0, 5, 8, 1, 6, 1, 36, TILE_PLATE, g->trim); // Orrvédő
            if (g->crest)
                plume(g, g->gem, 6 + g->size * 2);
            else
                box(0, 14, 0, 1, 4, 7, 24, TILE_PLATE, g->trim);
            break;
    }
    rim(TILE_RIVET, g->trim);
    if (g->shape != HELM_VISOR)
        jewel(g, 11, 9);
    if (g->shape == HELM_WINGED)
        spikes(g, 16);
}

static void mail_helm(const Gear *g)
{
    rgb shade = gfx_mix(g->main, 0, 6), light = gfx_mix(g->trim, WHITE, 6);
    switch (g->shape)
    {
        case COIF_NASAL:
            bowl(TILE_PLATE, g->trim, light);
            box(0, 10, 0, 1, 7, 9, 26, TILE_RIVET, shade); // Keresztpántok
            box(0, 10, 0, 10, 7, 1, 24, TILE_RIVET, shade);
            box(0, 4, 8, 1, 7, 1, 40, TILE_PLATE, light);
            rim(TILE_RIVET, shade);
            break;
        case COIF_KETTLE:
            bowl(TILE_RIVET, g->trim, light);
            box(0, 10, 0, 13, 1, 12, 27, TILE_PLATE, light);
            box(0, 11, 0, 10, 1, 9, 32, TILE_LEATHER, shade);
            box(0, 16, 0, 1, 2, 5, 20, TILE_PLATE, light);
            break;
        case COIF_RIDGE:
            bowl(g->tile, g->main, gfx_mix(g->main, WHITE, 5));
            for (int i = 0; i < 3; i++) // Lépcsős taréj
                box(0, 13 + i, 4 - i * 4, 1, 5 + g->size, 3, 18, TILE_PLATE, i == 1 ? light : g->trim);
            for (int side = -1; side <= 1; side += 2)
                box(side * 10, 5, 0, 1, 8, 3, 22, TILE_SCALES, g->trim);
            rim(TILE_PLATE, g->trim);
            break;
        default:
            bowl(g->tile, g->main, gfx_mix(g->main, WHITE, 4));
            if (head_painted(FACE_FRONT))
                break;
            box(0, 10, 8, 9, 2, 1, 32, TILE_LEATHER, g->trim); // Homlokszíj, elöl csattal
            box(0, 9, 9, 2, 4, 1, 32, TILE_RINGS, light);
            break;
    }
    box(0, -2, -7, 9, 12, 2, 32, g->tile, g->main); // Nyakvédő
    for (int side = -1; side <= 1 && g->shape != COIF_RIDGE; side += 2)
        box(side * 9, -2, -1, 1, 12, 5, 32, g->tile, shade);
    box(0, -4, 0, 10, 3, 8, 28, g->tile, g->main); // A vállára terül
    if (g->shape != COIF_NASAL && g->shape != COIF_HOOD)
        jewel(g, 11, g->shape == COIF_KETTLE ? 9 : 9);
    spikes(g, 16);
}

static void leather_helm(const Gear *g)
{
    rgb shade = gfx_mix(g->main, 0, 7), light = gfx_mix(g->main, WHITE, 5);
    switch (g->shape)
    {
        case HOOD_FEATHER:
            box(0, 11, -1, 8, 6, 8, 22, g->tile, g->main);
            skin_part(0, 11, -1, 8, 6, 8, 22, around, 2, 6, 0, 16); // A szalag fölött
            skin_part(0, 11, -1, 8, 6, 8, 22, only_top, 0, 6, 0, 16);
            box(0, 10, 0, 11, 1, 12, 28, g->tile, light); // Karima, a két széle felhajtva
            for (int side = -1; side <= 1; side += 2)
                box(side * 10, 11, -2, 1, 3, 8, 22, g->tile, shade);
            box(0, 11, -1, 9, 2, 9, 31, TILE_LEATHER, g->trim);
            box(0, 11, 8, 2, 2, 1, 32, TILE_PLATE, RGB15(30, 25, 9)); // Csat
            turned(7, 12, -3, -3200, -1700);
            box(0, 0, 0, 1, 9 + g->size, 2, 36, TILE_STRANDS, g->gem);
            box(0, 9 + g->size, 0, 1, 6, 2, 0, TILE_STRANDS, gfx_mix(g->gem, WHITE, 12));
            done();
            break;
        case HOOD_BANDIT:
            shell_part(0, 10, 0, 9, 4, 8, 29, g->tile, g->main, 5, 16, false);
            shell_part(0, 14, 0, 8, 2, 7, 20, g->tile, light, 0, 5, true);
            box(0, 10, 0, 10, 1, 9, 31, TILE_STITCH, shade);
            box(0, 0, 0, 9, 4, 8, 32, TILE_CLOTH, g->trim); // Kendő az arcán
            box(0, 0, 9, 5, 5, 4, 26, TILE_CLOTH, g->trim);
            lock(0, 1, 11, -400, 0, 5, 7, 1, 2, TILE_CLOTH, gfx_mix(g->trim, 0, 5));
            box(0, 9, -9, 2, 3, 1, 26, TILE_CLOTH, g->trim);
            lock(-2, 10, -9, -1100, -1300, 2, 10, 1, 24, TILE_CLOTH, g->trim);
            lock(2, 10, -9, -700, 1300, 2, 8, 1, 24, TILE_CLOTH, gfx_mix(g->trim, 0, 5));
            break;
        case HOOD_GOGGLES:
            bowl(g->tile, g->main, light);
            box(0, 10, 0, 1, 8, 8, 26, TILE_STITCH, shade); // Középvarrás
            guards(g->tile, g->main, 2, 1);
            if (head_painted(FACE_FRONT))
                break;
            box(0, 11, 0, 10, 2, 9, 32, TILE_LEATHER, shade); // Szíj
            for (int side = -1; side <= 1; side += 2)
            {
                box(side * 4, 10, 9, 4, 5, 2, 26, TILE_RIVET, g->trim);
                gfx_glow(g->glow);
                box(side * 4, 11, 11, 2, 3, 1, 26, TILE_PLATE, gfx_mix(g->gem, WHITE, 8));
                gfx_glow(false);
                lock(side * 9, 2, 2, 0, side * 300, 1, 6, 1, 28, TILE_LEATHER, shade); // Lelógó áll-szíj
            }
            break;
        case HOOD_EARED:
            bowl(TILE_STRANDS, g->main, light);
            for (int side = -1; side <= 1; side += 2)
            {
                turned(side * 6, 14, 1, -400, side * -1100);
                box(0, 0, 0, 3, 7, 1, 6, TILE_STRANDS, g->main);
                box(0, 0, 1, 2, 5, 1, 6, TILE_PLAIN, gfx_mix(g->trim, RGB15(31, 18, 18), 14));
                done();
                box(side * 9, -1, 0, 1, 12, 5, 31, TILE_STRANDS, shade);
                lock(side * 7, 12, 8, 200, side * -200, 1, 3, 1, 0, TILE_PLAIN, RGB15(30, 29, 24)); // Agyarak a homlokán
            }
            if (!head_painted(FACE_FRONT))
                box(0, 11, 8, 9, 3, 1, 24, TILE_STRANDS, light);
            box(0, -3, -8, 8, 13, 2, 30, TILE_STRANDS, g->main);
            lock(0, -2, -9, -900, 0, 3, 12, 2, 4, TILE_STRANDS, light);
            break;
        default:
            bowl(g->tile, g->main, light);
            box(0, 10, 0, 1, 7, 8, 26, TILE_STITCH, g->trim);
            box(0, -2, -7, 9, 12, 2, 32, g->tile, g->main);
            for (int side = -1; side <= 1; side += 2)
                box(side * 9, -2, 0, 1, 12, 6, 32, g->tile, shade);
            if (!head_painted(FACE_FRONT))
                box(0, 10, 8, 10, 2, 1, 32, TILE_STITCH, g->trim); // Varrott szegély
            box(0, -4, 0, 10, 3, 8, 28, g->tile, g->main);
            lock(0, 15, -6, -3500, 0, 4, 7, 3, 4, g->tile, shade); // Hátracsüngő csúcsa
            break;
    }
    if (g->shape == HOOD_EARED || g->shape == HOOD_PLAIN)
        spikes(g, 16);
}

static void cloth_helm(const Gear *g)
{
    rgb shade = gfx_mix(g->main, 0, 7), light = gfx_mix(g->main, WHITE, 5);
    switch (g->shape)
    {
        case HAT_WIZARD:
            box(0, 10, 0, 14, 1, 13, 29, g->tile, g->main); // Széles karima
            box(0, 11, 0, 9, 6, 8, 24, g->tile, g->main);
            skin_part(0, 11, 0, 9, 6, 8, 24, around, 2, 6, 0, 16); // A szalag fölött
            box(0, 11, 0, 10, 2, 9, 31, TILE_LEATHER, g->trim);
            turned(0, 16, 0, -900, 700); // Félrebillent, gyűrött csúcs
            box(0, 0, 0, 7, 6, 6, 20, g->tile, light);
            skin_part(0, 0, 0, 7, 6, 6, 20, all_top, 0, 6, 0, 16); // A teteje a süveg csúcsa
            glTranslatef32(0, 5 * UNIT, 0);
            glRotateXi(-1900);
            glRotateZi(-2300);
            box(0, 0, 0, 4, 6 + g->size, 4, 16, g->tile, g->main);
            glTranslatef32(0, (5 + g->size) * UNIT, 0);
            glRotateZi(-3400);
            box(0, 0, 0, 2, 7, 2, 0, g->tile, shade);
            done();
            if (g->emblem != EMBLEM_GEM && !head_painted(FACE_FRONT))
            {
                box(0, 10, 9, 3, 4, 1, 32, TILE_PLATE, RGB15(30, 25, 9)); // Csat
                box(0, 11, 10, 1, 2, 1, 32, TILE_LEATHER, shade);
            }
            break;
        case HAT_TURBAN:
            shell_part(0, 10, 0, 10, 4, 9, 31, TILE_STRIPES, g->main, 9, 16, false);
            turned(0, 13, 0, 0, 700); // Egymásra tekert sávok
            shell_part(0, 0, 0, 10, 3, 9, 26, TILE_CLOTH, light, 4, 9, false);
            done();
            turned(0, 15, 0, 0, -600);
            shell_part(0, 0, 0, 7, 3, 7, 20, TILE_STRIPES, g->main, 0, 4, true);
            done();
            box(0, 17, 0, 2, 2, 2, 18, TILE_CLOTH, g->trim);
            lock(6, 11, -8, -500, 700, 2, 13, 1, 26, TILE_CLOTH, g->trim); // Lelógó vége
            if (!head_painted(FACE_FRONT))
            {
                box(0, 11, 9, 2, 4, 1, 24, TILE_PLATE, g->trim);
                box(0, 12, 10, 1, 2, 1, 24, TILE_PLAIN, g->gem);
            }
            spike(0, 15, 8, -500, 0, 1, 7 + g->size, 1, 8, WHITE);
            return;
        case HAT_MITRE:
            box(0, 10, 0, 9, 3, 8, 32, g->tile, g->main);
            box(0, 10, 0, 10, 2, 9, 32, TILE_ENGRAVED, g->trim);
            skin_part(0, 10, 0, 10, 2, 9, 32, (const int8_t[5]){ -1, FACE_LEFT, -1, FACE_RIGHT, -1 }, 0, 2, 0, 16);
            for (int side = -1; side <= 1; side += 2) // Két csúcsos lap
            {
                box(0, 13, side * 5, 9, 5, 2, 33, g->tile, side > 0 ? light : shade);
                box(0, 18, side * 5, 9, 7 + g->size, 2, 2, g->tile, side > 0 ? light : shade);
                const int8_t flap[5] = { side > 0 ? FACE_FRONT : -1, -1, side < 0 ? FACE_BACK : -1, -1, -1 };
                skin_part(0, 13, side * 5, 9, 5, 2, 33, flap, 0, 5, 9, 16);
                skin_part(0, 18, side * 5, 9, 7 + g->size, 2, 2, flap, 0, 7 + g->size, 0, 9);
                lock(side * 4, 10, -9, -400, side * 200, 2, 14, 1, 34, TILE_CLOTH, g->trim); // Szalagok
            }
            box(0, 12, 0, 8, 4, 4, 26, TILE_CLOTH, g->gem);
            skin_part(0, 12, 0, 8, 4, 4, 26, only_top, 0, 4, 0, 16);
            if (head_painted(FACE_FRONT))
                break;
            box(0, 12, 7, 1, 9 + g->size, 1, 30, TILE_PLAIN, g->trim);
            box(0, 16, 7, 4, 2, 1, 30, TILE_PLAIN, g->trim);
            break;
        case HAT_JESTER:
            shell(0, 10, 0, 9, 4, 8, 28, TILE_CHECKS, g->main);
            box(0, 10, 0, 10, 1, 9, 31, TILE_PLAIN, g->trim);
            for (int i = -1; i <= 1; i++)
            {
                rgb tint = i ? (i < 0 ? g->main : g->trim) : g->gem;
                turned(i * 5, 13, i ? 0 : -3, i ? 0 : -3500, i * -4300);
                box(0, 0, 0, 4, 6, 4, 24, TILE_CLOTH, tint);
                skin_part(0, 0, 0, 4, 6, 4, 24, all_top, 0, 6, 0, 16); // A teteje a három szarva
                glTranslatef32(0, 5 * UNIT, 0);
                if (i)
                    glRotateZi(i * -5200);
                else
                    glRotateXi(-5200);
                box(0, 0, 0, 3, 8, 3, 8, TILE_CLOTH, gfx_mix(tint, WHITE, 5));
                box(0, 8, 0, 2, 3, 2, 24, TILE_RIVET, RGB15(31, 25, 6)); // Csörgő
                done();
            }
            break;
        case HAT_BAND:
            shell(0, 10, 0, 9, 3, 9, 32, g->tile, g->rag ? g->main : g->trim);
            box(3, 10, -9, 2, 3, 1, 24, g->tile, g->main); // Csomó
            lock(2, 11, -9, -900, -900, 2, 9, 1, 26, g->tile, g->main);
            lock(4, 11, -9, -600, 1100, 1, 7, 1, 26, g->tile, shade);
            if (g->rag)
                return;
            break;
        default: // Mély csuklya
            shell_part(0, 10, 0, 10, 5, 9, 29, g->tile, g->main, 6, 16, false);
            shell_part(0, 15, -1, 8, 3, 7, 20, g->tile, light, 0, 6, true);
            box(0, -3, -7, 9, 14, 2, 33, g->tile, g->main);
            for (int side = -1; side <= 1; side += 2)
            {
                box(side * 9, -3, 0, 1, 14, 8, 33, g->tile, shade);
                box(side * 9, -2, 8, 1, 13, 1, 32, TILE_STITCH, g->trim); // Hímzett szél
            }
            if (!head_painted(FACE_FRONT))
                box(0, 10, 9, 10, 2, 1, 32, TILE_STITCH, g->trim);
            box(0, -5, 0, 10, 3, 8, 28, g->tile, g->main);
            lock(0, 16, -6, -4200, 0, 5, 9, 3, 2, g->tile, shade);
            return;
    }
    jewel(g, g->shape == HAT_BAND ? 10 : 11, 9);
}

void kobold_head(const KoboldLook *look, const Item *head)
{
    rgb skin = look_color(look, LOOK_SKIN);
    int tile = kobold_skin_tile(look);
    const ItemDef *def = content_item(head->base_id);
    Gear g = { 0 };
    if (def)
        g = gear_of(head);
    // A fejpánt és a korona nyitott: kilátszik belőle a teljes haj.
    bool open = def && ((def->kind == KIND_CLOTH && g.shape == HAT_BAND) || (g.rag && def->kind == KIND_CLOTH));

    box(0, 0, 0, 8, 12, 7, 28, tile, skin);
    box(0, 1, 9, 4, 4, 3, 26, TILE_SKIN, gfx_mix(skin, WHITE, 8));
    draw_face(look);
    sticker(TILE_MOUTH + look->mouth, WHITE, 4 * UNIT + 16, 0, 5 * UNIT, 12 * UNIT + 10, 12 * UNIT - 20, 5, 14);
    draw_nose(look, skin);
    draw_ears(look, skin);
    draw_beard(look);
    // A zárt csuklya alatt nincs hely: a haj átütne rajta.
    bool shut = def && ((def->kind == KIND_MAIL) || (def->kind == KIND_LEATHER && g.shape != HOOD_FEATHER && g.shape != HOOD_BANDIT)
                        || (def->kind == KIND_CLOTH && !open && g.shape == HAT_COWL));
    if (!shut)
        draw_hair(look, def && !open);
    draw_horns(look); // A fajta jele: a sisakot is átfúrja
    if (!def)
        return;
    switch (def->kind)
    {
        case KIND_PLATE:   plate_helm(&g); break;
        case KIND_MAIL:    mail_helm(&g); break;
        case KIND_LEATHER: leather_helm(&g); break;
        default:           cloth_helm(&g); break;
    }
}
