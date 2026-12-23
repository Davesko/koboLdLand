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

// A fejfedő festhető doboza.
static void shell(int x, int y, int z, int w, int h, int d, int top, int tile, rgb tint)
{
    static const int8_t faces[5] = { FACE_FRONT, FACE_LEFT, FACE_BACK, FACE_RIGHT, FACE_EXTRA };
    Box b = { x, y, z, w, h, d, top, tile, tile, tile };
    gfx_box(&b, tint);
    gfx_paint_box(&b, PAINT_HEAD, faces);
}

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

// covered: fejfedő van rajta, csak az látszik, ami kilóg alóla.
static void draw_hair(const KoboldLook *look, bool covered)
{
    rgb color = look_color(look, LOOK_HAIR_COLOR), dark = gfx_mix(color, 0, 9);
    bool cap = false; // Sapkányi haj a feje tetején
    switch (look->hair)
    {
        case HAIR_SHORT:
            cap = true;
            break;
        case HAIR_SPIKY:
            for (int i = 0; i < 5 && !covered; i++)
                box(-6 + i * 3, 10, i & 1 ? 2 : -3, 2, i & 1 ? 8 : 10, 3, 0, TILE_STRANDS, i & 1 ? color : dark);
            break;
        case HAIR_MOHAWK:
            if (!covered)
                box(0, 11, -1, 1, 9, 8, 22, TILE_STRANDS, color);
            break;
        case HAIR_DREADS:
            cap = true;
            for (int i = -1; i <= 1; i++)
                box(i * 6, -4 - (i & 1), -8, 2, 15, 1, 30, TILE_STRANDS, i ? color : dark);
            for (int side = -1; side <= 1; side += 2)
                box(side * 9, -3, -3, 1, 13, 2, 30, TILE_STRANDS, color);
            break;
        case HAIR_LONG:
            cap = true;
            box(0, -5, -8, 8, 17, 2, 28, TILE_STRANDS, color);
            for (int side = -1; side <= 1; side += 2)
                box(side * 8, -3, -3, 1, 14, 4, 30, TILE_STRANDS, dark);
            break;
        case HAIR_PONYTAIL:
            cap = true;
            turned(0, 11, -7, 3000, 0);
            box(0, -14, 0, 3, 14, 2, 24, TILE_STRANDS, color);
            done();
            break;
        case HAIR_PIGTAILS:
            cap = true;
            for (int side = -1; side <= 1; side += 2)
            {
                turned(side * 9, 9, -2, 0, side * 3000);
                box(0, -12, 0, 2, 12, 2, 26, TILE_STRANDS, color);
                box(0, -1, 0, 3, 2, 3, 32, TILE_PLAIN, RGB15(29, 8, 14));
                done();
            }
            break;
        case HAIR_BUN:
            cap = true;
            if (!covered)
                box(0, 14, -4, 4, 6, 4, 24, TILE_CURLS, dark);
            break;
        case HAIR_AFRO:
            if (!covered)
                box(0, 7, -2, 12, 13, 10, 24, TILE_CURLS, color);
            else
                box(0, 0, -7, 9, 8, 2, 30, TILE_CURLS, color);
            break;
        case HAIR_BOWL:
            if (!covered)
                box(0, 8, -1, 9, 7, 9, 22, TILE_STRANDS, color);
            break;
        case HAIR_SWEPT:
            if (!covered)
            {
                box(1, 11, -1, 8, 3, 8, 24, TILE_STRANDS, color);
                turned(8, 12, 3, 0, -9500);
                box(0, 0, 0, 2, 7, 5, 6, TILE_STRANDS, color);
                done();
            }
            break;
        case HAIR_BRAID:
            cap = true;
            for (int i = 0; i < 4; i++)
                box(0, 4 - i * 5, -8, 3 - i / 2, 5, 2, 22, TILE_STRANDS, i & 1 ? dark : color);
            break;
        case HAIR_MONK:
            if (!covered)
                box(0, 7, -1, 9, 3, 8, 32, TILE_CURLS, color);
            break;
        case HAIR_EMO:
            cap = true;
            if (!covered)
            {
                turned(-2, 12, 7, 0, 1500);
                box(-1, -7, 0, 5, 8, 1, 30, TILE_STRANDS, color);
                done();
            }
            box(-8, -2, 0, 1, 13, 4, 30, TILE_STRANDS, dark);
            break;
        case HAIR_CURLY:
            if (!covered)
                box(0, 10, -1, 9, 6, 8, 24, TILE_CURLS, color);
            for (int side = -1; side <= 1; side += 2)
                box(side * 9, 0, -2, 2, 10, 4, 24, TILE_CURLS, side < 0 ? color : dark);
            break;
        case HAIR_PUNK:
            for (int i = 0; i < 5 && !covered; i++)
            {
                turned(0, 11 - i / 3 * 3, 5 - i * 3, 2500 - i * 2800, 0);
                box(0, 0, 0, 1, 12, 2, 0, TILE_STRANDS, i & 1 ? dark : color);
                done();
            }
            break;
        case HAIR_MANE:
            box(0, -4, -7, 11, 20, 3, 24, TILE_STRANDS, color);
            for (int side = -1; side <= 1; side += 2)
                box(side * 9, -5, 0, 2, 17, 4, 24, TILE_STRANDS, dark);
            break;
        case HAIR_SAMURAI:
            if (!covered)
            {
                box(0, 11, -4, 5, 2, 5, 28, TILE_STRANDS, dark);
                box(0, 13, -5, 2, 4, 2, 28, TILE_STRANDS, color);
                box(0, 17, -3, 2, 2, 5, 24, TILE_STRANDS, color);
            }
            break;
        case HAIR_MESSY:
            cap = true;
            if (!covered)
                for (int i = 0; i < 4; i++)
                {
                    turned(-6 + i * 4, 12, i & 1 ? 3 : -4, i & 1 ? 2500 : -3500, 3000 - i * 2000);
                    box(0, 0, 0, 2, 7, 2, 4, TILE_STRANDS, i & 1 ? color : dark);
                    done();
                }
            break;
        default:
            break;
    }
    if (cap && !covered)
        box(0, 9, -1, 8, 5, 8, 24, TILE_STRANDS, color);
}

static void draw_beard(const KoboldLook *look)
{
    rgb color = look_color(look, LOOK_HAIR_COLOR), dark = gfx_mix(color, 0, 8);
    switch (look->beard)
    {
        case BEARD_GOAT:
            turned(0, 1, 10, 32768 / 2, 0);
            box(0, 0, 0, 2, 8, 2, 4, TILE_STRANDS, color);
            done();
            break;
        case BEARD_FULL:
            box(0, -5, 6, 7, 8, 4, 32, TILE_CURLS, color);
            break;
        case BEARD_MUSTACHE:
            for (int side = -1; side <= 1; side += 2)
            {
                turned(side, 4, 13, 0, side * -9500);
                box(0, 0, 0, 1, 8, 1, 4, TILE_STRANDS, color);
                done();
            }
            break;
        case BEARD_BRAIDED:
            for (int side = -1; side <= 1; side += 2)
            {
                box(side * 3, -8, 8, 1, 10, 1, 30, TILE_STRANDS, color);
                box(side * 3, -8, 8, 2, 2, 2, 30, TILE_PLAIN, RGB15(30, 24, 7));
            }
            break;
        case BEARD_SIDES:
            for (int side = -1; side <= 1; side += 2)
                box(side * 8, -3, 3, 2, 10, 4, 26, TILE_CURLS, color);
            break;
        case BEARD_CATFISH:
            for (int side = -1; side <= 1; side += 2)
            {
                turned(side * 4, 3, 11, 0, side * 2500);
                box(0, -12, 0, 1, 12, 1, 30, TILE_PLAIN, dark);
                done();
            }
            break;
        case BEARD_WIZARD:
            box(0, -5, 7, 6, 7, 3, 30, TILE_STRANDS, color);
            turned(0, -5, 7, 32768 / 2, 0);
            box(0, 0, 0, 5, 12, 2, 4, TILE_STRANDS, dark);
            done();
            break;
        default:
            break;
    }
}

// --- Fejfedők ----------------------------------------------------------------

static void spikes(const Gear *g)
{
    for (int i = 0; i < g->spikes; i++)
        box(g->spikes == 1 ? 0 : (i * 2 - g->spikes + 1) * 4, 14, 0, 1, 5 + g->size, 1, 0, TILE_BLADE, g->trim);
}

static void jewel(const Gear *g, int y, int z)
{
    if (g->emblem != EMBLEM_GEM)
        return;
    gfx_glow(g->glow);
    box(0, y, z, 1, 3, 1, 14, TILE_PLAIN, g->gem);
    gfx_glow(false);
}

static void wings(const Gear *g, int length)
{
    for (int side = -1; side <= 1; side += 2)
        for (int i = 0; i < 2; i++)
        {
            turned(side * 9, 9 + i * 2, -1, -2500, side * (-3500 + i * 1800));
            box(0, 0, 0, 1, length - i * 3, 3, 4, TILE_STRANDS, i ? g->trim : gfx_mix(WHITE, g->trim, 8));
            done();
        }
}

static void plate_helm(const Gear *g)
{
    int crest = 5 + g->size * 2;
    switch (g->shape)
    {
        case HELM_HORNED:
            shell(0, 8, -1, 9, 7, 8, 22, g->tile, g->main);
            for (int side = -1; side <= 1; side += 2)
            {
                turned(side * 9, 10, 0, 0, side * -5500);
                box(0, 0, 0, 2, 8 + g->size * 2, 2, 2, TILE_STEM, RGB15(29, 26, 19));
                done();
            }
            break;
        case HELM_SPIKED:
            shell(0, 8, -1, 9, 7, 8, 20, g->tile, g->main);
            box(0, 14, -1, 2, 2, 2, 28, TILE_PLATE, g->trim);
            box(0, 16, -1, 1, 5 + g->size * 2, 1, 0, TILE_BLADE, g->trim);
            break;
        case HELM_WINGED:
            shell(0, 8, -1, 9, 6, 8, 24, g->tile, g->main);
            wings(g, 11 + g->size * 2);
            break;
        case HELM_CROWN:
            shell(0, 9, -1, 9, 4, 8, 33, TILE_ENGRAVED, gfx_mix(g->main, g->trim, 16));
            for (int i = 0; i < 5; i++)
                box(-8 + i * 4, 13, i & 1 ? -8 : 6, 1, i == 2 ? 7 : 4 + g->size, 1, 4, TILE_PLATE, g->trim);
            break;
        case HELM_VISOR:
            shell(0, 7, -1, 9, 8, 8, 24, g->tile, g->main);
            box(0, 11, 7, 7, 2, 2, 28, TILE_RIBS, g->trim);
            if (g->crest)
                box(0, 14, -4, 1, crest, 5, 34, TILE_STRANDS, g->gem);
            break;
        default:
            shell(0, 8, -1, 9, 7, 8, 22, g->tile, g->main);
            for (int side = -1; side <= 1; side += 2)
                box(side * 9, 0, 2, 1, 9, 4, 26, g->tile, g->main); // Arcvédő
            if (g->crest)
                box(0, 13, -1, 1, crest, 7, 20, TILE_STRANDS, g->trim);
            break;
    }
    if (g->shape != HELM_CROWN)
        box(0, 7, -1, 10, 2, 9, 32, TILE_PLAIN, g->trim); // Pánt
    jewel(g, 8, 9);
    if (g->shape == HELM_WINGED || g->shape == HELM_HORNED)
        spikes(g);
}

static void mail_helm(const Gear *g)
{
    switch (g->shape)
    {
        case COIF_NASAL:
            shell(0, 9, -1, 9, 6, 8, 16, TILE_PLATE, g->trim);
            box(0, 3, 8, 1, 7, 1, 32, TILE_PLATE, g->trim);
            break;
        case COIF_KETTLE:
            shell(0, 10, -1, 9, 5, 8, 18, TILE_RIVET, g->trim);
            box(0, 9, -1, 13, 1, 12, 30, TILE_PLATE, g->trim);
            break;
        case COIF_RIDGE:
            shell(0, 8, -1, 9, 7, 8, 22, g->tile, g->main);
            box(0, 12, -1, 1, 5, 8, 24, TILE_PLATE, g->trim);
            break;
        default:
            shell(0, 8, -1, 9, 6, 8, 22, g->tile, g->main);
            box(0, 8, -1, 10, 1, 9, 32, TILE_PLAIN, g->trim);
            break;
    }
    box(0, -2, -7, 9, 11, 2, 30, g->tile, g->main); // Nyakvédő
    for (int side = -1; side <= 1 && g->shape != COIF_RIDGE; side += 2)
        box(side * 9, -2, -1, 1, 11, 5, 30, g->tile, g->main);
    jewel(g, 10, 8);
    spikes(g);
}

static void leather_helm(const Gear *g)
{
    switch (g->shape)
    {
        case HOOD_FEATHER:
            shell(0, 9, -1, 9, 6, 8, 20, g->tile, g->main);
            box(0, 9, 1, 11, 1, 11, 28, g->tile, g->main);
            turned(8, 11, -2, -3000, -1500);
            box(0, 0, 0, 1, 10 + g->size * 2, 3, 6, TILE_STRANDS, g->gem);
            done();
            break;
        case HOOD_BANDIT:
            shell(0, 9, -1, 9, 5, 8, 24, g->tile, g->main);
            box(0, 0, 9, 5, 5, 4, 28, TILE_CLOTH, g->trim); // Kendő az orrán
            turned(6, 8, -9, 2500, 1500);
            box(0, -9, 0, 2, 9, 1, 24, TILE_CLOTH, g->trim);
            done();
            break;
        case HOOD_GOGGLES:
            shell(0, 9, -1, 9, 6, 8, 22, g->tile, g->main);
            for (int side = -1; side <= 1; side += 2)
            {
                box(side * 4, 9, 8, 3, 5, 2, 28, TILE_PLATE, g->trim);
                box(side * 4, 10, 10, 2, 3, 1, 30, TILE_PLAIN, g->gem);
            }
            break;
        case HOOD_EARED:
            shell(0, 8, -1, 9, 7, 8, 22, TILE_STRANDS, g->main);
            for (int side = -1; side <= 1; side += 2)
                box(side * 6, 14, -1, 3, 5, 1, 8, TILE_STRANDS, g->main);
            box(0, -4, -8, 6, 13, 1, 26, TILE_STRANDS, g->main);
            break;
        default:
            shell(0, 8, -1, 9, 7, 8, 20, g->tile, g->main);
            box(0, -2, -7, 9, 11, 2, 30, g->tile, g->main);
            box(0, 8, -1, 10, 1, 9, 32, TILE_STITCH, g->trim);
            break;
    }
    spikes(g);
}

static void cloth_helm(const Gear *g)
{
    switch (g->shape)
    {
        case HAT_WIZARD:
            box(0, 11, 0, 13, 1, 12, 32, g->tile, g->main);
            shell(0, 12, -1, 7, 13 + g->size * 3, 7, 3, g->tile, g->main);
            box(0, 12, -1, 8, 2, 8, 30, TILE_PLAIN, g->trim);
            break;
        case HAT_TURBAN:
            shell(0, 9, -1, 10, 6, 9, 26, TILE_STRIPES, g->main);
            box(0, 14, -1, 7, 4, 6, 20, TILE_CLOTH, g->main);
            box(0, 11, 8, 2, 4, 1, 24, TILE_PLAIN, g->gem);
            break;
        case HAT_MITRE:
            shell(0, 9, 0, 8, 12 + g->size * 2, 5, 12, g->tile, g->main);
            box(0, 9, 0, 9, 2, 6, 32, TILE_PLAIN, g->trim);
            break;
        case HAT_JESTER:
            shell(0, 9, -1, 9, 5, 8, 24, TILE_CHECKS, g->main);
            for (int side = -1; side <= 1; side += 2)
            {
                turned(side * 6, 13, -1, 0, side * -5000);
                box(0, 0, 0, 3, 10, 3, 6, TILE_CLOTH, side < 0 ? g->main : g->trim);
                box(0, 10, 0, 2, 3, 2, 22, TILE_PLAIN, RGB15(31, 25, 6));
                done();
            }
            break;
        case HAT_BAND:
            shell(0, 8, -1, 9, 3, 8, 32, g->tile, g->rag ? g->main : g->trim);
            turned(3, 9, -9, 2000, 1500);
            box(0, -9, 0, 2, 9, 1, 26, g->tile, g->main);
            done();
            break;
        default:
            shell(0, 7, -1, 10, 9, 9, 18, g->tile, g->main);
            box(0, -3, -7, 9, 12, 2, 32, g->tile, g->main);
            break;
    }
    jewel(g, 11, g->shape == HAT_WIZARD ? 8 : 9);
}

void kobold_head(const KoboldLook *look, const Item *head)
{
    rgb skin = look_color(look, LOOK_SKIN);
    int tile = kobold_skin_tile(look);
    const ItemDef *def = content_item(head->base_id);

    box(0, 0, 0, 8, 12, 7, 28, tile, skin);
    box(0, 1, 9, 4, 4, 3, 26, TILE_SKIN, gfx_mix(skin, WHITE, 8));
    draw_face(look);
    sticker(TILE_MOUTH + look->mouth, WHITE, 4 * UNIT + 16, 0, 5 * UNIT, 12 * UNIT + 10, 12 * UNIT - 20, 5, 14);
    draw_nose(look, skin);
    draw_ears(look, skin);
    draw_beard(look);
    draw_hair(look, def);
    if (!def)
    {
        draw_horns(look);
        return;
    }
    // A szarv a legtöbb sisak alól kilóg, a csúcsos kalapból nem.
    if (def->kind != KIND_CLOTH && look->horns != HORNS_ROW && look->horns != HORNS_CROWN)
        draw_horns(look);
    Gear g = gear_of(head);
    switch (def->kind)
    {
        case KIND_PLATE:   plate_helm(&g); break;
        case KIND_MAIL:    mail_helm(&g); break;
        case KIND_LEATHER: leather_helm(&g); break;
        default:           cloth_helm(&g); break;
    }
}
