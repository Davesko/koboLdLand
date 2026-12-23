#include "happen_ui.h"

#include <stdio.h>

#include "choice.h"
#include "effects.h"
#include "floor_draw.h"
#include "paint.h"
#include "panel.h"
#include "regions.h"
#include "sfx.h"
#include "town.h"
#include "world.h"

static uint8_t serial, state, bought; // bought: a mai áru megvett sorai

static int32_t away(const Hero *hero, const HappenView *e)
{
    if (!e->kind || indoor(hero->z >> 12))
        return FX(999);
    return fx_length(e->x * 256 - hero->x, e->y * 256 - hero->z);
}

void happen_update(const HostPacket *v)
{
    static char text[64];
    const HappenView *e = &v->live.happen;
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
        snprintf(text, sizeof(text), "A karaván odaveszett");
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

static void wagon(int x, int z, bool broken)
{
    glPushMatrix();
    gfx_translate(x, world_height(x, z), z);
    if (broken)
        glRotateZi(2600);
    // A Box szélessége és mélysége a középtől mért fél.
    part(0, 10, 0, 16, 4, 25, TILE_PLANKS, WHITE);
    for (int s = -1; s <= 1; s += 2)
    {
        part(s * 15, 14, 0, 1, 9, 25, TILE_PLANKS, RGB15(24, 17, 11));
        for (int k = -1; k <= 1; k += 2)
            part(s * 18, 0, k * 14, 2, 17, 8, TILE_LOG, RGB15(22, 15, 10));
    }
    if (!broken)
    {
        part(0, 22, -5, 16, 14, 18, TILE_CLOTH, RGB15(29, 24, 17));
        part(0, 36, -5, 11, 6, 18, TILE_CLOTH, RGB15(31, 26, 19));
    }
    part(-5, 14, 18, 6, 9, 5, TILE_LOG, WHITE);
    part(6, 14, 18, 5, 12, 5, TILE_STRAW, WHITE);
    part(0, 9, 34, 2, 3, 12, TILE_LOG, RGB15(24, 17, 11)); // Rúd
    glPopMatrix(1);
}

void happen_draw(const HostPacket *v, const Hero *hero, int frame)
{
    const HappenView *e = &v->live.happen;
    int32_t x = e->x * 256, z = e->y * 256;
    if (away(hero, e) > FX(16) || !gfx_visible(x, z, FX(3)))
        return;
    if (e->kind == HAPPEN_CARAVAN)
    {
        glPolyFmt(FLOOR_SOLID);
        wagon(x, z, e->state == HAPPEN_LOST);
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
