#include "wayhouse.h"

#include <nds.h>
#include <stdio.h>

#include "beasts.h"
#include "choice.h"
#include "craft.h"
#include "effects.h"
#include "errands.h"
#include "gfx.h"
#include "jobs_ui.h"
#include "land.h"
#include "market.h"
#include "marks.h"
#include "nameplate.h"
#include "net.h"
#include "net_party.h"
#include "packs.h"
#include "panel.h"
#include "pets.h"
#include "ride.h"
#include "regions.h"
#include "rests.h"
#include "sfx.h"
#include "shops.h"
#include "town.h"
#include "vows.h"
#include "world.h"

#define SPEED  FX(0.38) // Képkockánként. A gyalogos ötszöröse, a táj még épp betöltődik.
#define CRUISE FX(9)

enum { ROW_REST = 1, ROW_DRINK, ROW_SHOP, ROW_WORK, ROW_VOW, ROW_FLY };

static bool flying;
static int goal, pace;

static int32_t middle(int cell) { return cell * FX_ONE + FX_ONE / 2; }
static int here(const Hero *h) { return indoor(h->z >> 12) ? -1 : rest_near(h->x >> 12, h->z >> 12, REST_REACH); }

bool wayhouse_flying(void) { return flying; }
void wayhouse_stop(void) { flying = false; }
bool wayhouse_offer(const Hero *hero) { return !flying && here(hero) >= 0; }

const char *wayhouse_hint(const Hero *hero)
{
    if (!wayhouse_offer(hero))
        return NULL;
    return rest_at(here(hero))->town < 0 ? "A: fogadó, pihenés és bolt" : "A: pihenés és repülőjárat";
}

// A fogadós áruja a vidék szintjéhez illik.
static int shop_of(const Rest *r, int index)
{
    static const uint8_t early[] = { SHOP_SMITHY, SHOP_TAILOR, SHOP_BOWYER, SHOP_MAGIC };
    int level = region_level(habitat(r->x, r->z), r->x, r->z);
    return level < 8 ? early[index % 4] : level < 13 ? SHOP_FIRE_GOODS : level < 20 ? SHOP_ICE_SMITH : SHOP_EMBER_SHOP;
}

static int my_level(void) { return net_party()->rewards[net_local_slot()].progress.level; }

static void swear(Hero *hero, int id)
{
    choice_close();
    if (here(hero) < 0 || panel_fighting() || id == vow_mine || !vow_free(id, my_level()))
        return;
    if (id)
        vow_level = my_level();
    vow_mine = vow_clean(id);
    sfx_play(SFX_BLESS, 0);
    panel_notice(vow_oath(vow_mine));
}

static void open_vows(void)
{
    choice_open("Mire esküszöl?", swear);
    for (int k = 1; k <= VOWS; k++)
    {
        int vow = k % VOWS; // A feloldozás a végén
        choice_row(vow, vow_name(vow), vow == vow_mine ? "most ez" : "", 
                   vow == vow_mine || vow_free(vow, my_level()) ? vow_text(vow) : "Szintenként egy eskü. Lépj szintet!",
                   vow != vow_mine && vow_free(vow, my_level()));
    }
}

static void pick(Hero *hero, int id)
{
    int at = here(hero);
    if (at < 0 || panel_fighting())
    {
        choice_close();
        if (at >= 0)
            panel_notice("Harc közben senki nem ér rá");
        return;
    }
    if (id == ROW_SHOP)
    {
        choice_close();
        market_open(shop_of(rest_at(at), at));
        return;
    }
    if (id == ROW_VOW)
    {
        open_vows();
        return;
    }
    if (id == ROW_WORK)
    {
        jobs_ui_offer(hero);
        return;
    }
    if (net_craft_busy())
        return;
    if (id == ROW_DRINK)
    {
        net_craft_action(BUY_DRINK, 0, 0);
        return; // Több is kellhet: a lista nyitva marad
    }
    choice_close();
    if (id == ROW_REST)
    {
        net_craft_action(REST, REST_FIRE, 0);
        sfx_play(SFX_BLESS, 0);
        effects_burst(hero->x, hero->y + FX(0.6), hero->z, RGB15(31, 22, 8));
        panel_notice("Megmelegedtél. Mintha új farkad nőtt volna.");
        return;
    }
    goal = id - ROW_FLY;
    if (!rest_linked(at, goal))
        return;
    net_craft_action(REST, REST_FLY, goal);
    ride_leave(hero);
    hero->mount = MOUNT_ROC;
    hero->aloft = true;
    hero->pose = (KoboldPose){ .riding = true };
    hero->vy = pace = 0;
    flying = true;
    effects_puff(hero->x, hero->y + FX(0.4), hero->z);
    panel_notice("Kapaszkodj! És ne nézz le.");
}

void wayhouse_open(Hero *hero)
{
    int at = here(hero);
    if (at < 0)
        return;
    const Rest *r = rest_at(at);
    const NetReward *me = &net_party()->rewards[net_local_slot()];
    char side[20];
    choice_open(r->town < 0 ? "Útszéli fogadó" : "Pihenő és repülőjárat", pick);
    choice_row(ROW_REST, "Megpihenek a tűznél", "ingyen", "Teli élet, teli füst.", true);
    snprintf(side, sizeof(side), "%d garas", DRINK_PRICE);
    choice_row(ROW_DRINK, "Gyógyital", side, "Legfeljebb kilenc fér a zsebedbe.",
               me->garas >= DRINK_PRICE && me->potions < DRINK_MAX);
    choice_row(ROW_WORK, errand_mine.theme ? "A megbízásom" : "Hirdetőtábla", "munka",
               errand_mine.theme ? errand_title(&errand_mine) : "Mindig sír itt valaki. Fizet is.", true);
    choice_row(ROW_VOW, "Fogadalom", vow_mine ? vow_name(vow_mine) : "nincs", "Nehezebb élet, kövérebb jutalom.", true);
    if (r->town < 0)
    {
        choice_row(ROW_SHOP, "Mutasd az árut", "bolt", "Ami az úton lepottyant a szekerekről.", true);
        return;
    }
    // Előbb a saját földrész, utána a tengeren túliak.
    static const char *const lands[5] = { "A szigetek", "Nyugat", "Kelet", "Észak", "Szarvasliget" };
    int home = continent(r->x, r->z);
    for (int k = 0; k < 2 * rest_count(); k++)
    {
        int i = k % rest_count();
        const Rest *to = rest_at(i);
        int land = continent(to->x, to->z);
        if (!rest_linked(at, i) || (land != home) != (k >= rest_count()))
            continue;
        const Settlement *s = &settlements[to->town];
        bool found = rest_found >> to->town & 1, rich = me->garas >= rest_fare(at, i);
        snprintf(side, sizeof(side), "%d garas", rest_fare(at, i));
        char hint[72];
        snprintf(hint, sizeof(hint), land == home ? "Felszállás most. A madár tudja az utat." : "%s, a tengeren túl. Hosszú út lesz.", lands[land]);
        choice_row(ROW_FLY + i, found ? s->name : "Ismeretlen hely", found ? side : "",
                   !found ? "Előbb jussál el oda a saját lábadon." : rich ? hint : "Ennyi garasod nincs.",
                   found && rich);
    }
}

// --- Repülés -----------------------------------------------------------------

int wayhouse_fly(Hero *hero)
{
    // Leszállították, elesett vagy máshova ugrott: vége az útnak.
    if (!hero->mount)
        flying = false;
    if (!flying)
        return -1;
    const Rest *to = rest_at(goal);
    int32_t dx = middle(to->x) - hero->x, dz = middle(to->z) - hero->z, far = fx_length(dx, dz);
    // Finoman indul és érkezik.
    int wanted = far < FX(24) ? SPEED * (far / 64 + 64) / (FX(24) / 64 + 64) : SPEED;
    pace += pace < wanted ? 12 : 0;
    if (pace > wanted)
        pace = wanted;
    if (far <= pace + FX(0.5))
    {
        flying = false;
        return goal;
    }
    int16_t yaw = fx_heading(dx, dz);
    hero->yaw += fx_turn(hero->yaw, yaw) / 12;
    hero->x += fx_mul(sinLerp(yaw), pace);
    hero->z += fx_mul(cosLerp(yaw), pace);
    // A hegyeket idejében látja, és föléjük emelkedik.
    int32_t top = 0;
    for (int i = 0; i < 4; i++)
    {
        int32_t ahead = i * FX(11) < far ? i * FX(11) : far;
        int32_t up = land_height((hero->x + fx_mul(sinLerp(yaw), ahead)) >> 12, (hero->z + fx_mul(cosLerp(yaw), ahead)) >> 12);
        top = up > top ? up : top;
    }
    int32_t height = far < FX(30) ? CRUISE * (far >> 8) / (FX(30) >> 8) + FX(1) : CRUISE;
    int32_t step = (top + height - hero->y) / 40;
    hero->y += fx_clamp(step, -FX(0.16), FX(0.2));
    int32_t low = world_rough(hero->x, hero->z) + FX(1);
    if (hero->y < low)
        hero->y += (low - hero->y + 5) / 6;
    hero->vy = 0;
    hero->gallop = pace;
    hero->pose.riding = true;
    hero->pose.airborne = hero->aloft = true;
    hero->pose.moving = 31;
    hero->pose.stride += 900;
    return -1;
}

// --- Alakok ------------------------------------------------------------------

void wayhouse_push_out(int32_t *x, int32_t *z)
{
    int at = indoor(*z >> 12) ? -1 : rest_near(*x >> 12, *z >> 12, 2);
    if (at < 0)
        return;
    int32_t dx = *x - middle(rest_at(at)->x), dz = *z - middle(rest_at(at)->z);
    int32_t d = fx_length(dx, dz), limit = FX(0.65);
    if (d >= limit)
        return;
    if (!d)
        dz = d = 1;
    *x += dx * (limit - d) / d;
    *z += dz * (limit - d) / d;
}

static void draw_keeper(int at, int32_t x, int32_t z, int frame)
{
    const Rest *r = rest_at(at);
    int32_t px = middle(r->x), pz = middle(r->z);
    if (fx_beyond(px - x, pz - z, gfx_sight) || !gfx_visible(px, pz, FX(4)))
        return;
    static const uint8_t bodies[4] = { ITEM_CLOTH_BODY, ITEM_LEATHER_BODY, ITEM_CLOTH_BODY, ITEM_MAIL_BODY };
    Npc who = { .name = "", .x = r->x, .z = r->z, .shape = LOOK_KOBOLD, .breed = at % 3, .hair = at / 3 % 3,
                .skin = at * 5 % 6, .coat = at % 4, .body = bodies[at % 4],
                .head = r->town >= 0 ? ITEM_LEATHER_HEAD : 0, .trade = TRADE_SHOP, .secret = -1 };
    town_draw_one(&who, px, pz, x, z, frame);
    nameplate_add(r->town < 0 ? "Fogadós" : "Reptetőmester", r->town < 0 ? "Pihenés, bolt" : "Repülőjárat", px,
                  world_height(px, pz) + FX(1.65), pz, RGB15(31, 30, 25), RGB15(14, 27, 31), PLATE_MARK + (r->town < 0 ? MARK_BED : MARK_BIRD), rest_near(x >> 12, z >> 12, REST_REACH) == at);
    // A reptetőmester mellett ott vár a madár.
    if (r->town >= 0 && !flying)
        beast_draw(PET_BYTE(MOUNT_ROC, 0), px + FX(1.9), world_height(px + FX(1.9), pz - FX(0.8)), pz - FX(0.8), 2000, 0, 0, false, frame);
}

void wayhouse_draw(int32_t x, int32_t z, int frame)
{
    for (int i = 0; i < rest_count() && !indoor(z >> 12); i++)
        draw_keeper(i, x, z, frame);
}
