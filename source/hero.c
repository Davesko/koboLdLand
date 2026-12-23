#include "hero.h"

#include <string.h>

#include "beasts.h"
#include "effects.h"
#include "gfx.h"
#include "net_party.h"
#include "pets.h"
#include "ride.h"
#include "world.h"

#define RUN_SPEED  340
#define SWIM_SPEED 170
#define CHARGE_SPEED 190 // Töltés közben lassabb
#define ROLL_SPEED 560
#define JUMP_SPEED 380
#define GRAVITY    22
#define CHARGE_MAX (HOLD_FRAMES + PERFECT_FRAMES + 1)
#define BODY       FX(0.25)

#define START_LEVEL 10 // Próbaérték, hogy mind a négy képesség nyitva legyen

void hero_init(Hero *hero, int32_t x, int32_t z, int16_t yaw, int class_id, KoboldLook look)
{
    memset(hero, 0, sizeof(*hero));
    hero->x = x;
    hero->z = z;
    hero->y = world_height(x, z);
    hero->yaw = yaw;
    hero->look = look;
    hero->progress.class_id = class_id;
    hero->potions = 5;
    hero->bag_size = BAG_SIZE;
}

static int next_usable(const Hero *hero, SlotId slot, int after)
{
    const ClassDef *cls = content_class(hero->progress.class_id);
    for (int i = 0; i < content_item_count; i++)
    {
        const ItemDef *item = &content_items[i];
        if (item->slot == slot && item->id > after && class_can_use(cls, item))
            return item->id;
    }
    return 0;
}

void hero_stats(const Hero *hero, const Item *item, Stats *out)
{
    int slot = item && item->base_id ? (int)content_item(item->base_id)->slot : -1;
    Stats gear = { 0 };
    for (int i = 0; i < SLOT_COUNT; i++)
        item_add_stats(i == slot ? item : &hero->equipment[i], &gear);
    stats_for_player(&hero->progress, &gear, out);
}

static void refresh_stats(Hero *hero)
{
    Stats stats;
    hero_stats(hero, NULL, &stats);
    fighter_set_stats(&hero->fighter, &stats, hero->progress.level);
}

void hero_equip_class(Hero *hero, int class_id, Rng *rng)
{
    progress_init(&hero->progress, class_id);
    hero->progress.level = START_LEVEL;

    memset(hero->equipment, 0, sizeof(hero->equipment));
    for (int slot = 0; slot < SLOT_COUNT; slot++)
    {
        int base = next_usable(hero, slot, 0);
        if (base)
            item_make(rng, base, (slot + class_id) % 5, START_LEVEL, &hero->equipment[slot]);
    }

    SkillBook book;
    skill_defaults(&book, &hero->skills, &hero->progress);

    Stats stats;
    hero_stats(hero, NULL, &stats);
    fighter_init(&hero->fighter, &stats, hero->progress.level);
}

void hero_fill_bag(Hero *hero, Rng *rng)
{
    memset(hero->bag, 0, sizeof(hero->bag));
    for (int i = 0; i < 14; i++)
    {
        const ItemDef *item = &content_items[rng_range(rng, 0, ITEM_AMULET - 1)];
        // Az első nyolcat biztosan felveheti.
        while (i < 8 && !class_can_use(content_class(hero->progress.class_id), item))
            item = &content_items[rng_range(rng, 0, ITEM_AMULET - 1)];
        item_make(rng, item->id, i % 5, START_LEVEL, &hero->bag[i]);
    }
}

int hero_item_level(const Item *item)
{
    const ItemDef *def = content_item(item->base_id);
    return def && def->min_level > item->level ? def->min_level : item->level;
}

bool hero_can_wear(const Hero *hero, const Item *item)
{
    const ItemDef *def = content_item(item->base_id);
    return def && hero_item_level(item) <= hero->progress.level
           && class_can_use(content_class(hero->progress.class_id), def);
}

bool hero_wear(Hero *hero, int bag_index)
{
    Item *item = &hero->bag[bag_index];
    if (!hero_can_wear(hero, item))
        return false;
    Item *worn = &hero->equipment[content_item(item->base_id)->slot];
    Item old = *worn;
    *worn = *item;
    *item = old;
    refresh_stats(hero);
    return true;
}

bool hero_take_off(Hero *hero, SlotId slot)
{
    for (int i = 0; i < hero->bag_size; i++)
    {
        if (hero->bag[i].base_id)
            continue;
        hero->bag[i] = hero->equipment[slot];
        hero->equipment[slot] = (Item){ 0 };
        refresh_stats(hero);
        return true;
    }
    return false;
}

void hero_drop(Hero *hero, int bag_index)
{
    hero->bag[bag_index] = (Item){ 0 };
}

bool hero_drink(Hero *hero)
{
    if (!hero->potions || hero->potion_wait)
        return false;
    hero->potions--;
    hero->potion_wait = POTION_REST;
    fighter_heal(&hero->fighter, hero->fighter.stats.value[STAT_HP] * 2 / 5);
    return true;
}

static void start_roll(Hero *hero, int16_t yaw)
{
    hero->pose.roll = ROLL_FRAMES;
    hero->roll_yaw = yaw;
    hero->yaw = yaw;
}

void hero_dash(Hero *hero, int32_t x, int32_t z, int frames, bool leap)
{
    hero->dash = frames;
    hero->dash_x = x;
    hero->dash_z = z;
    hero->pose.roll = hero->pose.charge = 0;
    if (leap)
    {
        hero->vy = GRAVITY * frames / 2;
        hero->y += 1;
    }
}

// Kis lépésekben halad, hogy ne ugorja át a falat.
static void dash_step(Hero *hero)
{
    int32_t dx = (hero->dash_x - hero->x) / hero->dash, dz = (hero->dash_z - hero->z) / hero->dash;
    for (int i = 0; i < 4; i++)
    {
        hero->x += dx / 4;
        hero->z += dz / 4;
        world_push_out(&hero->x, &hero->z, BODY);
    }
    hero->dash--;
    if (hero->dash % 3 == 0)
        effects_dust(hero->x, hero->y, hero->z);
}

// Röviden nyomva gyenge ütés, tartva töltődik. Elengedéskor csap.
static int attack(Hero *hero, const Input *input)
{
    KoboldPose *pose = &hero->pose;
    int action = -1;
    if (hero->recover)
        hero->recover--;
    if (pose->roll || pose->swimming || hero->dash)
    {
        pose->charge = 0;
        hero->queued = false;
        return -1;
    }
    if (input->held & KEY_A)
    {
        if (pose->charge < CHARGE_MAX)
            pose->charge++;
    }
    else if (pose->charge)
    {
        if (pose->charge < HOLD_FRAMES)
            hero->queued = true;
        else
            action = pose->charge < HOLD_FRAMES + PERFECT_FRAMES ? PERFECT : HEAVY;
        pose->charge = 0;
    }
    if (action < 0 && hero->queued && !hero->recover)
        action = BASIC;
    if (action >= 0)
    {
        hero->queued = false;
        hero->recover = action == BASIC ? 22 : 26;
        pose->attack = ATTACK_FRAMES;
    }
    return action;
}

int hero_update(Hero *hero, const Input *input, const Camera *camera)
{
    if (hero->mount)
    {
        ride_update(hero, input, camera);
        return -1;
    }
    KoboldPose *pose = &hero->pose;
    int right = !!(input->held & KEY_RIGHT) - !!(input->held & KEY_LEFT);
    int forward = !!(input->held & KEY_UP) - !!(input->held & KEY_DOWN);
    bool moving = right || forward;
    // A kamerához képest: jobbra a -90 fok.
    int16_t direction = camera->yaw + fx_heading(-right, forward);
    int32_t ground = world_height(hero->x, hero->z);
    bool grounded = hero->y <= ground || pose->swimming;

    if (pose->attack)
        pose->attack--;
    int action = attack(hero, input);
    if (hero->dash)
        moving = false;
    if ((input->pressed & KEY_Y) && !hero->dash && grounded && !pose->roll && !pose->swimming)
        start_roll(hero, moving ? direction : hero->yaw);
    if ((input->pressed & KEY_B) && grounded && !pose->roll && !hero->dash)
    {
        hero->vy = JUMP_SPEED;
        pose->swimming = false;
        grounded = false;
    }

    int speed = 0;
    if (pose->roll)
    {
        pose->roll--;
        direction = hero->roll_yaw;
        speed = ROLL_SPEED;
        if (pose->roll % 6 == 0)
            effects_dust(hero->x, hero->y, hero->z);
    }
    else if (moving)
        speed = pose->swimming ? SWIM_SPEED : pose->charge > 8 ? CHARGE_SPEED : RUN_SPEED;

    if (speed)
    {
        hero->x += fx_mul(sinLerp(direction), speed);
        hero->z += fx_mul(cosLerp(direction), speed);
        world_push_out(&hero->x, &hero->z, BODY);
        pose->stride += speed * 4;
    }
    if (hero->dash)
        dash_step(hero);
    pose->moving = fx_clamp(pose->moving + (speed || hero->dash ? 5 : -5), 0, 31);

    // Rögzített célpontnál azzal szemben marad, különben a futás irányába fordul.
    if (camera->locked && !pose->roll)
        direction = fx_heading(camera->target_x - hero->x, camera->target_z - hero->z);
    if (moving || camera->locked)
        hero->yaw += (int16_t)(direction - hero->yaw) / 4;

    ground = world_height(hero->x, hero->z);
    bool deep = ground < SWIM_Y;
    int32_t floor = deep ? SWIM_Y : ground;
    if (grounded && hero->vy <= 0)
    {
        // Lejtőn is a talajon marad, de magas peremről leesik.
        if (hero->y - floor < FX(0.4))
            hero->y = floor;
        hero->vy = 0;
    }
    if (hero->y > floor)
    {
        hero->vy -= hero->trip == G_FLOAT ? GRAVITY / 2 : GRAVITY;
        hero->y += hero->vy;
    }
    if (hero->y <= floor)
    {
        if (hero->vy < -200)
            effects_dust(hero->x, floor, hero->z);
        hero->y = floor;
        hero->vy = 0;
    }
    pose->swimming = deep && hero->y <= SWIM_Y;
    pose->airborne = hero->y > floor;
    return action;
}

void hero_update_body(Hero *hero, int frame)
{
    Fighter *fighter = &hero->fighter;
    fighter_update(fighter);
    skillbar_update(&hero->skills);
    if (hero->potion_wait)
        hero->potion_wait--;

    // A láva éget, de amíg nincs halál a játékban, egy élet mindig marad.
    if (frame % 30 == 0 && !hero->pose.airborne
        && world_ground(hero->x >> 12, hero->z >> 12) == GROUND_LAVA)
    {
        int burn = fighter->stats.value[STAT_HP] / 12;
        fighter->hp = fighter->hp > burn ? fighter->hp - burn : 1;
        effects_burst(hero->x, hero->y + FX(0.3), hero->z, RGB15(31, 14, 3));
    }
}

static void draw_rider(const Hero *hero, int frame)
{
    int32_t y = hero->y + mount_def(hero->mount)->seat * FX_ONE / 32;
    // Ügetve dobál, repülve lassan ring.
    y += hero->aloft ? sinLerp(frame * 750 & 32767) / 24 : fx_mul(sinLerp(hero->pose.stride * 2), hero->pose.moving * 6);
    beast_draw(PET_BYTE(hero->mount, 0), hero->x, y - mount_def(hero->mount)->seat * FX_ONE / 32, hero->z, hero->yaw,
               hero->pose.stride, hero->pose.moving, hero->aloft, frame);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(4) | POLY_FOG);
    kobold_draw(&hero->look, hero->equipment, &hero->pose, hero->x, y - FX(0.2), hero->z, hero->yaw, frame);
}

void hero_draw(const Hero *hero, int frame)
{
    // Árnyék a talajon, hogy ugrásnál látszódjon, hova érkezik.
    int32_t ground = world_height(hero->x, hero->z) + 80;
    if (!hero->pose.swimming)
    {
        v16 x = VIEW_X(hero->x), y = VIEW_Y(ground), z = VIEW_Z(hero->z), s = hero->mount ? FX(0.36) : FX(0.16);
        glPolyFmt(POLY_ALPHA(12) | POLY_CULL_NONE | POLY_ID(9) | POLY_FOG);
        glBegin(GL_QUADS);
        glColor(0);
        gfx_uv(TILE_SMOKE, 0, 16);
        glVertex3v16(x - s, y, z + s);
        gfx_uv(TILE_SMOKE, 16, 16);
        glVertex3v16(x + s, y, z + s);
        gfx_uv(TILE_SMOKE, 16, 0);
        glVertex3v16(x + s, y, z - s);
        gfx_uv(TILE_SMOKE, 0, 0);
        glVertex3v16(x - s, y, z - s);
        glEnd();
    }

    if (hero->mount)
    {
        draw_rider(hero, frame);
        return;
    }
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(4) | POLY_FOG);
    if (hero->trip != G_GIANT)
    {
        kobold_draw(&hero->look, hero->equipment, &hero->pose, hero->x, hero->y, hero->z, hero->yaw, frame);
        return;
    }
    // A talpánál fogva nagyítva.
    glPushMatrix();
    gfx_translate(hero->x, hero->y, hero->z);
    glScalef32(FX(1.5), FX(1.5), FX(1.5));
    glTranslatef32(-VIEW_X(hero->x), -VIEW_Y(hero->y), -VIEW_Z(hero->z));
    kobold_draw(&hero->look, hero->equipment, &hero->pose, hero->x, hero->y, hero->z, hero->yaw, frame);
    glPopMatrix(1);
}
