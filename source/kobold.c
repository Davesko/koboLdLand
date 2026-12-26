#include "kobold.h"

#include <string.h>

#define GFX_LISTS
#include "gfx.h"

#include "emote.h"
#include "gear.h"
#include "grip.h"
#include "paint.h"
#include "weapons.h"

rgb rarity_color(int rarity)
{
    static const rgb colors[] = {
        RGB15(20, 20, 21), RGB15(9, 25, 9), RGB15(8, 16, 31), RGB15(23, 10, 29), RGB15(31, 18, 3),
    };
    return colors[rarity >= 0 && rarity < 5 ? rarity : 0];
}

int kobold_skin_tile(const KoboldLook *look)
{
    return look->pattern ? TILE_PATTERN + look->pattern - 1 : TILE_SKIN;
}

static KindId worn_kind(const Item *item)
{
    const ItemDef *def = content_item(item->base_id);
    return def ? def->kind : KIND_ANY;
}

static void box(int x, int y, int z, int w, int h, int d, int top, int tile, rgb tint)
{
    Box b = { x, y, z, w, h, d, top, tile, tile, tile };
    gfx_box(&b, tint);
}

// Festhető doboz: rajta a tárgy anyaga, fölötte a festék.
static void panel(int place, const int8_t faces[5], int x, int y, int z, int w, int h, int d, int top, int tile, rgb tint)
{
    Box b = { x, y, z, w, h, d, top, tile, tile, tile };
    gfx_box(&b, tint);
    gfx_paint_box(&b, place, faces);
}

// Ugyanaz, de a rajz csak a látszó sávjára kerül, a többit más takarja.
static void panel_part(int place, const int8_t faces[5], int x, int y, int z, int w, int h, int d, int top, int tile, rgb tint, int from, int to)
{
    Box b = { x, y, z, w, h, d, top, tile, tile, tile };
    gfx_box(&b, tint);
    gfx_paint_part(&b, place, faces, from, to, 0, 16);
}

// Vállvért. A side a kobold bal (+1) vagy jobb válla.
static void draw_pads(const Gear *g, int side)
{
    if (g->lopsided && side < 0)
        return;
    switch (g->pads)
    {
        case PADS_FINS:
            for(int i=0;i<3;i++)
                box(side*(2+i),i*2-2,1-i,5-i,4,6-i,22,g->tile,i==1?g->trim:g->main);
            break;
        case PADS_GLASS:
            box(side,0,0,5,4,5,24,g->tile,g->main);
            gfx_glow(true);
            box(side*3,3,0,3,6+g->size,3,0,TILE_GEM,g->gem);
            box(side*6,1,-1,2,5,2,0,TILE_GEM,g->trim);
            gfx_glow(false);
            break;
        case PADS_LEAF:
            box(side,0,0,4,4,5,18,g->tile,g->main);
            for(int i=-1;i<=1;i+=2)
                box(side*3,2,i*2,2,5+g->size+i,3,0,TILE_LEAVES,i<0?g->main:g->trim);
            break;
        case PADS_ROUND:
            box(side, 0, 0, 5, 5, 5, 18, g->tile, g->main);
            box(side, 0, 0, 6, 1, 6, 30, TILE_PLAIN, g->trim);
            box(side * 2, 4, 0, 2, 2, 2, 20, TILE_RIVET, g->trim);
            break;
        case PADS_LAYERED:
            box(side, -3, 0, 4, 4, 4, 30, g->tile, gfx_mix(g->main, 0, 7));
            box(side, -1, 0, 5, 4, 5, 28, g->tile, g->main);
            box(side, 2, 0, 6, 4, 6, 18, g->tile, g->trim);
            break;
        case PADS_SPIKED:
            box(side, 0, 0, 5, 5, 5, 20, g->tile, g->main);
            box(side, 0, 0, 6, 1, 6, 30, TILE_RIVET, g->trim);
            box(side * 2, 4, 0, 2, 4 + g->size, 2, 0, TILE_BLADE, g->trim);
            break;
        case PADS_WING:
            box(side, 0, 0, 5, 4, 5, 22, g->tile, g->main);
            box(side, 0, 0, 6, 1, 6, 30, TILE_PLAIN, g->trim);
            glPushMatrix();
            glTranslatef32(side * 3 * UNIT, 3 * UNIT, 0);
            glRotateZi(side * -5000);
            box(0, 0, 0, 1, 9 + g->size * 2, 3, 6, TILE_STRANDS, WHITE);
            glRotateXi(-3000);
            box(0, 0, 0, 1, 7 + g->size * 2, 2, 6, TILE_STRANDS, g->trim);
            glPopMatrix(1);
            break;
        case PADS_GEM:
            box(side, 0, 0, 6, 5, 6, 20, g->tile, g->main);
            gfx_glow(g->glow);
            box(side * 2, 4, 0, 2, 4, 2, 8, TILE_PLAIN, g->gem);
            gfx_glow(false);
            break;
        default:
            break;
    }
}

static void limb(const Bone *b)
{
    glTranslatef32(b->from.x / 4, b->from.y / 4, b->from.z / 4);
    glRotateXi(b->angle);
    glRotateZi(b->roll);
    // Ha messzire nyúl, a karja vele nyúlik.
    int32_t usual = 11 * GRIP_ONE / 2;
    if (b->length > usual * 9 / 8)
        glScalef32(FX_ONE, b->length * FX_ONE / usual, FX_ONE);
}

// Könyökben hajló kar, a tenyere a megadott pontra zárul.
static void draw_arm(int side, V3 hand, const Item equipment[SLOT_COUNT], const Gear *body, const KoboldLook *look, rgb skin)
{
    static const int8_t sleeve[5] = { FACE_EXTRA, FACE_EXTRA, FACE_EXTRA, FACE_EXTRA, -1 };
    const int8_t glove[5] = { FACE_FRONT, side > 0 ? FACE_RIGHT : FACE_LEFT, FACE_BACK,
                              side > 0 ? FACE_LEFT : FACE_RIGHT, -1 };
    const Item *hands = &equipment[SLOT_HANDS];
    int tile = kobold_skin_tile(look);
    Bone bones[2];
    // A könyök kifelé és lefelé áll.
    grip_arm((V3){ side * 8 * GRIP_ONE, 14 * GRIP_ONE, 0 }, hand, (V3){ side * 2600, -3000, -1500 }, bones);

    glPushMatrix();
    limb(&bones[0]);
    // A rongyfelsőnek nincs ujja.
    if (body && !body->rag)
        panel(PAINT_BODY, sleeve, 0, -5, 0, 2, 6, 2, 32, body->tile, body->main);
    else
        box(0, -5, 0, 2, 6, 2, 32, tile, skin);
    if (body && body->rag)
        panel(PAINT_BODY, sleeve, 0, -2, 0, 3, 3, 3, 28, body->tile, body->main);
    if (body && worn_kind(&equipment[SLOT_BODY]) == KIND_PLATE)
        box(0, -6, 0, 3, 2, 3, 24, TILE_PLATE, body->trim); // Könyökvas
    if (body)
        draw_pads(body, side);
    glPopMatrix(1);

    glPushMatrix();
    limb(&bones[1]);
    if (body && !body->rag)
        panel(PAINT_BODY, sleeve, 0, -4, 0, 2, 5, 2, 34, body->tile, body->main);
    else
        box(0, -4, 0, 2, 5, 2, 34, tile, skin);
    if (hands->base_id)
    {
        Gear g = gear_of(hands);
        static const int8_t fingers[5] = { FACE_EXTRA, FACE_EXTRA, FACE_EXTRA, FACE_EXTRA, -1 };
        panel_part(PAINT_HANDS, glove, 0, -8, 0, 3, 5, 3, 30, g.tile, g.main, 1, 5);
        gfx_paint_part(&(Box){ 0, -8, 0, 3, 5, 3, 30, 0, 0, 0 }, PAINT_HANDS, fingers, 0, 1, 0, 16);
        box(-side * 2, -7, 2, 1, 2, 2, 28, g.tile, gfx_mix(g.main, 0, 5)); // Hüvelykujj
        if (g.cuff)
        {
            bool drawn = false; // A rajz fölé húzódik, hogy ne takarja
            for (int face = 0; face < FACE_EXTRA; face++)
                drawn |= gfx_face_painted(PAINT_HANDS, face);
            box(0, drawn ? -3 : -4, 0, 4, 2 + g.size / 2, 4, 34, g.rag ? TILE_RAGS : g.tile, g.trim);
            box(side * 4, -3, 0, 1, 1, 1, 28, TILE_PLATE, gfx_mix(g.trim, WHITE, 10)); // Csat
        }
        for (int i = 0; i < g.spikes; i++) // Bütykök
        {
            glPushMatrix();
            glTranslatef32(side * 3 * UNIT, -6 * UNIT, (i * 2 - g.spikes + 1) * UNIT);
            glRotateZi(side * -8192);
            box(0, 0, 0, 1, 4, 1, 0, TILE_BLADE, g.trim);
            glPopMatrix(1);
        }
    }
    else
    {
        if (body && !body->rag && worn_kind(&equipment[SLOT_BODY]) == KIND_CLOTH) // Bő ruhaujj
        {
            box(0, -5, 0, 4, 5, 4, 18, body->tile, body->main);
            box(0, -5, 0, 4, 1, 4, 32, TILE_PLAIN, body->trim);
        }
        else if (body && !body->rag)
            box(0, -4, 0, 3, 2, 3, 30, TILE_LEATHER, body->trim); // Csuklópánt
        box(0, -8, 0, 2, 4, 2, 36, TILE_SKIN, skin);
        box(-side * 2, -7, 1, 1, 2, 1, 28, TILE_SKIN, gfx_mix(skin, 0, 4));
    }
    glPopMatrix(1);
}

// Mezítláb: lábfej világos karmokkal.
static void bare_foot(rgb skin)
{
    box(0, -7, 1, 3, 3, 4, 26, TILE_SKIN, skin);
    for (int i = -1; i <= 1; i += 2)
        box(i * 2, -7, 5, 1, 1, 1, 24, TILE_PLAIN, gfx_mix(skin, WHITE, 18));
}

static bool legs_painted(void)
{
    for (int face = 0; face < FACE_EXTRA; face++)
        if (gfx_face_painted(PAINT_LEGS, face))
            return true;
    return false;
}

static void draw_leg(int side, int angle, const Item *item, const KoboldLook *look, rgb skin)
{
    const int8_t leg[5] = { FACE_FRONT, side > 0 ? FACE_RIGHT : FACE_LEFT, FACE_BACK,
                            side > 0 ? FACE_LEFT : FACE_RIGHT, -1 };
    static const int8_t boot[5] = { FACE_EXTRA, FACE_EXTRA, FACE_EXTRA, FACE_EXTRA, FACE_EXTRA };
    glPushMatrix();
    glTranslatef32(side * 3 * UNIT, 7 * UNIT, 0);
    glRotateXi(angle);
    if (!item->base_id)
    {
        box(0, -5, 0, 2, 5, 2, 32, kobold_skin_tile(look), skin);
        bare_foot(skin);
        glPopMatrix(1);
        return;
    }
    Gear g = gear_of(item);
    if (g.rag) // Térdig érő rongy, mezítláb
    {
        bare_foot(skin);
        panel_part(PAINT_LEGS, leg, 0, -5, 0, 3, 5 + (side > 0), 3, 26, g.tile, g.main, 0, 4);
        glPopMatrix(1);
        return;
    }
    // A lába alját a csizma, a tetejét a ruha takarja. Amire rajzolt, arról lekerül a dísz.
    panel_part(PAINT_LEGS, leg, 0, -5, 0, 2 + (g.size == 3), 5, 2 + (g.size == 3), 32, g.tile, g.main, 0, 4);
    bool drawn = legs_painted();
    bool armor = worn_kind(item) == KIND_PLATE;
    panel(PAINT_LEGS, boot, 0, -7, 1, 3, drawn ? 2 : 3, 4 + (g.shape & 1), 26, armor ? g.tile : TILE_LEATHER,
          armor ? g.main : gfx_mix(WHITE, g.trim, 12));
    box(0, -7, 1, 4, 1, 5 + (g.shape & 1), 30, TILE_LEATHER, RGB15(13, 9, 7)); // Talp
    if (g.cuff && !drawn)
        box(0, -4, 0, 3, 1 + (g.size > 1), 3, 36, armor ? TILE_RIVET : TILE_STITCH, g.trim); // Csizmaszár
    if (!armor)
        box(side * 3, -6, 2, 1, 1, 1, 30, TILE_PLATE, RGB15(28, 24, 11)); // Csat az oldalán
    if (g.crest && armor && !drawn)
        box(0, -3, 2, 2, 3, 1, 20, TILE_PLATE, g.trim); // Térdvédő
    if (g.spikes > 1 && !drawn)
        box(0, -2, 3, 1, 1, 3, 32, TILE_BLADE, g.trim);
    glPopMatrix(1);
}

static void draw_cape(const Gear *g, int moving)
{
    glPushMatrix();
    glTranslatef32(0, 17 * UNIT, -5 * UNIT);
    glRotateXi(moving * 90);
    Box cape = { 0, -14 - g->size, -1, 8, 14 + g->size, 1, 21, TILE_CLOTH, TILE_CLOTH, TILE_CLOTH };
    gfx_box(&cape, g->gem);
    // Hátul a köpeny látszik, nem a ruha: a hátára festett rajz ide kerül.
    static const int8_t back[5] = { -1, -1, FACE_BACK, -1, -1 };
    gfx_paint_part(&cape, PAINT_BODY, back, 2, 10 + g->size, 0, 16);
    box(0, -4, 0, 8, 5, 2, 26, TILE_CLOTH, gfx_mix(g->gem, 0, 7)); // Vállra terülő réteg
    for (int side = -1; side <= 1 && !gfx_face_painted(PAINT_BODY, FACE_BACK); side += 2) // Redők
        box(side * 4, -13 - g->size, -2, 1, 10 + g->size, 1, 16, TILE_CLOTH, gfx_mix(g->gem, 0, 5));
    if (g->emblem != EMBLEM_NONE)
        box(0, -14 - g->size, -1, 9, 2, 1, 30, TILE_PLAIN, g->trim); // Szegély
    glPopMatrix(1);
}

// A Bozontos bundája a ruha alól is kilóg: gallér, bokaszőr, mellszőr.
static void draw_fur(const KoboldLook *look, bool dressed)
{
    rgb fur = look_color(look, LOOK_HAIR_COLOR), light = gfx_mix(fur, WHITE, 7);
    box(0, 12, 0, 8, 5, 6, 24, TILE_STRANDS, fur);
    if (!gfx_face_painted(PAINT_BODY, FACE_FRONT)) // A mellszőr ne lógjon a rajzra
        box(0, 9, 4, 4, 5, 1, 30, TILE_STRANDS, light);
    if (!dressed)
        box(0, 5, 0, 7, 8, 5, 28, TILE_STRANDS, fur);
    for (int side = -1; side <= 1 && !legs_painted(); side += 2)
        box(side * 3, 0, 0, 3, 4, 3, 24, TILE_STRANDS, fur);
}

static void draw_torso(const Item *item, const Gear *g, const KoboldLook *look, rgb skin, int moving)
{
    static const int8_t faces[5] = { FACE_FRONT, FACE_LEFT, FACE_BACK, FACE_RIGHT, -1 };
    if (!item->base_id)
    {
        box(0, 6, 0, 6, 10, 4, 28, kobold_skin_tile(look), skin);
        box(0, 5, 0, 5, 3, 5, 30, TILE_RAGS, RGB15(14, 11, 8)); // Ágyékkötő
        return;
    }
    if (g->rag)
    {
        box(0, 6, 0, 6, 10, 4, 28, TILE_SKIN, skin);
        panel(PAINT_BODY, faces, 0, 5, 0, 7, 9, 5, 26, g->tile, g->main);
        box(0, 7, 0, 7, 1, 5, 32, TILE_LOG, RGB15(24, 18, 9)); // Madzag
        return;
    }
    bool suit=item->base_id>=ITEM_BRASS_HEAD && item->base_id<=ITEM_OPAL_LEGS;
    int width=suit ? 5+(g->size+1)/2 : 6;
    KindId kind = worn_kind(item);
    rgb light = gfx_mix(g->main, WHITE, 5), shade = gfx_mix(g->main, 0, 7), metal = gfx_mix(g->trim, WHITE, 10);
    int girth = kind == KIND_MAIL ? 6 : 5; // Az öv mindig a ruha fölött fut
    // Az öv fölött és a gallér alatt látszik, a rajz alsó fele a szoknyán folytatódik.
    int8_t cloth[5];
    memcpy(cloth, faces, sizeof(cloth));
    if (g->cape)
        cloth[2] = -1; // Az a köpenyre kerül
    Box chest = { 0, 6, 0, width, 10, 4, 28, g->tile, g->tile, g->tile };
    gfx_box(&chest, g->main);
    gfx_paint_part(&chest, PAINT_BODY, cloth, 2, look_breed(look) == BREED_SHAGGY ? 6 : g->collar ? 8 : 10, 0, g->skirt ? 8 : 16);
    box(0, 6, 0, width+1, 2, girth, 32, TILE_LEATHER, g->trim);
    box(0, 6, girth, 2, 2, 1, 32, TILE_PLATE, metal); // Csat
    if (g->skirt)
    {
        box(0, 1, 0, 8, 6, 6, 24, kind == KIND_CLOTH ? g->tile : TILE_CLOTH, kind == KIND_CLOTH ? g->main : gfx_mix(g->gem, 0, 8));
        gfx_paint_part(&(Box){ 0, 1, 0, 8, 6, 6, 24, 0, 0, 0 }, PAINT_BODY, cloth, 1, 5, 8, 16);
        box(0, 1, 0, 9, 1, 7, 30, TILE_STITCH, g->trim); // Szegély
    }
    else if (kind == KIND_PLATE)
        for (int side = -1; side <= 1; side += 2) // Kétfelé nyíló combvédő
        {
            box(side * 4, 4, 0, 3, 3, 5, 29, g->tile, g->main);
            box(side * 5, 2, 0, 3, 3, 5, 30, g->tile, shade);
        }
    else if (kind == KIND_LEATHER)
        box(0, 3, 0, width, 4, 5, 28, g->tile, shade); // Kabátalj
    if (g->collar)
    {
        box(0, 14, -1, 7, 3, 5, 36, kind == KIND_PLATE ? g->tile : TILE_STITCH, g->trim);
        if (kind == KIND_CLOTH)
            box(0, 15, -5, 7, 4, 1, 36, g->tile, light); // Magas gallér hátul
    }
    if (g->cape)
    {
        draw_cape(g, moving);
        for (int side = -1; side <= 1; side += 2)
            box(side * 5, 14, 4, 1, 2, 1, 26, TILE_PLATE, metal); // Köpenycsat
    }
    if(gfx_face_painted(PAINT_BODY,FACE_FRONT)) return;
    int front = 4;
    switch (kind)
    {
        case KIND_PLATE: // Domború mellvért
            box(0, 9, 2, 5, 6, 3, 28, g->tile, light);
            front = 5;
            break;
        case KIND_MAIL: // Köpönyeg a láncing fölött, elöl-hátul
            if (gfx_face_painted(PAINT_BODY, FACE_BACK))
                break;
            box(0, 2, 0, 4, 13, 5, 28, TILE_CLOTH, gfx_mix(g->gem, 0, 6));
            box(0, 2, 0, 5, 1, 6, 30, TILE_STITCH, g->trim);
            front = 5;
            break;
        case KIND_LEATHER: // Vállszíj és övtáska
            for (int z = gfx_face_painted(PAINT_BODY, FACE_BACK) ? 4 : -4; z <= 4; z += 8)
            {
                glPushMatrix();
                glTranslatef32(-5 * UNIT, 15 * UNIT, z * UNIT);
                glRotateZi(16384 + 3900);
                box(0, 0, 0, 1, 12, 1, 32, TILE_STITCH, g->trim);
                glPopMatrix(1);
            }
            box(-5, 3, 5, 2, 3, 2, 32, TILE_LEATHER, gfx_mix(g->trim, WHITE, 6));
            box(-5, 5, 5, 2, 1, 2, 38, TILE_LEATHER, g->trim);
            break;
        case KIND_CLOTH: // Hajtóka, és lelógó öv
            for (int side = -1; side <= 1; side += 2)
            {
                glPushMatrix();
                glTranslatef32(side * 4 * UNIT, 16 * UNIT, 4 * UNIT);
                glRotateZi(16384 - side * 2300);
                box(0, 0, 0, 1, 9, 1, 24, TILE_PLAIN, g->trim);
                glPopMatrix(1);
            }
            if (g->skirt)
                box(3, 2, 6, 1, 5, 1, 24, TILE_CLOTH, g->trim);
            break;
        default:
            break;
    }
    switch (g->emblem)
    {
        case EMBLEM_GEM:
            gfx_glow(g->glow);
            box(0, 10, front + 1, 2, 4, 1, 14, TILE_PLAIN, g->gem);
            gfx_glow(false);
            break;
        case EMBLEM_STRIPE:
            box(0, 9, front, 2, 6, 1, 28, TILE_CLOTH, g->gem);
            if (g->skirt)
                box(0, 1, 6, 2, 5, 1, 26, TILE_CLOTH, g->gem);
            break;
        case EMBLEM_CROSS:
            box(0, 9, front, 1, 6, 1, 30, TILE_PLAIN, g->trim);
            box(0, 11, front, 3, 2, 1, 32, TILE_PLAIN, g->trim);
            break;
        case EMBLEM_BUTTONS:
            for (int i = 0; i < 2; i++)
                box(0, 9 + i * 3, front, 1, 1, 1, 24, TILE_PLAIN, g->trim);
            break;
        default:
            break;
    }
}

static void draw_tail(const KoboldLook *look, rgb skin, int wag)
{
    if (look->tail == TAIL_NONE)
        return;
    int tile = kobold_skin_tile(look);
    rgb tuft = look_color(look, LOOK_HAIR_COLOR);
    glPushMatrix();
    glTranslatef32(0, 7 * UNIT, -4 * UNIT);
    glRotateYi(wag);
    glRotateXi(-11000);
    switch (look->tail)
    {
        case TAIL_THICK:
            box(0, 0, 0, 4, 14, 4, 10, tile, skin);
            break;
        case TAIL_SPIKED:
            box(0, 0, 0, 2, 15, 2, 12, tile, skin);
            for (int i = 0; i < 3; i++)
            {
                glPushMatrix();
                glTranslatef32(0, (3 + i * 4) * UNIT, UNIT);
                glRotateXi(7000);
                box(0, 0, 0, 1, 5 - i, 1, 0, TILE_STEM, look_color(look, LOOK_HORN_COLOR));
                glPopMatrix(1);
            }
            break;
        case TAIL_TUFT:
            box(0, 0, 0, 1, 14, 1, 30, tile, skin);
            box(0, 12, 0, 3, 7, 3, 8, TILE_STRANDS, tuft);
            break;
        case TAIL_STUB:
            box(0, 0, 0, 3, 5, 3, 16, tile, skin);
            break;
        case TAIL_DEVIL:
            box(0, 0, 0, 1, 16, 1, 26, tile, skin);
            box(0, 15, 0, 4, 5, 1, 0, TILE_PLAIN, look_color(look, LOOK_HORN_COLOR));
            break;
        case TAIL_FOX:
            box(0, 0, 0, 2, 6, 2, 60, TILE_STRANDS, tuft);
            box(0, 6, 0, 4, 10, 4, 6, TILE_STRANDS, tuft);
            box(0, 13, 0, 2, 5, 2, 0, TILE_STRANDS, WHITE);
            break;
        default:
            box(0, 0, 0, 2, 15, 2, 8, tile, skin);
            break;
    }
    glPopMatrix(1);
}

void kobold_draw(const KoboldLook *look, const Item equipment[SLOT_COUNT],
                 const KoboldPose *pose, int32_t x, int32_t y, int32_t z,
                 int16_t yaw, int frame)
{
    rgb skin = look_color(look, LOOK_SKIN);
    const Item *body = &equipment[SLOT_BODY];
    Gear shirt = gear_of(body);
    int swing = fx_mul(sinLerp(pose->stride), pose->moving * 160);
    int sway = sinLerp(frame * 180) * (31 - pose->moving) / 31; // Lassú bólogatás

    gfx_detail(x, z, FX_ONE);
    glPushMatrix();
    gfx_translate(x, y, z);
    glRotateYi(yaw);
    // Alkat: szélesség, magasság százalékban
    static const uint8_t sizes[BUILD_COUNT][2] = { { 100, 100 }, { 86, 105 }, { 118, 95 }, { 112, 112 }, { 86, 84 } };
    const uint8_t *size = sizes[look->build < BUILD_COUNT ? look->build : 0];
    if (look->build)
        glScalef32(FX_ONE * size[0] / 100, FX_ONE * size[1] / 100, FX_ONE * size[0] / 100);

    if (pose->roll)
    {
        glTranslatef32(0, 17 * UNIT, 0);
        glRotateXi((ROLL_FRAMES - pose->roll) * 32768 / ROLL_FRAMES);
        glTranslatef32(0, -14 * UNIT, 0);
    }
    else if (pose->swimming)
        glRotateXi(3000);
    else if (pose->moving)
        glRotateXi(pose->moving * (pose->riding ? 70 : 40));

    int left = swing, right = -swing;
    if (pose->airborne)
        left = 4000, right = -3000;
    if (pose->riding)
        left = right = -5600;
    if (pose->sitting)
    {
        glTranslatef32(0, -UNIT / 2, 0);
        left = right = -7400;
    }
    const Item *weapon = &equipment[SLOT_WEAPON], *offhand = &equipment[SLOT_OFFHAND];
    Grip grip;
    EmoteBody mood;
    grip_pose(&grip, weapon->base_id ? worn_kind(weapon) : KIND_ANY, offhand->base_id != 0, pose, frame);
    emote_pose(look, pose, &grip, &mood);
    if (pose->emote)
    {
        left = mood.left;
        right = mood.right;
        glTranslatef32(0, mood.hop, 0);
        glRotateYi(mood.turn);
        glRotateZi(mood.tilt);
        glRotateXi(mood.lean);
    }
    draw_leg(-1, left, &equipment[SLOT_LEGS], look, skin);
    draw_leg(1, right, &equipment[SLOT_LEGS], look, skin);

    int bob = pose->riding ? 0 : pose->moving ? (swing < 0 ? -swing : swing) / 40 : sway / 100;
    glTranslatef32(0, bob, 0);

    // A csípője fölött dől és csavarodik, a lába áll.
    glPushMatrix();
    glTranslatef32(0, 6 * UNIT, 0);
    glRotateXi(grip.lean);
    glTranslatef32(0, -6 * UNIT, 0);
    draw_tail(look, skin, sinLerp(frame * 300 + pose->stride) / 3);

    glPushMatrix();
    glRotateYi(grip.body);
    draw_torso(body, &shirt, look, skin, pose->moving);
    if (look_breed(look) == BREED_SHAGGY)
        draw_fur(look, body->base_id != 0);
    if (equipment[SLOT_AMULET].base_id)
    {
        Gear g = gear_of(&equipment[SLOT_AMULET]);
        box(0, 14, 5, 3, 1, 1, 32, TILE_PLAIN, g.trim);
        gfx_glow(true);
        box(0, 10, 5, 1 + (g.size == 3), 4, 1, 8 + g.shape * 4, TILE_PLAIN, g.gem);
        gfx_glow(false);
    }
    const Gear *sleeves = body->base_id ? &shirt : NULL;
    draw_arm(-1, grip_turn(grip.right, -grip.body), equipment, sleeves, look, skin);
    draw_arm(1, grip_turn(grip.left, -grip.body), equipment, sleeves, look, skin);
    glPopMatrix(1);

    if (weapon->base_id)
    {
        glPushMatrix();
        if (pose->emote) // A hátán
        {
            glTranslatef32(4 * UNIT, 6 * UNIT, -6 * UNIT);
            glRotateZi(4500);
        }
        else
        {
            glTranslatef32(grip.at.x / 4, grip.at.y / 4, grip.at.z / 4);
            glRotateYi(grip.yaw);
            glRotateXi(grip.pitch);
            glRotateYi(grip.twist);
        }
        weapon_draw(weapon, &grip, frame);
        glPopMatrix(1);
    }
    if (pose->emote)
        emote_body(look, pose, &grip);
    if (offhand->base_id)
    {
        glPushMatrix();
        if (worn_kind(weapon) == KIND_BOW || grip.stowed) // Foglalt a keze: az övén lóg
            glTranslatef32(9 * UNIT, 6 * UNIT, -3 * UNIT);
        else
            glTranslatef32(grip.left.x / 4, grip.left.y / 4, grip.left.z / 4);
        glRotateYi(grip.body / 2);
        weapon_offhand(offhand, frame);
        glPopMatrix(1);
    }

    glPushMatrix();
    glTranslatef32(0, 16 * UNIT, UNIT);
    glRotateXi(sway / 7 - grip.lean + mood.nod);
    glRotateYi(mood.shake);
    glRotateZi(mood.tip);
    kobold_head(look, &equipment[SLOT_HEAD]);
    if (pose->emote)
        emote_head(look, pose);
    glPopMatrix(1);
    glPopMatrix(1);
    glPopMatrix(1);
    gfx_detail_all();
}

void kobold_far(const KoboldLook *look, const Item equipment[SLOT_COUNT])
{
    rgb skin = look_color(look, LOOK_SKIN);
    const Item *body = &equipment[SLOT_BODY], *head = &equipment[SLOT_HEAD];
    if (body->base_id)
    {
        Gear g = gear_of(body);
        box(0, 0, 0, 5, 16, 4, 34, g.tile, g.main);
    }
    else
        box(0, 0, 0, 5, 16, 4, 34, TILE_SKIN, skin);
    box(0, 16, 1, 8, 12, 7, 28, TILE_SKIN, skin);
    if (look->horns != HORNS_NONE) // A fajta messziről is látszik
        for (int side = -1; side <= 1; side += 2)
            box(side * 7, 27, 0, 1, 11, 1, 8, TILE_STEM, look_color(look, LOOK_HORN_COLOR));
    else if (look_breed(look) == BREED_SHAGGY)
        box(0, 11, 0, 8, 6, 6, 24, TILE_STRANDS, look_color(look, LOOK_HAIR_COLOR));
    if (look->ears != EARS_NONE)
        box(0, 21, -1, 14, 6, 1, 38, TILE_SKIN, gfx_mix(skin, 0, 4));
    if (head->base_id)
    {
        Gear g = gear_of(head);
        box(0, 25, 1, 9, 7, 8, 20, g.tile, g.main);
    }
    else
        box(0, 26, 0, 6, 6, 7, 22, TILE_STRANDS, look_color(look, LOOK_HAIR_COLOR));
}
