#include "autosave.h"

#include <string.h>

#include "craft_panel.h"
#include "craft_work.h"
#include "dialog.h"
#include "gfx.h"
#include "net_party.h"
#include "paint.h"
#include "panel.h"
#include "regions.h"
#include "stable.h"
#include "story.h"
#include "town.h"
#include "world.h"

#define CHECK      30         // Ennyi képkockánként nézi meg, változott-e valami
#define REST       (4 * 60)   // Két mentés között legalább ennyi idő
#define WALK_REST  (60 * 60)  // Ha csak a hely változott
#define ICON_TIME  70

static int slot = -1;
static SaveHero last, now;
static int since, waiting, icon, safe_x, safe_z;

void autosave_pick(int s)
{
    slot = s;
    last = *save_hero(s);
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
    paint_mine = last.paint;
    rng_init(&craft_rng, 4711 + last.saves * 7919);
    dialog_remember(last.heard);
    town_remember(last.secrets);
    panel_track(last.tracked);
    stable_init();
    stable_mine = (Stable){ last.mounts, last.pets, last.mount, last.pet };
    // Ahová csak egy társsal jutott el, oda egyedül nem térhet vissza.
    if (outside(&last) && (story_trial() || story_need(last.x, last.z) <= last.carry.journal.stage[LINE_MAIN]))
    {
        *x = last.x;
        *z = last.z;
    }
    safe_x = *x;
    safe_z = *z;
    since = waiting = icon = 0;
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
    now.carry = *net_carry();
    now.bag_size = h->bag_size;
    now.secrets = town_memory();
    now.tracked = panel_tracked();
    now.heard = dialog_memory();
    now.craft = craft_mine;
    now.paint = paint_mine;
    now.mounts = stable_mine.mounts;
    now.pets = stable_mine.pets;
    now.mount = stable_mine.mount;
    now.pet = stable_mine.pet;
    memcpy(now.equipment, h->equipment, sizeof(now.equipment));
    memcpy(now.bag, h->bag, sizeof(now.bag));
}

static void write_out(void)
{
    now.x = safe_x;
    now.z = safe_z;
    now.saves = last.saves + 1;
    since = waiting = 0;
    bool ok = save_write(slot, &now);
    if (!save_ready())
    {
        last = now;
        return;
    }
    if (ok)
    {
        last = now;
        icon = ICON_TIME;
    }
    else
        panel_notice("Nem sikerült menteni!"); // Nemsokára újra próbálja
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
    snapshot(h);
    // Változás után kicsit vár, hogy ami egyszerre esik, egy mentésbe kerüljön.
    waiting = memcmp(&now, &last, sizeof(now)) ? waiting + 1 : 0;
    if ((waiting > 1 && since >= REST)
        || ((safe_x != last.x || safe_z != last.z) && since >= WALK_REST))
        write_out();
}

void autosave_now(const Hero *h)
{
    if (slot < 0)
        return;
    find_safe(h);
    snapshot(h);
    write_out();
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
