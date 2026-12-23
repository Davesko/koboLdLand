#include "kobold.h"

#include "gfx.h"

static const rgb skins[SKIN_COUNT] = {
    RGB15(15, 23, 9), RGB15(26, 12, 8), RGB15(24, 17, 9),
    RGB15(9, 20, 21), RGB15(19, 12, 24), RGB15(27, 23, 12),
};

rgb rarity_color(int rarity)
{
    static const rgb colors[] = {
        RGB15(20, 20, 21), RGB15(9, 25, 9), RGB15(8, 16, 31), RGB15(23, 10, 29), RGB15(31, 18, 3),
    };
    return colors[rarity >= 0 && rarity < 5 ? rarity : 0];
}

static KindId worn_kind(const Item *item)
{
    const ItemDef *def = content_item(item->base_id);
    return def ? def->kind : KIND_ANY;
}

static int armor_tile(KindId kind)
{
    switch (kind)
    {
        case KIND_PLATE:   return TILE_PLATE;
        case KIND_MAIL:    return TILE_MAIL;
        case KIND_LEATHER: return TILE_LEATHER;
        default:           return TILE_CLOTH;
    }
}

// Páncél színe: a fém és a bőr a saját színét kapja, a szövet a ritkaságét.
static rgb armor_tint(const Item *item)
{
    rgb color = rarity_color(item->rarity);
    if (item->base_id == 0)
        return RGB15(14, 11, 8); // Rongy
    return worn_kind(item) == KIND_CLOTH ? gfx_mix(color, RGB15(18, 6, 20), 10)
                                         : gfx_mix(WHITE, color, 9);
}

static void box(int x, int y, int z, int w, int h, int d, int top, int tile, rgb tint)
{
    Box b = { x, y, z, w, h, d, top, tile, tile, tile };
    gfx_box(&b, tint);
}

static void draw_weapon(const Item *item)
{
    rgb trim = rarity_color(item->rarity);
    bool legendary = item->rarity >= RARITY_LEGENDARY;

    // A kéz alatt a nyél, a z tengely mentén előre a penge.
    switch (worn_kind(item))
    {
        case KIND_SPEAR:
            box(0,-1,8,1,2,19,32,TILE_LOG,WHITE);
            box(0,-2,31,2,4,6,9,TILE_BLADE,trim);
            break;
        case KIND_CROSSBOW:
            box(0,-2,6,2,4,10,32,TILE_LOG,WHITE);
            box(0,-1,12,12,2,2,20,TILE_PLATE,trim);
            box(0,1,11,1,1,9,10,TILE_BLADE,WHITE);
            break;
        case KIND_ORB:
            gfx_glow(true);
            box(0,2,7,5,10,5,10,TILE_GEM,trim);
            box(0,6,7,7,2,7,16,TILE_PLATE,WHITE);
            break;
        case KIND_TOTEM:
            box(-3,-8,5,2,30,2,32,TILE_LOG,WHITE);
            box(-3,19,5,8,5,3,23,TILE_LOG,trim);
            gfx_glow(true);
            box(-3,21,8,2,5,2,13,TILE_GEM,trim);
            break;
        case KIND_CHAKRAM:
            for(int s=-1;s<=1;s+=2) {
                box(s*7,0,9,1,2,7,22,TILE_BLADE,trim);
                box(0,0,9+s*7,7,2,1,22,TILE_BLADE,WHITE);
            }
            break;
        case KIND_HAMMER:
            box(0,-1,7,1,2,13,32,TILE_LOG,WHITE);
            box(0,-9,19,5,18,5,27,TILE_PLATE,trim);
            box(0,-2,24,3,4,1,12,TILE_GEM,trim);
            break;
        case KIND_SWORD:
            box(0, -1, 0, 1, 2, 4, 32, TILE_LEATHER, WHITE);
            box(0, -1, 5, 4, 2, 1, 32, TILE_PLAIN, trim);
            gfx_glow(legendary);
            box(0, -1, 16, 2, 2, 10, 26, TILE_BLADE, legendary ? trim : WHITE);
            break;
        case KIND_AXE:
            box(0, -1, 7, 1, 2, 11, 32, TILE_LOG, WHITE);
            gfx_glow(legendary);
            box(0, -6, 16, 1, 12, 4, 18, TILE_BLADE, gfx_mix(WHITE, trim, 14));
            break;
        case KIND_BOW:
            box(-3, -14, 4, 1, 8, 1, 32, TILE_STEM, trim);
            box(-3, -7, 6, 1, 14, 1, 32, TILE_STEM, trim);
            box(-3, 6, 4, 1, 8, 1, 32, TILE_STEM, trim);
            break;
        case KIND_DAGGER:
            box(0, -1, 0, 1, 2, 3, 32, TILE_LEATHER, WHITE);
            box(0, -1, 7, 1, 2, 5, 24, TILE_BLADE, gfx_mix(WHITE, trim, 12));
            break;
        case KIND_STAFF:
            box(-4, -10, 5, 1, 36, 1, 32, TILE_LOG, WHITE);
            gfx_glow(true);
            box(-4, 25, 5, 3, 7, 3, 14, TILE_PLAIN, trim);
            break;
        case KIND_WAND:
            box(0, -1, 4, 1, 2, 6, 32, TILE_LOG, WHITE);
            gfx_glow(true);
            box(0, -2, 11, 2, 4, 2, 20, TILE_GEM, trim);
            break;
        case KIND_MACE:
            box(0, -1, 5, 1, 2, 9, 32, TILE_LOG, WHITE);
            box(0, -4, 15, 4, 8, 4, 26, TILE_PLATE, gfx_mix(WHITE, trim, 14));
            break;
        default:
            break;
    }
    gfx_glow(false);
}

static void draw_arm(int side, int angle, int roll, const Item equipment[SLOT_COUNT], rgb skin)
{
    const Item *body = &equipment[SLOT_BODY];
    const Item *hands = &equipment[SLOT_HANDS];

    glPushMatrix();
    glTranslatef32(side * 8 * UNIT, 14 * UNIT, 0);
    glRotateXi(angle);
    glRotateZi(roll);

    box(0, -6, 0, 2, 7, 2, 32, body->base_id ? armor_tile(worn_kind(body)) : TILE_SKIN,
        body->base_id ? armor_tint(body) : skin);
    if (hands->base_id)
        box(0, -11, 0, 3, 5, 3, 30, armor_tile(worn_kind(hands)), armor_tint(hands));
    else
        box(0, -10, 0, 2, 4, 2, 32, TILE_SKIN, skin);

    // WoW-osan eltúlzott vállvért.
    if (worn_kind(body) == KIND_PLATE)
        box(side, 0, 0, 5, 5, 5, 18, TILE_PLATE, gfx_mix(WHITE, rarity_color(body->rarity), 16));

    glTranslatef32(0, -9 * UNIT, 0);
    if (side < 0 && equipment[SLOT_WEAPON].base_id)
        draw_weapon(&equipment[SLOT_WEAPON]);

    const Item *offhand = &equipment[SLOT_OFFHAND];
    if (side > 0 && worn_kind(offhand) == KIND_SHIELD)
    {
        Box shield = { 4, -8, 0, 1, 18, 9, 28, TILE_SHIELD, TILE_PLATE, TILE_PLATE };
        gfx_box(&shield, gfx_mix(WHITE, rarity_color(offhand->rarity), 18));
    }
    else if (side > 0 && offhand->base_id)
    {
        gfx_glow(true);
        box(2, -3, 5, 2, 5, 2, 12, TILE_PLAIN, rarity_color(offhand->rarity));
        gfx_glow(false);
    }
    glPopMatrix(1);
}

static void draw_leg(int side, int angle, const Item *legs, rgb skin)
{
    glPushMatrix();
    glTranslatef32(side * 3 * UNIT, 7 * UNIT, 0);
    glRotateXi(angle);
    box(0, -5, 0, 2, 5, 2, 32, legs->base_id ? armor_tile(worn_kind(legs)) : TILE_SKIN,
        legs->base_id ? armor_tint(legs) : skin);
    box(0, -7, 1, 3, 3, 4, 26, legs->base_id ? TILE_LEATHER : TILE_SKIN,
        legs->base_id ? WHITE : skin);
    glPopMatrix(1);
}

static void draw_ears(int breed, rgb skin)
{
    for (int side = -1; side <= 1; side += 2)
    {
        glPushMatrix();
        switch (breed)
        {
            case BREED_HORNED:
                glTranslatef32(side * 6 * UNIT, 11 * UNIT, 0);
                glRotateZi(side * -3000);
                box(0, 0, 0, 2, 9, 2, 0, TILE_PLAIN, RGB15(30, 27, 20));
                break;
            case BREED_SHAGGY:
                glTranslatef32(side * 9 * UNIT, 11 * UNIT, 0);
                glRotateZi(side * 1500);
                box(0, -11, 0, 1, 12, 4, 20, TILE_HAIR, gfx_mix(skin, 0, 8));
                break;
            default:
                glTranslatef32(side * 8 * UNIT, 7 * UNIT, 0);
                glRotateZi(side * -7000);
                box(0, 0, 0, 1, 12, 4, 0, TILE_SKIN, skin);
                break;
        }
        glPopMatrix(1);
    }
}

static void draw_hair(int hair)
{
    switch (hair)
    {
        case HAIR_BEANIE:
        {
            Box beanie = { 0, 9, -1, 9, 8, 8, 20, TILE_RASTA, TILE_RASTA, TILE_RASTA };
            gfx_box(&beanie, WHITE);
            break;
        }
        case HAIR_DREADS:
            box(0, 11, -1, 9, 3, 8, 26, TILE_HAIR, RGB15(13, 8, 4));
            for (int i = -1; i <= 1; i++)
                box(i * 6, -4 - (i & 1), -8, 2, 16, 1, 32, TILE_RASTA, RGB15(28, 24, 20));
            break;
        default:
            box(0, 11, -1, 1, 9, 8, 22, TILE_HAIR, RGB15(31, 8, 20));
            break;
    }
}

static void draw_helmet(const Item *head)
{
    rgb trim = rarity_color(head->rarity);
    switch (worn_kind(head))
    {
        case KIND_PLATE:
            box(0, 8, -1, 9, 7, 8, 22, TILE_PLATE, gfx_mix(WHITE, trim, 9));
            box(0, 13, -1, 1, 6, 7, 20, TILE_HAIR, trim);
            break;
        case KIND_CLOTH:
            box(0, 11, 0, 13, 1, 12, 32, TILE_CLOTH, armor_tint(head));
            box(0, 12, -1, 7, 18, 7, 2, TILE_CLOTH, armor_tint(head));
            break;
        default:
            box(0, 8, -1, 9, 6, 8, 22, armor_tile(worn_kind(head)), armor_tint(head));
            box(0, -2, -7, 9, 11, 2, 30, armor_tile(worn_kind(head)), armor_tint(head));
            break;
    }
}

static void draw_head(const KoboldLook *look, const Item *head, int nod)
{
    rgb skin = skins[look->skin % SKIN_COUNT];

    glPushMatrix();
    glTranslatef32(0, 16 * UNIT, UNIT);
    glRotateXi(nod);

    box(0, 0, 0, 8, 12, 7, 28, look->breed == BREED_SHAGGY ? TILE_HAIR : TILE_SKIN, skin);
    box(0, 1, 9, 4, 4, 3, 26, TILE_SKIN, gfx_mix(skin, WHITE, 8));

    // A szemek külön lapon vannak, hogy a bőrszín ne fesse át őket.
    glBegin(GL_QUADS);
    gfx_color(WHITE, 31);
    gfx_uv(TILE_EYES, 0, 13);
    glVertex3v16(-7 * UNIT, 3 * UNIT, 7 * UNIT + 24);
    gfx_uv(TILE_EYES, 16, 13);
    glVertex3v16(7 * UNIT, 3 * UNIT, 7 * UNIT + 24);
    gfx_uv(TILE_EYES, 16, 3);
    glVertex3v16(7 * UNIT, 11 * UNIT, 7 * UNIT);
    gfx_uv(TILE_EYES, 0, 3);
    glVertex3v16(-7 * UNIT, 11 * UNIT, 7 * UNIT);
    glEnd();

    draw_ears(look->breed, skin);
    if (head->base_id)
        draw_helmet(head);
    else
        draw_hair(look->hair);
    glPopMatrix(1);
}

void kobold_draw(const KoboldLook *look, const Item equipment[SLOT_COUNT],
                 const KoboldPose *pose, int32_t x, int32_t y, int32_t z,
                 int16_t yaw, int frame)
{
    rgb skin = skins[look->skin % SKIN_COUNT];
    const Item *body = &equipment[SLOT_BODY];
    int swing = fx_mul(sinLerp(pose->stride), pose->moving * 160);
    int sway = sinLerp(frame * 180) * (31 - pose->moving) / 31; // Lassú bólogatás

    glPushMatrix();
    gfx_translate(x, y, z);
    glRotateYi(yaw);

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
    draw_leg(-1, left, &equipment[SLOT_LEGS], skin);
    draw_leg(1, right, &equipment[SLOT_LEGS], skin);

    int bob = pose->riding ? 0 : pose->moving ? (swing < 0 ? -swing : swing) / 40 : sway / 100;
    glTranslatef32(0, bob, 0);

    static const rgb capes[]={RGB15(26,4,9),RGB15(4,17,28),RGB15(30,18,3),RGB15(19,8,27)};
    box(0, 3, -6, 8, 14, 1, 21, TILE_CLOTH, capes[look->coat%4]);
    // Törzs, öv, és szövetnél köpeny
    box(0, 6, 0, 6, 10, 4, 28, armor_tile(worn_kind(body)), armor_tint(body));
    box(0, 6, 0, 7, 2, 5, 32, TILE_LEATHER, body->base_id ? rarity_color(body->rarity) : WHITE);
    if (worn_kind(body) == KIND_CLOTH)
        box(0, 1, 0, 8, 6, 6, 24, TILE_CLOTH, armor_tint(body));
    if (equipment[SLOT_AMULET].base_id)
    {
        gfx_glow(true);
        box(0, 11, 5, 1, 3, 1, 16, TILE_GEM, rarity_color(equipment[SLOT_AMULET].rarity));
        gfx_glow(false);
    }

    glPushMatrix(); // Farok
    glTranslatef32(0, 7 * UNIT, -4 * UNIT);
    glRotateYi(sinLerp(frame * 300 + pose->stride) / 3);
    glRotateXi(-11000);
    box(0, 0, 0, 2, 15, 2, 8, look->breed == BREED_SHAGGY ? TILE_HAIR : TILE_SKIN, skin);
    glPopMatrix(1);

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
    draw_arm(-1, right_arm, -700, equipment, skin);
    draw_arm(1, left_arm, 700, equipment, skin);
    draw_head(look, &equipment[SLOT_HEAD], sway / 7);
    glPopMatrix(1);
}
