#include "explore.h"

#include <nds.h>
#include <gl2d.h>

#include "effects.h"
#include "gfx.h"
#include "panel.h"
#include "sky.h"
#include "world.h"
#include "world_draw.h"

#define HEROES    3
#define LOCK_FIND FX(9)
#define LOCK_KEEP FX(11)

static Hero heroes[HEROES];
static const int local = 0; // A hálózat bekötésekor net_local_slot() lesz
static Camera camera;
static Rng rng;
static int frame;

static void start(void)
{
    int32_t x, z;
    world_init();
    world_start(&x, &z);
    world_stream(x, z, 25);
    sky_init();
    effects_init();
    rng_init(&rng, 1977);
    frame = 0;

    // Két társ a tűznél, amíg nincs bekötve a hálózat.
    hero_init(&heroes[0], x, z, 16384, CLASS_WARRIOR, (KoboldLook){ BREED_HORNED, HAIR_BEANIE, 0 });
    hero_init(&heroes[1], x - FX(2.2), z - FX(3.1), 7000, CLASS_MAGE,
              (KoboldLook){ BREED_EARED, HAIR_MOHAWK, 4 });
    hero_init(&heroes[2], x + FX(1.7), z - FX(3.3), -6000, CLASS_SHAMAN,
              (KoboldLook){ BREED_SHAGGY, HAIR_DREADS, 2 });
    for (int i = 0; i < HEROES; i++)
        hero_equip_class(&heroes[i], heroes[i].progress.class_id, &rng);
    hero_fill_bag(&heroes[local], &rng);
    // Két kobold kezdetben sisak nélkül látszik.
    hero_take_off(&heroes[local], SLOT_HEAD);
    hero_take_off(&heroes[2], SLOT_HEAD);

    camera_init(&camera, heroes[local].x, heroes[local].y, heroes[local].z, 16384);
}

static void next_look(KoboldLook *look)
{
    look->skin = (look->skin + 1) % SKIN_COUNT;
    look->breed = (look->breed + 1) % BREED_COUNT;
    if (look->breed == 0)
        look->hair = (look->hair + 1) % HAIR_COUNT;
}

// A magunkra és a csapatra ható képesség már működik. A sebzés az
// ellenfelekkel együtt jön, azt majd a gazda számolja.
static void cast(int index)
{
    static const rgb colors[4] = { RGB15(31, 20, 6), RGB15(10, 24, 31), RGB15(28, 12, 31),
                                   RGB15(12, 31, 12) };
    Hero *hero = &heroes[local];
    if (hero->pose.attack || hero->pose.roll || hero->pose.swimming)
        return;
    SkillResult result = skill_start(&hero->skills, index, &hero->fighter);
    if (result == SKILL_NO_MANA)
        panel_notice("Nincs elég füstöd");
    if (result != SKILL_OK)
        return;

    const SkillDef *skill = content_skill(hero->skills.id[index]);
    for (int i = 0; i < HEROES; i++)
        if (skill->target == TARGET_PARTY
            || (i == local && (skill->target == TARGET_SELF || skill->target == TARGET_ALLY)))
            skill_apply(&rng, skill, 1, &hero->fighter, &heroes[i].fighter);

    hero->pose.attack = ATTACK_FRAMES;
    effects_puff(hero->x, hero->y + FX(0.9), hero->z);
    effects_burst(hero->x + sinLerp(hero->yaw), hero->y + FX(0.6),
                  hero->z + cosLerp(hero->yaw), colors[index]);
}

static void drink(Hero *hero)
{
    if (!hero->potions)
        panel_notice("Elfogyott az ital");
    else if (hero_drink(hero))
        effects_burst(hero->x, hero->y + FX(0.8), hero->z, RGB15(31, 8, 8));
}

static void touch(int x, int y)
{
    Hero *hero = &heroes[local];
    int index = 0;
    switch (panel_touch(hero, x, y, &index))
    {
        case PANEL_CLASS:
            hero_equip_class(hero, hero->progress.class_id % content_class_count + 1, &rng);
            panel_changed();
            break;
        case PANEL_LOOK:
            next_look(&hero->look);
            panel_changed();
            break;
        case PANEL_SKILL:
            cast(index);
            break;
        case PANEL_POTION:
            drink(hero);
            break;
        default:
            break;
    }
}

static void update_lock(const Hero *hero, bool toggle)
{
    if (toggle && camera.locked)
        camera.locked = false;
    else if (toggle)
        camera.locked = world_find_target(hero->x, hero->z, LOCK_FIND,
                                          &camera.target_x, &camera.target_z);
    if (camera.locked && fx_length(camera.target_x - hero->x, camera.target_z - hero->z) > LOCK_KEEP)
        camera.locked = false;
}

static void update(const Input *input)
{
    Hero *hero = &heroes[local];

    if (input->pressed & KEY_TOUCH)
        touch(input->touch_x, input->touch_y);
    if (input->pressed & KEY_SELECT)
        sky_skip();

    update_lock(hero, input->pressed & KEY_X);
    hero_update(hero, input, &camera);
    for (int i = 0; i < HEROES; i++)
        hero_update_body(&heroes[i], frame);
    world_stream(hero->x, hero->z, 1);
    camera_update(&camera, hero->x, hero->y, hero->z,
                  !!(input->held & KEY_L) - !!(input->held & KEY_R));

    // Amikor a csapás odaér, szikrázik a célpont.
    int32_t tx, tz;
    if (hero->pose.attack == ATTACK_FRAMES - 10
        && world_find_target(hero->x, hero->z, FX(1.9), &tx, &tz))
        effects_burst(tx, world_height(tx, tz) + FX(0.6), tz, RGB15(31, 28, 12));

    effects_update(hero->x, hero->z, frame);
    sky_update();
}

static void draw(void)
{
    const Hero *hero = &heroes[local];

    gfx_begin_frame();
    gfx_set_origin(hero->x, hero->y, hero->z);
    camera_apply(&camera, hero->x, hero->y, hero->z);
    sky_draw(&camera);
    world_draw(&camera);
    for (int i = 0; i < HEROES; i++)
    {
        int32_t distance = fx_length(heroes[i].x - hero->x, heroes[i].z - hero->z);
        if (distance < FX(12))
            hero_draw(&heroes[i], frame);
    }
    world_draw_water(&camera, frame);
    effects_draw();
    glFlush(0);
}

void explore_run(void)
{
    lcdMainOnTop();
    panel_init();
    bool loaded = gfx_init();
    start();
    if (!loaded)
        panel_notice("Nem fért be a textúralap");

    Input input = { 0 };
    do
    {
        // A wifi saját szálon fut, ezért nem swiWaitForVBlank.
        cothread_yield_irq(IRQ_VBLANK);
        input_update(&input);
        update(&input);
        panel_draw(heroes, HEROES, local);
        draw();
        frame++;
        // A START előbb a táskát zárja be, csak utána lép ki.
    } while (!(input.pressed & KEY_START) || panel_close());

    // Vissza a hívó képernyőihez.
    gfx_exit();
    lcdMainOnBottom();
    consoleDemoInit();
    glScreen2D();
}
