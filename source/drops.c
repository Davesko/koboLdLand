#include "drops.h"

#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "effects.h"
#include "feed.h"
#include "gfx.h"
#include "packs.h"
#include "paint.h"
#include "panel.h"
#include "regions.h"
#include "sfx.h"
#include "ui.h"
#include "world.h"

#define LOOT_MAX   12
#define COIN_MAX   16
#define FALL       26        // Ennyi képkockán át repül a helyére
#define FRESH      150       // Ennyi ideig tartozhat egy tárgy egy halálhoz
#define PICK       FX(0.8)
#define MAGPIE     FX(7)

static struct
{
    Item item;            // base_id 0: szabad
    int32_t x, z, from_x, from_z;
    uint8_t age;
    bool full;            // Már szóltunk, hogy nem fér el
} loot[LOOT_MAX];
static struct { int32_t x, y, z; int16_t vx, vy, vz; uint8_t age; } coins[COIN_MAX];
static struct { int32_t x, z; int left; } graves[6]; // A legutóbb meghaltak helye
static uint16_t health[MOB_COUNT];
static uint8_t kinds[MOB_COUNT];
static int cursor, scattered, purse;
static char hint[48];
static Rng rng;

void drops_init(void)
{
    memset(loot, 0, sizeof(loot));
    memset(coins, 0, sizeof(coins));
    memset(graves, 0, sizeof(graves));
    memset(health, 0, sizeof(health));
    purse = -1;
    hint[0] = 0;
}

static int free_slot(const Hero *hero)
{
    for (int i = 0; i < hero->bag_size; i++)
        if (!hero->bag[i].base_id)
            return i;
    return -1;
}

static bool pocket(Hero *hero, const Item *item)
{
    static char text[64];
    int slot = free_slot(hero);
    if (slot < 0)
        return false;
    hero->bag[slot] = *item;
    hero->bag[slot].affixes[EXTRA_PAINT].extra = 0;
    snprintf(text, sizeof(text), "%s: %s", ui_name(content_rarity(item->rarity)->name),
             ui_name(content_item(item->base_id)->name));
    panel_notice(text);
    feed_add(ui_name(content_item(item->base_id)->name), 1, OVER_RARITY + item->rarity);
    panel_changed();
    return true;
}

// A legutóbbi halál a közelben, vagy -1.
static int grave_near(const Hero *hero)
{
    int best = -1;
    for (int i = 0; i < 6; i++)
        if (graves[i].left && fx_length(graves[i].x - hero->x, graves[i].z - hero->z) < FX(14)
            && (best < 0 || graves[i].left > graves[best].left))
            best = i;
    return best;
}

void drops_item(Hero *hero, const Item *item)
{
    if (!content_item(item->base_id))
        return;
    int grave = grave_near(hero);
    if (grave < 0)
    {
        // Bolt, láda, küldetés: egyenesen a táskába. Tele táskánál a lábához esik.
        if (pocket(hero, item))
            return;
        panel_notice("Tele a táska, a földre esett");
        feed_add("Nem fért el, a földre esett", 0, OVER_RED);
    }
    else
    {
        char text[44];
        snprintf(text, sizeof(text), "Leesett: %s", ui_name(content_item(item->base_id)->name));
        feed_add(text, 0, OVER_RARITY + item->rarity);
    }
    int slot = -1;
    for (int i = 0; i < LOOT_MAX && slot < 0; i++)
        if (!loot[i].item.base_id)
            slot = i;
    if (slot < 0)
    {
        // Nincs több hely a földön: a legsilányabb vész el.
        slot = 0;
        for (int i = 1; i < LOOT_MAX; i++)
            if (loot[i].item.rarity < loot[slot].item.rarity)
                slot = i;
    }
    int32_t x = grave < 0 ? hero->x : graves[grave].x, z = grave < 0 ? hero->z : graves[grave].z;
    int turn = scattered++ * 11000 & 32767;
    loot[slot].item = *item;
    loot[slot].item.affixes[EXTRA_PAINT].extra = 0; // A festése az előző gazdájánál maradt
    loot[slot].from_x = x;
    loot[slot].from_z = z;
    loot[slot].x = x + fx_mul(sinLerp(turn), FX(0.8));
    loot[slot].z = z + fx_mul(cosLerp(turn), FX(0.8));
    world_push_out(&loot[slot].x, &loot[slot].z, FX(0.3));
    loot[slot].age = 0;
    loot[slot].full = grave < 0;
}

static void throw_coins(int32_t x, int32_t z, int count)
{
    int32_t y = world_height(x, z) + FX(0.4);
    for (int i = 0; i < count; i++)
    {
        int turn = (cursor * 7919) & 32767;
        coins[cursor].x = x;
        coins[cursor].y = y;
        coins[cursor].z = z;
        coins[cursor].vx = sinLerp(turn) / 40;
        coins[cursor].vz = cosLerp(turn) / 40;
        coins[cursor].vy = 260 + cursor * 37 % 120;
        coins[cursor].age = 1;
        cursor = (cursor + 1) % COIN_MAX;
    }
}

static void move_coins(const Hero *hero)
{
    for (int i = 0; i < COIN_MAX; i++)
    {
        if (!coins[i].age)
            continue;
        if (++coins[i].age < 30)
        {
            coins[i].x += coins[i].vx;
            coins[i].z += coins[i].vz;
            coins[i].y += coins[i].vy;
            coins[i].vy -= 20;
            int32_t ground = world_height(coins[i].x, coins[i].z) + FX(0.1);
            if (coins[i].y < ground)
                coins[i].y = ground;
            continue;
        }
        // Utána a gazdájához repül.
        int32_t dx = hero->x - coins[i].x, dy = hero->y + FX(0.6) - coins[i].y, dz = hero->z - coins[i].z;
        coins[i].x += dx / 6;
        coins[i].y += dy / 6;
        coins[i].z += dz / 6;
        if (coins[i].age > 90 || fx_length(dx, dz) < FX(0.4))
            coins[i].age = 0;
    }
}

// Minden közeli kobold a maga tégelyét találja meg.
static void find_paint(const Hero *hero, const ArenaMob *mob)
{
    if (fx_length(mob->x * 256 - hero->x, mob->y * 256 - hero->z) > FX(12) || !hero->fighter.hp)
        return;
    int rank = boss_kind(mob->kind) ? 2 : lord_kind(mob->kind) || giant_kind(mob->kind) ? 1 : 0;
    // A csarnokok urai a maguk ritka színét hagyják hátra, a többi véletlen.
    int color = rank == 2 ? 13 + hall_index(mob->kind) % 3 : paint_loot(&rng, rank);
    int amount = paint_add(color, rank == 2 ? 2 * PAINT_JAR : PAINT_JAR);
    if (!amount)
        return;
    static char text[64];
    snprintf(text, sizeof(text), "Festék: %s, %d", paint_defs[color].name, amount);
    panel_notice(text);
    snprintf(text, sizeof(text), "%s festék", paint_defs[color].name);
    feed_add(text, amount, OVER_BLUE);
    effects_burst(mob->x * 256, world_height(mob->x * 256, mob->y * 256) + FX(0.5), mob->y * 256, paint_defs[color].color);
}

void drops_update(Hero *hero, const HostPacket *view, int local, bool magpie)
{
    for (int i = 0; i < 6; i++)
        if (graves[i].left)
            graves[i].left--;
    if (!rng.state)
        rng_init(&rng, 9001 + net_carry()->xp * 131 + view->sequence);
    for (int m = 0; m < MOB_COUNT; m++)
    {
        const ArenaMob *mob = &view->mobs[m];
        // Más területre lépve a gazda új lapot küld: ott más szörny vagy semmi áll a helyén, az nem halál.
        if (health[m] && !mob->hp && mob->kind && mob->kind == kinds[m] && !(mob->state & MOB_LEAVING))
        {
            int slot = 0;
            for (int i = 1; i < 6; i++)
                if (graves[i].left < graves[slot].left)
                    slot = i;
            graves[slot].x = mob->x * 256;
            graves[slot].z = mob->y * 256;
            graves[slot].left = FRESH;
            if (fx_length(graves[slot].x - hero->x, graves[slot].z - hero->z) < FX(14))
                feed_from(ui_name(content_mob(mob->kind)->name));
            find_paint(hero, mob);
        }
        health[m] = mob->hp;
        kinds[m] = mob->kind;
    }
    int now = view->rewards[local].garas;
    if (purse >= 0 && now > purse)
    {
        feed_add("garas", now - purse, OVER_GOLD);
        int grave = grave_near(hero);
        if (grave >= 0)
            throw_coins(graves[grave].x, graves[grave].z, fx_clamp((now - purse) / 3 + 1, 2, 8));
    }
    purse = now;
    move_coins(hero);

    hint[0] = 0;
    int32_t near = FX(3);
    for (int i = 0; i < LOOT_MAX; i++)
    {
        if (!loot[i].item.base_id)
            continue;
        if (loot[i].age < 255)
            loot[i].age++;
        if (loot[i].age == FALL)
        {
            effects_dust(loot[i].x, world_height(loot[i].x, loot[i].z), loot[i].z);
            if (loot[i].item.rarity >= RARITY_RARE)
                sfx_play(SFX_READY, 0);
        }
        if (loot[i].age < FALL || hero->aloft)
            continue;
        int32_t dx = hero->x - loot[i].x, dz = hero->z - loot[i].z, far = fx_length(dx, dz);
        if (magpie && far < MAGPIE && !loot[i].full && loot[i].age > 60)
        {
            loot[i].x += dx / 10;
            loot[i].z += dz / 10;
        }
        if (far < near)
        {
            near = far;
            snprintf(hint, sizeof(hint), "%s: %s", ui_name(content_rarity(loot[i].item.rarity)->name),
                     ui_name(content_item(loot[i].item.base_id)->name));
        }
        if (far > PICK)
        {
            if (far > FX(1.5))
                loot[i].full = false; // Ha visszajön érte, újra próbálja
            continue;
        }
        if (loot[i].full && free_slot(hero) < 0)
            continue;
        if (pocket(hero, &loot[i].item))
        {
            effects_burst(loot[i].x, world_height(loot[i].x, loot[i].z) + FX(0.3), loot[i].z,
                          rarity_color(loot[i].item.rarity));
            loot[i].item = (Item){ 0 };
        }
        else
        {
            loot[i].full = true;
            panel_notice("Tele a táska, itt marad");
        }
    }
}

const char *drops_hint(void) { return hint[0] ? hint : NULL; }

static void part(int x, int y, int z, int w, int h, int d, int top, int tile, rgb color)
{
    gfx_box(&(Box){ x, y, z, w, h, d, top, tile, tile, tile }, color);
}

static void shape(const Item *item, rgb color)
{
    switch (content_item(item->base_id)->slot)
    {
        case SLOT_WEAPON:
            glRotateZi(3000);
            part(0, 0, 0, 1, 8, 1, 32, TILE_LEATHER, WHITE);
            part(0, 8, 0, 5, 2, 2, 32, TILE_PLAIN, color);
            part(0, 10, 0, 2, 18, 1, 12, TILE_BLADE, WHITE);
            break;
        case SLOT_RING: case SLOT_AMULET:
            part(0, 2, 0, 5, 3, 5, 32, TILE_PLAIN, RGB15(31, 25, 6));
            part(0, 5, 0, 3, 7, 3, 6, TILE_GEM, color);
            break;
        case SLOT_OFFHAND:
            part(0, 0, 0, 8, 17, 2, 28, TILE_SHIELD, WHITE);
            part(0, 6, 2, 3, 5, 1, 32, TILE_PLAIN, color);
            break;
        default:
            part(0, 0, 0, 8, 9, 6, 28, TILE_CLOTH, WHITE); // Batyu
            part(0, 9, 0, 3, 5, 3, 40, TILE_CLOTH, color);
            break;
    }
}

void drops_draw(const Hero *hero, int frame)
{
    for (int i = 0; i < LOOT_MAX; i++)
    {
        if (!loot[i].item.base_id || fx_beyond(loot[i].x - hero->x, loot[i].z - hero->z, gfx_sight))
            continue;
        int age = loot[i].age < FALL ? loot[i].age : FALL;
        int32_t x = loot[i].from_x + (loot[i].x - loot[i].from_x) * age / FALL;
        int32_t z = loot[i].from_z + (loot[i].z - loot[i].from_z) * age / FALL;
        int32_t ground = world_height(x, z);
        if (ground < WATER_Y)
            ground = WATER_Y;
        int32_t y = ground + FX(0.12) + age * (FALL - age) * FX_ONE / 130 + sinLerp(frame * 300 & 32767) / 24;
        rgb color = rarity_color(loot[i].item.rarity);
        glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(12) | POLY_FOG);
        glPushMatrix();
        gfx_translate(x, y, z);
        glRotateYi((frame * 220 + i * 5000) & 32767);
        gfx_glow(true);
        shape(&loot[i].item, color);
        glPopMatrix(1);
        // Fényoszlop: a ritkábbé magasabb és vastagabb.
        if (age == FALL)
        {
            int rarity = loot[i].item.rarity;
            glPolyFmt(POLY_ALPHA(11 + rarity * 3) | POLY_CULL_NONE | POLY_ID(13) | POLY_FOG);
            gfx_color(color, 31);
            gfx_beam((int32_t[3]){ x, ground, z }, (int32_t[3]){ x, ground + FX(0.9) + rarity * FX(0.7), z },
                     FX(0.06) + rarity * FX(0.02), TILE_PLAIN);
        }
        gfx_glow(false);
    }
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(12) | POLY_FOG);
    gfx_glow(true);
    for (int i = 0; i < COIN_MAX; i++)
        if (coins[i].age)
        {
            gfx_color(RGB15(31, 26 + (frame + i) % 6, 6), 31);
            gfx_billboard(coins[i].x, coins[i].y, coins[i].z, FX(0.09), TILE_GEM);
        }
    gfx_glow(false);
}
