#include "autosave.h"

#include <string.h>

#include "vows.h"
#include "breeds.h"
#include "casino_ui.h"
#include "chart.h"
#include "craft_panel.h"
#include "craft_work.h"
#include "den_ui.h"
#include "flock.h"
#include "gfx.h"
#include "land.h"
#include "net_party.h"
#include "paint.h"
#include "panel.h"
#include "rests.h"
#include "pocket.h"
#include "regions.h"
#include "stable.h"
#include "town.h"
#include "world.h"
#include "fates.h"
#include "lore.h"

#define CHECK      30         // Ennyi képkockánként nézi meg, változott-e valami
#define MINUTE     (60 * 60)
#define REST       (5 * MINUTE)  // Két mentés között legalább ennyi idő
#define LATEST     (10 * MINUTE) // Harcban eddig vár nyugalomra, mert az írás megakaszt
#define ICON_TIME  70

static int slot = -1;
static SaveHero last, now;
static int since, icon, safe_x, safe_z;

void autosave_pick(int s)
{
    slot = s;
    last = *save_hero(s);
    net_purse(last.chips);
    net_character(last.name, &last.look, &last.equipment[SLOT_WEAPON], &last.carry,
                  (last.saves + 1) * 2654435761u ^ last.carry.xp);
}

static bool outside(const SaveHero *h)
{
    if (h->x < 1 || h->z < 1 || h->x >= REGION_WIDTH || h->z >= HALL_TOP - 8)
        return false;
    // Egy új játékváltozatban máshol lehet a víz vagy a fal.
    GroundId ground = world_ground(h->x, h->z);
    PropId prop = world_prop(h->x, h->z);
    return ground != GROUND_WATER && ground != GROUND_LAVA && prop != PROP_SOLID && prop != PROP_WALL && prop != PROP_CAVE_WALL;
}

void autosave_begin(Hero *hero, int *x, int *z)
{
    hero_load(hero, &last);
    craft_work_init();
    craft_panel_reset();
    craft_mine = last.craft;
    trades_mine = last.trades;
    memcpy(pocket_mine, last.junk, sizeof(pocket_mine));
    duty_mine = last.duty;
    orders_mine = last.orders;
    book_mine = last.book;
    memcpy(book_more, last.book_more, sizeof(book_more));
    lore_mine = last.lore;
    fates_mine = last.fates;
    vow_mine = last.vow;
    vow_level = last.vow_level;
    ties_mine = last.ties;
    errand_mine = last.errand;
    maps_mine = last.maps;
    ink_mine = last.ink;
    ink_renew();
    rest_found = last.found[0] | 1; // A fővárosból mindig van járat
    paint_mine = last.paint;
    flock_mine = last.flock;
    den_mine = last.den;
    casino_day = last.gift_day;
    daily_mine = last.daily;
    prefs_load(&last.prefs);
    rng_init(&craft_rng, 4711 + last.saves * 7919);
    journal_mine = last.journal;
    renown_mine = last.renown;
    rovers_mine = last.rovers;
    town_remember(last.secrets);
    panel_track(last.tracked);
    chart_hide(last.map_hidden);
    stable_init();
    stable_mine = (Stable){ last.mounts, last.pets, last.mount, last.pet };
    if (!last.world && last.x > 0)
    {
        // A régi kis világban mentett: ugyanannak a rajznak az új helyén folytatja.
        int new_x, new_z;
        land_from_plan(last.x, last.z, &new_x, &new_z);
        last.x = new_x;
        last.z = new_z;
    }
    if (outside(&last))
    {
        *x = last.x;
        *z = last.z;
    }
    safe_x = *x;
    safe_z = *z;
    since = icon = 0;
}

// Csarnokból a kapuja elé kerül, harcból oda, ahol még nyugalom volt.
static void find_safe(const Hero *h)
{
    int x = h->x >> 12, z = h->z >> 12;
    if (in_hall(z))
    {
        const Passage *gate = &gates[inner_gate(x, z)];
        safe_x = gate->x;
        safe_z = gate->z + 1;
        return;
    }
    if (!h->fighter.hp || h->aloft || h->pose.swimming || h->pose.airborne || panel_fighting())
        return;
    safe_x = x;
    safe_z = z;
}

static void snapshot(const Hero *h)
{
    now = last; // A neve, a külseje és a tartalék mezők maradnak
    now.world = 1;
    now.carry = *net_carry();
    int garas = now.carry.garas + craft_owed(); // Amit már eladott, de a gazda még nem könyvelt el
    now.carry.garas = garas > GARAS_MAX ? GARAS_MAX : garas;
    now.bag_size = breed_sack(h->bag_size);
    now.secrets = town_memory();
    now.tracked = panel_tracked();
    now.map_hidden = chart_hidden();
    now.journal = journal_mine;
    journal_clean(&now.journal); // Ami folyamatban van, az betöltéskor elölről indul
    now.renown = renown_mine;
    now.rovers = rovers_mine;
    now.craft = craft_mine;
    now.trades = trades_mine;
    memcpy(now.junk, pocket_mine, sizeof(now.junk));
    now.duty = duty_mine;
    now.orders = orders_mine;
    now.book = book_mine;
    memcpy(now.book_more, book_more, sizeof(now.book_more));
    now.lore = lore_mine;
    now.fates = fates_mine;
    now.vow = vow_mine;
    now.vow_level = vow_level;
    now.ties = ties_mine;
    now.errand = errand_mine;
    now.maps = maps_mine;
    now.ink = ink_mine;
    now.found[0] = rest_found;
    now.paint = paint_mine;
    now.flock = flock_mine;
    now.den = den_mine;
    now.chips = net_chips();
    now.gift_day = casino_day;
    now.daily = daily_mine;
    now.prefs = prefs_mine;
    now.mounts = stable_mine.mounts;
    now.pets = stable_mine.pets;
    now.mount = stable_mine.mount;
    now.pet = stable_mine.pet;
    memcpy(now.equipment, h->equipment, sizeof(now.equipment));
    memcpy(now.bag, h->bag, sizeof(now.bag));
}

static bool write_out(void)
{
    now.x = safe_x;
    now.z = safe_z;
    now.saves = last.saves + 1;
    since = 0;
    bool ok = save_write(slot, &now);
    if (!save_ready())
    {
        last = now;
        return false;
    }
    if (ok)
    {
        last = now;
        icon = ICON_TIME;
    }
    else
    {
        panel_notice("Nem sikerült menteni!");
        since = REST - MINUTE; // Egy perc múlva újra próbálja
    }
    return ok;
}

void autosave_tick(const Hero *h)
{
    static int clock;
    if (icon)
        icon--;
    since++;
    if (slot < 0 || ++clock % CHECK)
        return;
    find_safe(h);
    if (since < REST || (since < LATEST && panel_fighting()))
        return;
    snapshot(h);
    if (memcmp(&now, &last, sizeof(now)) || safe_x != last.x || safe_z != last.z)
        write_out();
}

bool autosave_now(const Hero *h)
{
    if (slot < 0)
        return false;
    find_safe(h);
    snapshot(h);
    return write_out();
}

void autosave_draw(void)
{
    if (!icon)
        return;
    // Lemez a kamera előtt, a jobb felső sarokban.
    static const Box parts[] = {
        { 0, 0, 0, 8, 16, 1, 32, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN },
        { 0, 1, 1, 5, 7, 1, 32, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN },
        { 1, 11, 1, 4, 5, 1, 32, TILE_PLAIN, TILE_PLAIN, TILE_PLAIN },
    };
    static const rgb colors[] = { RGB15(8, 14, 27), RGB15(31, 30, 25), RGB15(20, 22, 25) };
    int slide = icon > ICON_TIME - 8 ? icon - (ICON_TIME - 8) : icon < 8 ? 8 - icon : 0;
    glPushMatrix();
    glLoadIdentity();
    glTranslatef32(FX(1.12), FX(0.68) + slide * 60, FX(-2));
    glRotateYi(sinLerp(icon * 700 & 32767) / 2);
    glScalef32(FX(0.7), FX(0.7), FX(0.7));
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK);
    gfx_glow(true);
    for (int i = 0; i < 3; i++)
        gfx_box(&parts[i], colors[i]);
    gfx_glow(false);
    glPopMatrix(1);
}
