// A képek jelenetei, lásd preview.py.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arena_creator.h"
#include "bag.h"
#include "gear.h"
#include "gfx.h"
#include "kobold.h"
#include "market.h"
#include "menu_style.h"
#include "paint.h"
#include "paint_ui.h"
#include "quest_draw.h"
#include "quest_game.h"
#include "creature.h"
#include "effects.h"
#include "ground.h"
#include "hall_draw.h"
#include "spells.h"
#include "stable.h"
#include "world.h"

// --- Amit a képernyők a játék többi részétől kapnának ----------------------

static HostPacket packet = { .rewards[0].garas = 140 };
Stable stable_mine;
const HostPacket *net_party(void) { return &packet; }
int net_local_slot(void) { return 0; }
bool net_craft_busy(void) { return false; }
void net_craft_action(int a, int b, int c) { (void)a; (void)b; (void)c; }
void panel_notice(const char *text) { puts(text); }
void panel_changed(void) { }
void sfx_play(int sound, int32_t distance) { (void)sound; (void)distance; }
int hero_item_level(const Item *item) { return item->level; }
bool hero_can_wear(const Hero *hero, const Item *item) { (void)hero; (void)item; return true; }
bool hero_wear(Hero *hero, int i) { (void)hero; (void)i; return false; }
bool hero_take_off(Hero *hero, SlotId i) { (void)hero; (void)i; return false; }
void hero_drop(Hero *hero, int i) { (void)hero; (void)i; }
void hero_stats(const Hero *hero, const Item *item, Stats *out) { (void)hero; (void)item; *out = (Stats){ 0 }; }
bool stable_owns(int id) { (void)id; return false; }
void stable_choose(Hero *hero, int id) { (void)hero; (void)id; }
const char *stable_adopt(const Hero *hero, int garas, int id) { (void)hero; (void)garas; (void)id; return ""; }
int stable_level(int id) { return id; }
int stable_price(int id) { return id; }
bool story_trial(void) { return false; }

static const char *folder;
static int most, total, drawn;

static void view(int columns, int rows, int column, int row, int32_t *x, int32_t *y)
{
    *x = (2 * column - columns + 1) * FX(0.62);
    *y = (rows - 1 - 2 * row) * FX(0.72);
}

static void begin(int columns, int rows, int32_t up)
{
    preview_clear(columns * 128, rows * 148, 0x3c4a5c);
    gfx_begin_frame();
    gfx_set_origin(0, 0, 0);
    gfx_set_light(31, 31, 31);
    // Párhuzamos hatású, távoli kamera, hogy minden kobold szemből látszódjon.
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspectivef32(rows * 262, columns * 128 * FX_ONE / (rows * 148), FX(1), FX(100));
    glMatrixMode(GL_MODELVIEW);
    gluLookAtf32(0, FX(0.25) + up, FX(16), 0, FX(0.25) + 0, 0, 0, FX_ONE, 0);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK);
}

static void save(const char *name)
{
    char path[256];
    snprintf(path, sizeof(path), "%s/%s.ppm", folder, name);
    preview_save(path);
}

static void show(const KoboldLook *look, const Item *worn, int columns, int rows, int i, int yaw)
{
    int32_t x, y;
    view(columns, rows, i % columns, i / columns, &x, &y);
    int before = preview_polygons;
    kobold_draw(look, worn, &(KoboldPose){ 0 }, x, y, 0, yaw, 0);
    total += preview_polygons - before;
    drawn++;
    if (preview_polygons - before > most)
        most = preview_polygons - before;
}

// Egy tulajdonság minden változata egymás mellett.
static void options(const char *name, int option, int yaw)
{
    static const Item rags[SLOT_COUNT] = {
        [SLOT_BODY] = { .base_id = ITEM_LEATHER_BODY, .level = 1, .affixes[EXTRA_SEED].extra = SEED_RAG },
        [SLOT_LEGS] = { .base_id = ITEM_LEATHER_LEGS, .level = 1, .affixes[EXTRA_SEED].extra = SEED_RAG },
    };
    int count = look_options[option].count, rows = (count + 6) / 7;
    begin(7, rows, FX(1.5));
    for (int i = 0; i < count; i++)
    {
        KoboldLook look = { .hair_color = 5, .mark_color = 0, .eye_color = 4, .skin = 0 };
        *look_field(&look, option) = i;
        show(&look, rags, 7, rows, i, yaw);
    }
    save(name);
}

// Az orrok közelről, csak a fej: egy sor egy nézet.
static void noses(const char *name, int option, int skin, int yaw)
{
    int count = look_options[option].count;
    preview_clear(count * 148, 148, 0x3c4a5c);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspectivef32(131, count * FX_ONE, FX(1), FX(100));
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAtf32(0, FX(0.2) + FX(1.5), FX(16), 0, FX(0.2), 0, 0, FX_ONE, 0);
    for (int i = 0; i < count; i++)
    {
        KoboldLook look = { .skin = (skin + i) % 18, .eye_color = 4 };
        *look_field(&look, option) = i;
        if (option == LOOK_NOSE_SIZE)
            look.nose = NOSE_POTATO;
        kobold_draw(&look, (Item[SLOT_COUNT]){ { 0 } }, &(KoboldPose){ 0 }, (2 * i - count + 1) * FX(0.36), 0, 0, yaw, 0);
    }
    save(name);
}

static void random_look(void)
{
    Rng rng;
    rng_init(&rng, 2026);
    begin(7, 4, FX(1.5));
    for (int i = 0; i < 28; i++)
    {
        KoboldLook look = look_random(&rng);
        show(&look, (Item[SLOT_COUNT]){ { 0 } }, 7, 4, i, 2200);
    }
    save("veletlen");
}

static void gear_sheet(const char *name, int family, int yaw)
{
    static const uint8_t sets[4][4] = {
        { ITEM_PLATE_HEAD, ITEM_PLATE_BODY, ITEM_PLATE_HANDS, ITEM_PLATE_LEGS },
        { ITEM_MAIL_HEAD, ITEM_MAIL_BODY, ITEM_MAIL_HANDS, ITEM_MAIL_LEGS },
        { ITEM_LEATHER_HEAD, ITEM_LEATHER_BODY, ITEM_LEATHER_HANDS, ITEM_LEATHER_LEGS },
        { ITEM_CLOTH_HEAD, ITEM_CLOTH_BODY, ITEM_CLOTH_HANDS, ITEM_CLOTH_LEGS },
    };
    static const uint8_t weapons[] = { ITEM_SWORD, ITEM_AXE, ITEM_BOW, ITEM_DAGGER, ITEM_STAFF, ITEM_WAND, ITEM_MACE };
    Rng rng;
    rng_init(&rng, 5 + family);
    begin(7, 5, FX(1.5));
    for (int i = 0; i < 35; i++)
    {
        KoboldLook look = { .skin = i % 6, .ears = 1 + i % 9, .hair = i % HAIR_COUNT, .hair_color = i % 16 };
        Item worn[SLOT_COUNT];
        memset(worn, 0, sizeof(worn));
        rng_next(&rng);
        for (int k = 0; k < 4; k++, rng_next(&rng))
            item_make(&rng, sets[family][k], i / 7, 10, &worn[content_item(sets[family][k])->slot]);
        item_make(&rng, weapons[i % 7], i / 7, 10, &worn[SLOT_WEAPON]);
        if (i & 1)
            item_make(&rng, ITEM_SHIELD, i / 7, 10, &worn[SLOT_OFFHAND]);
        show(&look, worn, 7, 5, i, yaw);
    }
    save(name);
}

static void sub(const char *name)
{
    ui_flush();
    char path[256];
    snprintf(path, sizeof(path), "%s/%s.ppm", folder, name);
    preview_save_sub(path);
}

static void tap(Hero *hero, int x, int y, int to_x, int to_y)
{
    paint_ui_update(hero, &(Input){ .pressed = KEY_TOUCH, .held = KEY_TOUCH, .touching = true, .touch_x = x, .touch_y = y });
    if (to_x)
        paint_ui_update(hero, &(Input){ .held = KEY_TOUCH, .touching = true, .touch_x = to_x, .touch_y = to_y });
    paint_ui_update(hero, &(Input){ 0 });
}

static void creator(void)
{
    creator_open();
    arena_preview();
    sub("keszito_kaszt");
    arena_creator_update(&(Input){ .pressed = KEY_A });
    for (int i = 0; i < 6; i++)
    {
        char name[24];
        snprintf(name, sizeof(name), "keszito_%d", i + 1);
        arena_preview();
        sub(name);
        arena_creator_update(&(Input){ .pressed = KEY_Y });
    }
}

// A festés végig a képernyőn keresztül megy, ahogy a játékos csinálja.
static void painting(void)
{
    static Hero hero;
    Rng rng;
    rng_init(&rng, 12);
    hero.bag_size = 40;
    hero.progress = (Progress){ CLASS_WARRIOR, 12, 0 };
    hero.look = (KoboldLook){ .hair = HAIR_LONG, .hair_color = 4, .ears = EARS_BIG, .horns = HORNS_CURVED };
    static const uint8_t worn[] = { ITEM_SWORD, ITEM_SHIELD, ITEM_PLATE_HEAD, ITEM_PLATE_BODY, ITEM_PLATE_HANDS, ITEM_PLATE_LEGS };
    for (unsigned i = 0; i < sizeof(worn); i++)
    {
        item_make(&rng, worn[i], 2, 10, &hero.equipment[content_item(worn[i])->slot]);
        rng_next(&rng);
    }
    for (int i = 0; i < 9; i++)
        item_make(&rng, 1 + i * 2, i % 5, 10, &hero.bag[i]);
    for (int i = 1; i < PAINT_COLORS; i++)
        paint_mine.stock[i] = i == 13 ? 0 : 90 * i;
    bag_open();
    bag_draw(&hero);
    sub("taska");
    market_open(MARKET_PAINT);
    market_draw(&hero);
    sub("festekbolt");

    if (!paint_ui_open(&hero))
        abort();
    paint_ui_draw(&hero);
    tap(&hero, 40, 175, 0, 0);      // Önt
    tap(&hero, 245, 35, 0, 0);      // Rozsda
    tap(&hero, 60, 60, 0, 0);
    tap(&hero, 10, 175, 0, 0);      // Ecset
    tap(&hero, 120, 175, 0, 0);     // Tükör
    tap(&hero, 150, 175, 0, 0);     // 2x2
    tap(&hero, 245, 135, 0, 0);     // Arany
    tap(&hero, 20, 40, 64, 90);
    tap(&hero, 64, 90, 64, 140);
    paint_ui_draw(&hero);
    sub("festes");
    for (int place = 0; place < PAINT_PLACES; place++)
    {
        const uint8_t *art = paint_ui_art(place);
        gfx_paint_set(0, place, art);
    }
    gfx_paint_upload();
    static const int16_t turns[] = { 0, 2600, 8192, 16384 };
    gfx_paint_use(0);
    begin(4, 1, 0);
    for (int i = 0; i < 4; i++)
        show(&hero.look, hero.equipment, 4, 1, i, turns[i]);
    save("festve");
    paint_ui_close(&hero, true);
    if (paint_ui_shown() || !item_paint(&hero.equipment[SLOT_BODY]))
        abort();

    // Minden hely minden oldala más színű: így látszik, hogy jó helyre kerülnek-e.
    static uint8_t art[PAINT_BYTES];
    for (int face = 0; face < PAINT_FACES; face++)
        memset(art + face * PAINT_FACE, (1 + face * 3) * 17, PAINT_FACE);
    for (int face = 0; face < PAINT_FACES; face++) // A bal felső sarok jele
        for (int i = 0; i < 25; i++)
            paint_put(art, face, i % 5, i / 5, 2);
    for (int place = 0; place < PAINT_PLACES; place++)
        gfx_paint_set(0, place, art);
    gfx_paint_upload();
    begin(4, 1, FX(3));
    for (int i = 0; i < 4; i++)
        show(&hero.look, hero.equipment, 4, 1, i, i * 8192);
    save("oldalak");
    gfx_paint_use(-1);
}

void effects_puff(int32_t x, int32_t y, int32_t z) { (void)x; (void)y; (void)z; }
void effects_dust(int32_t x, int32_t y, int32_t z) { (void)x; (void)y; (void)z; }
void ground_ring(int32_t x, int32_t z, int32_t inner, int32_t outer, int32_t lift, rgb color)
{
    (void)x; (void)z; (void)inner; (void)outer; (void)lift; (void)color;
}
void ground_strip(int x0, int x1, int y0, int y1, int32_t lift, rgb color) { (void)x0; (void)x1; (void)y0; (void)y1; (void)lift; (void)color; }
void ground_warning(int32_t x, int32_t z, int32_t radius, int done, rgb color) { (void)x; (void)z; (void)radius; (void)done; (void)color; }
int spells_flash(int mob) { (void)mob; return 0; }
void hall_boss_shape(const ArenaMob *boss, int frame) { (void)boss; (void)frame; }
int hall_boss_height(int kind) { (void)kind; return 0; }
void hall_shield_draw(const ArenaMob *boss, int32_t x, int32_t y, int32_t z) { (void)boss; (void)x; (void)y; (void)z; }
void effects_burst(int32_t x, int32_t y, int32_t z, rgb color) { (void)x; (void)y; (void)z; (void)color; }
void effects_rise(int32_t x, int32_t y, int32_t z, int32_t area, int count, rgb color)
{
    (void)x; (void)y; (void)z; (void)area; (void)count; (void)color;
}

// Amit a felső képernyő mutat: a kamera ugyanott áll, ahol a játékban.
static void stage(int32_t x, int32_t z, int32_t back, int32_t up)
{
    preview_clear(512, 384, 0x3c4a5c);
    gfx_begin_frame();
    gfx_set_origin(x, world_height(x, z), z);
    gfx_set_light(31, 31, 31);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspectivef32(degreesToAngle(60), 256 * FX_ONE / 192, FX(0.1), FX(40));
    glMatrixMode(GL_MODELVIEW);
    camera_apply(&(Camera){ .x = x, .y = world_height(x, z) + up, .z = z - back }, x, world_height(x, z) + FX(0.5), z);
}

static void quest_props(void)
{
    static const char *const names[] = { "", "gatya", "jegsziv", "csontok", "borond", "bor", "sorompo", "kulcs" };
    static const uint8_t bodies[] = { 0, MOB_SLIME, MOB_WARDEN_ICE, MOB_BONES, MOB_REEF_CRAB, MOB_MAGMA, 0, 0 };
    int32_t x = FX(68.5), z = FX(132.5), y = world_height(x, z);
    char name[32];
    for (int game = 1; game < GAME_COUNT; game++)
    {
        quest_game_open(game, 11 + game, 1, false);
        for (int f = 0; game == GAME_SNEAK && f < 9000 && quest_game_clue()->eye != 2; f++)
            quest_game_update(&(Input){ 0 });
        stage(x, z, FX(3.4), FX(1.6));
        if (bodies[game])
            creature_corpse(bodies[game], false, x, z, 0);
        else if (game == GAME_PAINT)
            quest_draw_barrier(false, x, y, z);
        else
            quest_draw_sleeper(x, y, z, 20000, 1);
        quest_draw_clue(quest_game_clue(), x, y, z, 0, 0);
        snprintf(name, sizeof(name), "fent_%s", names[game]);
        save(name);
    }
    quest_game_close();
    stage(x, z, FX(4.5), FX(2.5));
    quest_draw_cart(100, x, y, z, 6000, true, 40);
    save("szeker");
    stage(x, z, FX(5), FX(2));
    quest_draw_barrier(true, x + FX(1.5), y, z);
    creature_corpse(MOB_MOLE, false, x - FX(1.5), z, 0);
    creature_corpse(MOB_WOLF, true, x, z - FX(1), 0);
    save("sorompo_vakond");
}

// A küldetések kisjátékai, pár mozdulattal megkezdve.
static void quest_games(void)
{
    static const uint8_t strokes[GAME_COUNT][5][4] = { // Honnan hova húz
        [GAME_SCRUB] = { { 40, 60, 200, 60 }, { 200, 76, 40, 76 }, { 40, 92, 200, 92 }, { 200, 108, 40, 108 }, { 40, 124, 200, 124 } },
        [GAME_ICE] = { { 60, 60, 60, 60 }, { 60, 60, 60, 60 }, { 60, 60, 60, 60 }, { 110, 90, 110, 90 }, { 130, 90, 130, 90 } },
        [GAME_BONES] = { { 148, 48, 62, 44 }, { 186, 48, 62, 44 }, { 224, 48, 62, 44 }, { 148, 90, 62, 78 }, { 186, 90, 120, 120 } },
        [GAME_LOCK] = { { 52, 90, 52, 130 }, { 128, 90, 128, 50 }, { 204, 90, 204, 110 } },
        [GAME_PEEL] = { { 26, 48, 120, 48 } },
        [GAME_PAINT] = { { 16, 48, 80, 48 }, { 218, 82, 218, 82 }, { 40, 66, 120, 66 }, { 218, 116, 218, 116 }, { 60, 90, 120, 100 } },
        [GAME_SNEAK] = { { 22, 100, 22, 100 } },
    };
    static const char *const names[] = { "", "gatya", "jegsziv", "csontok", "borond", "bor", "sorompo", "kulcs" };
    for (int game = 1; game < GAME_COUNT; game++)
    {
        quest_game_open(game, 11 + game, 1, false);
        for (int k = 0; k < 5; k++)
        {
            const uint8_t *s = strokes[game][k];
            if (!s[0])
                break;
            for (int f = 0; f <= 40; f++)
                quest_game_update(&(Input){ .pressed = f ? 0 : KEY_TOUCH, .held = KEY_TOUCH, .touching = true,
                                            .touch_x = s[0] + (s[2] - s[0]) * f / 40, .touch_y = s[1] + (s[3] - s[1]) * f / 40 });
            if (k < 4 && strokes[game][k + 1][0])
                quest_game_update(&(Input){ 0 });
        }
        quest_game_draw();
        char name[32];
        snprintf(name, sizeof(name), "kisjatek_%s", names[game]);
        sub(name);
    }
    while (quest_game_clue()->eye != 9 && quest_game_update(&(Input){ 0 }) == QG_RUNNING && total++ < 9000)
        ;
    total = 0;
    quest_game_draw();
    sub("kisjatek_vege");
    quest_game_close();
}

int main(int count, char **args)
{
    folder = count > 1 ? args[1] : ".";
    if (!gfx_init())
        return 1;
    ui_init();
    menu_colors();
    creator();
    painting();
    quest_games();
    quest_props();
    options("haj", LOOK_HAIR, 2600);
    options("haj_hatul", LOOK_HAIR, 13000);
    options("szem", LOOK_EYES, 0);
    options("orr", LOOK_NOSE, 3600);
    options("orrmeret", LOOK_NOSE_SIZE, 3600);
    noses("orr_szembol", LOOK_NOSE, 0, 0);
    noses("orr_ferden", LOOK_NOSE, 0, 3600);
    noses("orr_oldalt", LOOK_NOSE, 0, 7600);
    noses("orr_meretek", LOOK_NOSE_SIZE, 0, 2600);
    options("szemmeret", LOOK_EYE_SIZE, 0);
    options("szaj", LOOK_MOUTH, 0);
    options("ful", LOOK_EARS, 1200);
    options("szarv", LOOK_HORNS, 2600);
    options("szakall", LOOK_BEARD, 2600);
    options("disz", LOOK_MARKS, 0);
    options("minta", LOOK_PATTERN, 1200);
    options("farok", LOOK_TAIL, 12000);
    options("alkat", LOOK_BUILD, 1200);
    options("bor", LOOK_SKIN, 1200);
    random_look();
    gear_sheet("lemez", 0, 1800);
    gear_sheet("lanc", 1, 1800);
    gear_sheet("bor_pancel", 2, 1800);
    gear_sheet("szovet", 3, 1800);
    gear_sheet("lemez_hatul", 0, 14000);
    printf("A legtöbb lap egy koboldon: %d, átlag %d\n", most, total / drawn);
    return 0;
}
