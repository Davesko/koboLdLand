#include "kobold.h"

#include "gear.h"
#include "gfx.h"
#include "paint.h"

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

static void draw_weapon(const Item *item)
{
    Gear g = gear_of(item);
    rgb trim = g.trim, steel = g.main;
    bool legendary = g.glow;
    int more = g.size; // 0-3: ennyivel hosszabb, szélesebb

    // A kéz alatt a nyél, a z tengely mentén előre a penge.
    switch (worn_kind(item))
    {
        case KIND_SPEAR:
            box(0,-1,8,1,2,19,32,TILE_LOG,WHITE);
            box(0,-2,31,2,4,5+more,9,TILE_BLADE,steel);
            if(g.spikes) box(0,-1,24,4,2,1,20,TILE_BLADE,trim);
            if(g.cuff) box(0,-5,23,1,5,1,30,TILE_CLOTH,g.gem);
            break;
        case KIND_CROSSBOW:
            box(0,-2,6,2,4,10,32,TILE_LOG,WHITE);
            box(0,-1,12,10+more,2,2,20,TILE_PLATE,trim);
            box(0,1,11,1,1,9,10,TILE_BLADE,steel);
            break;
        case KIND_ORB:
            gfx_glow(true);
            box(0,2,7,4+more/2,9+more,4+more/2,10,TILE_GEM,g.gem);
            box(0,6,7,7,2,7,16,TILE_PLATE,trim);
            break;
        case KIND_TOTEM:
            box(-3,-8,5,2,30,2,32,TILE_LOG,WHITE);
            box(-3,19,5,6+more,5,3,23,TILE_LOG,trim);
            gfx_glow(true);
            box(-3,21,8,2,5,2,13,TILE_GEM,g.gem);
            break;
        case KIND_CHAKRAM:
            for(int s=-1;s<=1;s+=2) {
                box(s*7,0,9,1,2,7,22,TILE_BLADE,trim);
                box(0,0,9+s*7,7,2,1,22,TILE_BLADE,steel);
            }
            break;
        case KIND_HAMMER:
            box(0,-1,7,1,2,13,32,TILE_LOG,WHITE);
            box(0,-9-more/2,19,4+more/2,18+more,5,27,g.tile,steel);
            box(0,-2,24,3,4,1,12,TILE_GEM,g.gem);
            if(g.spikes) box(0,9+more/2,19,2,4,2,0,TILE_BLADE,trim);
            break;
        case KIND_SWORD:
            box(0, -1, 0, 1, 2, 4, 32, TILE_LEATHER, g.gem);
            box(0, -1, 5, 3 + more, 2, 1, 32, TILE_PLAIN, trim);
            if (g.cuff)
                box(0, -2, -4, 2, 4, 1, 26, TILE_PLAIN, g.gem);
            gfx_glow(legendary);
            box(0, -1, 15 + more, 2, 2 + (g.shape == 1), 9 + more, 26 - g.shape * 2, TILE_BLADE, legendary ? trim : steel);
            if (g.spikes)
                box(0, -1, 9, 3, 2, 2, 20, TILE_BLADE, trim);
            break;
        case KIND_AXE:
            box(0, -1, 7, 1, 2, 11, 32, TILE_LOG, WHITE);
            gfx_glow(legendary);
            box(0, -6 - more, 16, 1, 12 + more, 4, 18, TILE_BLADE, legendary ? trim : steel);
            if (g.shape & 1) // Kétélű
                box(0, -5, 10, 1, 10, 3, 18, TILE_BLADE, steel);
            if (g.spikes)
                box(0, 1, 18, 1, 6, 1, 0, TILE_BLADE, trim);
            break;
        case KIND_BOW:
            box(-3, -14, 4, 1, 8, 1, 32, TILE_STEM, trim);
            box(-3, -7, 6, 1, 14, 1, 32, TILE_STEM, trim);
            box(-3, 6, 4, 1, 8, 1, 32, TILE_STEM, trim);
            box(-3, 14, 3, 1, 2 + more, 1, 8, TILE_BLADE, steel);
            box(-3, -2, 6, 2, 4, 2, 32, TILE_LEATHER, g.gem);
            break;
        case KIND_DAGGER:
            box(0, -1, 0, 1, 2, 3, 32, TILE_LEATHER, g.gem);
            box(0, -1, 7 + more / 2, 1, 2, 5 + more / 2, 24 - g.shape * 3, TILE_BLADE, steel);
            box(0, -1, 3, 2 + (more & 1), 2, 1, 32, TILE_PLAIN, trim);
            break;
        case KIND_STAFF:
            box(-4, -10, 5, 1, 36, 1, 32, TILE_LOG, WHITE);
            gfx_glow(true);
            box(-4, 25, 5, 2 + more / 2, 6 + more, 2 + more / 2, 14, TILE_PLAIN, g.gem);
            gfx_glow(false);
            box(-4, 23, 5, 3 + g.shape / 2, 3, 3, 40, TILE_STEM, trim);
            break;
        case KIND_WAND:
            box(0, -1, 4, 1, 2, 6, 32, TILE_LOG, WHITE);
            gfx_glow(true);
            box(0, -2, 11, 2, 4 + more / 2, 2, 20, TILE_GEM, g.gem);
            break;
        case KIND_MACE:
            box(0, -1, 5, 1, 2, 9, 32, TILE_LOG, WHITE);
            box(0, -4, 15, 3 + more / 2, 8, 4, 26, g.tile, steel);
            if (g.spikes)
                box(0, 4, 15, 1, 5, 1, 0, TILE_BLADE, trim);
            break;
        default:
            break;
    }
    if(item->base_id>=ITEM_RIME && item->base_id<=ITEM_QUAKE)
    {
        // A markolat körüli rúnakövek a fegyverrel együtt fordulnak.
        gfx_glow(true);
        box(0,2,1,2,4,2,6,TILE_GEM,g.gem);
        switch(item->base_id)
        {
            case ITEM_GLACIER:
                for(int s=-1;s<=1;s+=2) box(-4+s*4,24,5,2,9,2,0,TILE_GEM,g.gem);
                break;
            case ITEM_QUAKE:
                for(int s=-1;s<=1;s+=2) box(0,s*9,19,3,4,4,22,TILE_RIBS,g.gem);
                break;
            case ITEM_COMET:
                for(int s=-1;s<=1;s+=2) box(-3,s*12,6,2,4,4,8,TILE_GEM,g.gem);
                break;
            case ITEM_SUNEDGE:
                box(0,1,16,1,1,10,12,TILE_PLAIN,RGB15(31,26,6));
                break;
            case ITEM_ORBIT:
                for(int s=-1;s<=1;s+=2) box(s*8,0,9,3,2,3,0,TILE_GEM,g.gem);
                break;
            default: break;
        }
        if(item_unique(item->base_id))
            for(int side=-1;side<=1;side+=2)
                box(side*4,1,1,1,4,1,0,TILE_GEM,g.gem);
    }
    gfx_glow(false);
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
            break;
        case PADS_LAYERED:
            box(side, -2, 0, 5, 4, 5, 28, g->tile, g->main);
            box(side, 1, 0, 6, 4, 6, 18, g->tile, g->trim);
            break;
        case PADS_SPIKED:
            box(side, 0, 0, 5, 5, 5, 20, g->tile, g->main);
            box(side * 2, 4, 0, 2, 5 + g->size * 2, 2, 0, TILE_BLADE, g->trim);
            break;
        case PADS_WING:
            box(side, 0, 0, 5, 4, 5, 22, g->tile, g->main);
            glPushMatrix();
            glTranslatef32(side * 3 * UNIT, 3 * UNIT, 0);
            glRotateZi(side * -5000);
            box(0, 0, 0, 1, 9 + g->size * 2, 5, 6, TILE_STRANDS, g->trim);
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

static void draw_shield(const Item *item)
{
    // Kívül a +x oldala látszik, az a festhető eleje.
    static const int8_t faces[5] = { FACE_LEFT, FACE_FRONT, FACE_RIGHT, FACE_BACK, FACE_EXTRA };
    Gear g = gear_of(item);
    int round = g.shape % 3;
    Box shield = { 4, -8 - g.size / 2, 0, 1, 17 + g.size, 8 + (round == 1), round == 2 ? 20 : 28,
                   g.emblem == EMBLEM_NONE ? TILE_SHIELD : g.tile, g.tile, g.tile };
    if(item->base_id>=ITEM_BRASS_SHIELD && item->base_id<=ITEM_SUN_SHIELD)
    {
        shield.d=6+g.size;
        shield.h=14+g.size*3;
        shield.y=-(int)shield.h/2;
        shield.top=item->base_id==ITEM_SUN_SHIELD?32:22;
        shield.side=g.tile;
    }
    else if (g.shape & 1)
        shield.side = TILE_SHIELD;
    gfx_box(&shield, g.main);
    gfx_paint_box(&shield, PAINT_SHIELD, faces);
    if(item->base_id>=ITEM_BRASS_SHIELD && item->base_id<=ITEM_SUN_SHIELD)
    {
        box(4,shield.y,0,2,2,shield.d,32,TILE_PLATE,g.trim);
        box(4,shield.y+shield.h-1,0,2,2,shield.d*shield.top/32,32,TILE_PLATE,g.trim);
    }
    if(gfx_face_painted(PAINT_SHIELD,FACE_FRONT)) return; // A címer teljes felülete látszódjon.
    box(5, -2, 0, 1, 5, 2, 22, TILE_PLATE, g.trim);
    if (g.spikes)
    {
        glPushMatrix();
        glTranslatef32(6 * UNIT, UNIT / 2, 0);
        glRotateZi(-8192);
        box(0, 0, 0, 1, 4 + g.spikes, 1, 0, TILE_BLADE, g.trim);
        glPopMatrix(1);
    }
}

static void draw_arm(int side, int angle, int roll, const Item equipment[SLOT_COUNT], const Gear *body,
                     const KoboldLook *look, rgb skin)
{
    static const int8_t sleeve[5] = { FACE_EXTRA, FACE_EXTRA, FACE_EXTRA, FACE_EXTRA, -1 };
    const int8_t glove[5] = { FACE_FRONT, side > 0 ? FACE_RIGHT : FACE_LEFT, FACE_BACK,
                              side > 0 ? FACE_LEFT : FACE_RIGHT, -1 };
    const Item *hands = &equipment[SLOT_HANDS];
    int tile = kobold_skin_tile(look);

    glPushMatrix();
    glTranslatef32(side * 8 * UNIT, 14 * UNIT, 0);
    glRotateXi(angle);
    glRotateZi(roll);

    // A rongyfelsőnek nincs ujja.
    if (body && !body->rag)
        panel(PAINT_BODY, sleeve, 0, -6, 0, 2, 7, 2, 32, body->tile, body->main);
    else if (body)
    {
        box(0, -6, 0, 2, 7, 2, 32, tile, skin);
        panel(PAINT_BODY, sleeve, 0, -2, 0, 3, 3, 3, 28, body->tile, body->main);
    }
    else
        box(0, -6, 0, 2, 7, 2, 32, tile, skin);
    if (hands->base_id)
    {
        Gear g = gear_of(hands);
        panel(PAINT_HANDS, glove, 0, -11, 0, 3, 5, 3, 30, g.tile, g.main);
        if (g.cuff)
            box(0, -7, 0, 4, 2 + g.size / 2, 4, 34, g.rag ? TILE_RAGS : TILE_PLAIN, g.trim);
        for (int i = 0; i < g.spikes; i++) // Bütykök
        {
            glPushMatrix();
            glTranslatef32(side * 3 * UNIT, -9 * UNIT, (i * 2 - g.spikes + 1) * UNIT);
            glRotateZi(side * -8192);
            box(0, 0, 0, 1, 4, 1, 0, TILE_BLADE, g.trim);
            glPopMatrix(1);
        }
    }
    else
        box(0, -10, 0, 2, 4, 2, 32, TILE_SKIN, skin);
    if (body)
        draw_pads(body, side);

    glTranslatef32(0, -9 * UNIT, 0);
    if (side < 0 && equipment[SLOT_WEAPON].base_id)
        draw_weapon(&equipment[SLOT_WEAPON]);

    const Item *offhand = &equipment[SLOT_OFFHAND];
    if (side > 0 && worn_kind(offhand) == KIND_SHIELD)
        draw_shield(offhand);
    else if (side > 0 && offhand->base_id)
    {
        Gear g = gear_of(offhand);
        box(2, 1, 5, 1 + g.size / 2, 3, 1, 32, TILE_PLATE, g.trim);
        gfx_glow(true);
        box(2, -4 - g.size, 5, 2, 5 + g.size, 2, 12, g.shape & 1 ? TILE_GEM : TILE_PLAIN, g.gem);
        gfx_glow(false);
    }
    glPopMatrix(1);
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
        box(0, -7, 1, 3, 3, 4, 26, TILE_SKIN, skin);
        glPopMatrix(1);
        return;
    }
    Gear g = gear_of(item);
    if (g.rag) // Térdig érő rongy, mezítláb
    {
        box(0, -7, 1, 3, 3, 4, 26, TILE_SKIN, skin);
        panel(PAINT_LEGS, leg, 0, -5, 0, 3, 5 + (side > 0), 3, 26, g.tile, g.main);
        glPopMatrix(1);
        return;
    }
    panel(PAINT_LEGS, leg, 0, -5, 0, 2 + (g.size == 3), 5, 2 + (g.size == 3), 32, g.tile, g.main);
    bool armor = worn_kind(item) == KIND_PLATE;
    panel(PAINT_LEGS, boot, 0, -7, 1, 3, 3, 4 + (g.shape & 1), 26, armor ? g.tile : TILE_LEATHER,
          armor ? g.main : gfx_mix(WHITE, g.trim, 12));
    if (g.cuff)
        box(0, -5, 0, 3, 1 + (g.size > 1), 3, 36, TILE_PLAIN, g.trim); // Csizmaszár
    if (g.crest && armor)
        box(0, -3, 2, 2, 3, 1, 20, TILE_PLATE, g.trim); // Térdvédő
    if (g.spikes > 1)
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
    if (g->emblem != EMBLEM_NONE)
        box(0, -14 - g->size, -1, 9, 2, 1, 30, TILE_PLAIN, g->trim); // Szegély
    glPopMatrix(1);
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
    panel(PAINT_BODY, faces, 0, 6, 0, width, 10, 4, 28, g->tile, g->main);
    box(0, 6, 0, width+1, 2, 5, 32, TILE_LEATHER, g->trim);
    if (g->skirt)
        box(0, 1, 0, 8, 6, 6, 24, worn_kind(item) == KIND_CLOTH ? g->tile : TILE_CLOTH,
            worn_kind(item) == KIND_CLOTH ? g->main : gfx_mix(g->gem, 0, 8));
    if (g->collar)
        box(0, 14, -1, 7, 3, 5, 36, TILE_PLAIN, g->trim);
    if (g->cape)
        draw_cape(g, moving);
    if(gfx_face_painted(PAINT_BODY,FACE_FRONT)) return;
    switch (g->emblem)
    {
        case EMBLEM_GEM:
            gfx_glow(g->glow);
            box(0, 10, 4, 2, 4, 1, 14, TILE_PLAIN, g->gem);
            gfx_glow(false);
            break;
        case EMBLEM_STRIPE:
            box(0, 1 + 7 * !g->skirt, g->skirt ? 6 : 4, 2, g->skirt ? 14 : 7, 1, 28, TILE_CLOTH, g->gem);
            break;
        case EMBLEM_CROSS:
            box(0, 9, 4, 1, 6, 1, 30, TILE_PLAIN, g->trim);
            box(0, 11, 4, 3, 2, 1, 32, TILE_PLAIN, g->trim);
            break;
        case EMBLEM_BUTTONS:
            for (int i = 0; i < 2; i++)
                box(0, 9 + i * 3, 4, 1, 1, 1, 24, TILE_PLAIN, g->trim);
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
    draw_leg(-1, left, &equipment[SLOT_LEGS], look, skin);
    draw_leg(1, right, &equipment[SLOT_LEGS], look, skin);

    int bob = pose->riding ? 0 : pose->moving ? (swing < 0 ? -swing : swing) / 40 : sway / 100;
    glTranslatef32(0, bob, 0);

    draw_torso(body, &shirt, look, skin, pose->moving);
    if (equipment[SLOT_AMULET].base_id)
    {
        Gear g = gear_of(&equipment[SLOT_AMULET]);
        box(0, 14, 5, 3, 1, 1, 32, TILE_PLAIN, g.trim);
        gfx_glow(true);
        box(0, 10, 5, 1 + (g.size == 3), 4, 1, 8 + g.shape * 4, TILE_PLAIN, g.gem);
        gfx_glow(false);
    }

    draw_tail(look, skin, sinLerp(frame * 300 + pose->stride) / 3);

    // Támadáskor a jobb kar felülről csap le. A nézőnek a -x a jobb oldala.
    int right_arm = -swing - 1200, left_arm = swing - 600;
    if (pose->attack)
    {
        int t = ATTACK_FRAMES - pose->attack;
        right_arm = t < 6 ? -2500 * t : -15000 + (t - 6) * 1200;
    }
    else if (pose->charge > 6) // Feltartva gyűjti az erőt
        right_arm = -1250 * (pose->charge < 12 ? pose->charge : 12) + sinLerp((frame * 3000) & 32767) / 12;
    if (pose->riding)
        right_arm = left_arm = -5200;
    if (pose->swimming)
        right_arm = -9000 + sway * 2, left_arm = -9000 - sway * 2;
    const Gear *sleeves = body->base_id ? &shirt : NULL;
    draw_arm(-1, right_arm, -700, equipment, sleeves, look, skin);
    draw_arm(1, left_arm, 700, equipment, sleeves, look, skin);
    glPushMatrix();
    glTranslatef32(0, 16 * UNIT, UNIT);
    glRotateXi(sway / 7);
    kobold_head(look, &equipment[SLOT_HEAD]);
    glPopMatrix(1);
    glPopMatrix(1);
}
