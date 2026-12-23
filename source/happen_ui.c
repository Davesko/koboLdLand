#include "happen_ui.h"

#include <stdio.h>

#include "choice.h"
#include "effects.h"
#include "floor_draw.h"
#include "fx.h"
#include "paint.h"
#include "panel.h"
#include "quest_draw.h"
#include "regions.h"
#include "sfx.h"
#include "town.h"
#include "world.h"

static uint8_t serial, state, bought; // bought: a mai áru megvett sorai
static int32_t cart_x, cart_z;
static int16_t cart_yaw;
static bool cart_moving;

static int32_t away(const Hero *hero, const HappenView *e)
{
    if (!e->kind || indoor(hero->z >> 12))
        return FX(999);
    return fx_length(e->x * 256 - hero->x, e->y * 256 - hero->z);
}

// A gazda ritkán küldi a helyét, ezért simítva gurul.
static void roll(const HappenView *e)
{
    int32_t dx = e->x * 256 - cart_x, dz = e->y * 256 - cart_z;
    cart_moving = e->state == HAPPEN_ROLL && fx_beyond(dx, dz, FX(0.02));
    if (fx_beyond(dx, dz, FX(3)))
    {
        cart_x += dx;
        cart_z += dz;
        cart_yaw = 0;
        return;
    }
    if (cart_moving && fx_beyond(dx, dz, FX(0.05)))
        cart_yaw = fx_heading(dx, dz);
    cart_x += dx / 12;
    cart_z += dz / 12;
}

void happen_update(const HostPacket *v)
{
    static char text[64];
    const HappenView *e = &v->live.happen;
    if (e->kind == HAPPEN_CARAVAN)
        roll(e);
    if (e->serial == serial && e->state == state)
        return;
    bool fresh = e->serial != serial;
    if (fresh)
        bought = 0;
    serial = e->serial;
    state = e->state;
    if (!e->kind)
        return;
    if (fresh)
        snprintf(text, sizeof(text), "%s a közelben! Lila pont a térképen", happen_name(e->kind));
    else if (e->state == HAPPEN_WON)
        snprintf(text, sizeof(text), "%s: megoldottátok!", happen_name(e->kind));
    else if (e->state == HAPPEN_LOST)
        snprintf(text, sizeof(text), e->kind == HAPPEN_MOLE ? "A vakond elásta magát" : "A karaván odaveszett");
    else if (e->state == HAPPEN_ROLL)
        snprintf(text, sizeof(text), "Megmenekült! Kísérd el");
    else if (e->state == HAPPEN_RUN && e->kind == HAPPEN_CARAVAN && e->wave == HAPPEN_WAVES - 1)
        snprintf(text, sizeof(text), "Lesben álltak! Védd meg");
    else
        return;
    panel_notice(text);
    sfx_play(e->state == HAPPEN_WON ? SFX_BLESS : SFX_READY, 0);
}

const char *happen_hint(const Hero *hero, const HostPacket *v)
{
    static char text[64];
    const HappenView *e = &v->live.happen;
    if (e->state >= HAPPEN_WON || away(hero, e) > FX(20))
        return NULL;
    int left = e->left * 2;
    switch (e->kind)
    {
        case HAPPEN_CARAVAN:
            if (e->state == HAPPEN_CALL)
                return "Karaván: állj mellé, jönnek a rablók!";
            if (e->state == HAPPEN_ROLL)
                return "Kísérd a karavánt!";
            snprintf(text, sizeof(text), "Karaván: %d%%, hullám: %d/%d", e->life, e->wave + 1, HAPPEN_WAVES);
            return text;
        case HAPPEN_BRAWL:
            if (e->state == HAPPEN_CALL)
                return "Verekedés a kocsma előtt!";
            snprintf(text, sizeof(text), "Verekedés: %d/%d, még %d mp", e->wave + 1, HAPPEN_WAVES, left);
            return text;
        case HAPPEN_GIANT:
            snprintf(text, sizeof(text), "Kóborló óriás, %d mp múlva elmegy", left);
            return text;
        case HAPPEN_GEESE:
            if (e->state == HAPPEN_CALL)
                return "Behajtó libák! Három turnus";
            snprintf(text, sizeof(text), "%d/%d. turnus, még %d mp", e->wave + 1, HAPPEN_WAVES, left);
            return text;
        case HAPPEN_MOLE:
            if (e->state == HAPPEN_CALL)
                return "Kincsvakond! Kapd el!";
            snprintf(text, sizeof(text), "Kincsvakond, még %d mp", left);
            return text;
        case HAPPEN_MERCHANT:
            return happen_offer(hero, v) ? "A: az éjféli áru" : "Az éjféli kereskedő itt áll";
    }
    return NULL;
}

bool happen_offer(const Hero *hero, const HostPacket *v)
{
    const HappenView *e = &v->live.happen;
    return e->kind == HAPPEN_MERCHANT && e->state < HAPPEN_WON && away(hero, e) < MERCHANT_NEAR * 256;
}

static void fill(void);

static void pick(Hero *hero, int row)
{
    const HostPacket *v = net_party();
    int price = merchant_price(row);
    if (!happen_offer(hero, v))
    {
        choice_close();
        panel_notice("Mire odanéztél, eltűnt");
        return;
    }
    if (v->rewards[net_local_slot()].garas < price || net_craft_busy())
        return;
    if (row == 2)
    {
        if (!paint_add(merchant_paint(serial), PAINT_JAR))
        {
            panel_notice("Ebből több nem fér el");
            return;
        }
        net_craft_action(PAY, price & 255, price >> 8);
    }
    else
        net_craft_action(EVENT, row, 0);
    bought |= 1 << row;
    sfx_play(SFX_BLESS, 0);
    fill();
}

static void fill(void)
{
    static const char *const names[MERCHANT_ROWS] = { "Lepecsételt láda", "Recepttekercs", "", "Mama ellopott bablevese" };
    static const char *const hints[MERCHANT_ROWS] = { "Hősi tárgy, minden negyedik legendás.", "Új receptet tanulsz belőle.",
                                                      "Ritka festék, boltban nem kapni.", "Csapat: minden +11%, tíz percig." };
    int garas = net_party()->rewards[net_local_slot()].garas;
    choice_again("Az éjféli kereskedő", pick);
    for (int k = 0; k < MERCHANT_ROWS; k++)
    {
        char text[40], side[20];
        snprintf(text, sizeof(text), "%s", k == 2 ? paint_defs[merchant_paint(serial)].name : names[k]);
        bool gone = bought >> k & 1;
        snprintf(side, sizeof(side), gone ? "elkelt" : "%d garas", merchant_price(k));
        choice_row(k, text, side, hints[k], !gone && garas >= merchant_price(k));
    }
}

void happen_open(void)
{
    choice_open("", pick);
    fill();
}

static void part(int x, int y, int z, int w, int h, int d, int tile, rgb color)
{
    gfx_box(&(Box){ x, y, z, w, h, d, 31, tile, tile, tile }, color);
}

void happen_draw(const HostPacket *v, const Hero *hero, int frame)
{
    const HappenView *e = &v->live.happen;
    int32_t x = e->x * 256, z = e->y * 256;
    if (away(hero, e) > gfx_sight || !gfx_visible(x, z, FX(3)))
        return;
    if (e->kind == HAPPEN_CARAVAN)
    {
        x = cart_x;
        z = cart_z;
        quest_draw_cart(e->state == HAPPEN_LOST ? 0 : e->life ? e->life : 1, x, world_height(x, z), z, cart_yaw, cart_moving, frame);
        if (e->life < 60 && frame % 8 == 0)
            effects_fire(x, world_height(x, z) + FX(0.5), z, FX(0.6), 1);
    }
    else if (e->kind == HAPPEN_MERCHANT)
    {
        // Csuklyás alak, zöldes lámpással. Az arcát senki sem látta.
        static const Npc shady = { .name = "Az éjféli kereskedő", .shape = LOOK_KOBOLD, .breed = BREED_HORNED,
                                   .hair = STYLE_BEANIE, .skin = 5, .coat = 3, .body = ITEM_CLOTH_BODY,
                                   .head = ITEM_CLOTH_HEAD, .line = -1, .secret = -1 };
        town_draw_one(&shady, x, z, hero->x, hero->z, frame);
        int32_t y = world_height(x, z);
        glPushMatrix();
        gfx_translate(x + FX(0.7), y, z);
        glPolyFmt(FLOOR_SOLID);
        part(0, 0, 0, 13, 12, 18, TILE_PLANKS, RGB15(17, 11, 20));
        gfx_glow(true);
        part(0, 12, 0, 5, 8, 5, TILE_GEM, RGB15(12, 31, 17));
        gfx_glow(false);
        glPopMatrix(1);
        if (frame % 12 == 0)
            effects_rise(x, y + FX(0.2), z, FX(0.8), 1, RGB15(12, 28, 17));
    }
}
