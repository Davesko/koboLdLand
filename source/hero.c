#include "hero.h"

#include "bridges.h"
#include "breeds.h"
#include "sets.h"

#include <string.h>

#include "beasts.h"
#include "effects.h"
#include "gfx.h"
#include "net_party.h"
#include "pets.h"
#include "ride.h"
#include "slope.h"
#include "world.h"

#define RUN_SPEED  340
#define SWIM_SPEED 170
#define CHARGE_SPEED 190 // Töltés közben lassabb
#define ROLL_SPEED 560
#define JUMP_SPEED 380
#define GRAVITY    22
#define CHARGE_MAX (HOLD_FRAMES + PERFECT_FRAMES + 1)
#define BODY       FX(0.25)

void hero_init(Hero *hero, int32_t x, int32_t z, int16_t yaw, int class_id, KoboldLook look)
{
    memset(hero, 0, sizeof(*hero));
    hero->x = x;
    hero->z = z;
    hero->y = world_height(x, z);
    hero->yaw = yaw;
    hero->look = look;
    hero->progress.class_id = class_id;
    hero->bag_size = BAG_SIZE;
}

void hero_stats(const Hero *hero, const Item *item, Stats *out)
{
    int slot = item && item->base_id ? (int)content_item(item->base_id)->slot : -1;
    Stats gear = { 0 };
    Item worn[SLOT_COUNT];
    for (int i = 0; i < SLOT_COUNT; i++)
    {
        worn[i] = i == slot ? *item : hero->equipment[i];
        item_add_stats(&worn[i], &gear);
    }
    sets_add(worn, &gear);
    stats_for_player(&hero->progress, &gear, out);
    breed_stats(look_breed(&hero->look), out);
}

static void refresh_stats(Hero *hero)
{
    Stats stats;
    hero_stats(hero, NULL, &stats);
    fighter_set_stats(&hero->fighter, &stats, hero->progress.level);
}

_Static_assert(SAVE_BAG == BAG_MAX, "A táska mérete a mentés része");

void hero_load(Hero *hero, const SaveHero *saved)
{
    const Carry *c = &saved->carry;
    hero->look = saved->look;
    hero->progress = (Progress){ c->class_id, c->level, c->xp };
    hero->potions = c->potions;
    memcpy(hero->equipment, saved->equipment, sizeof(hero->equipment));
    memcpy(hero->bag, saved->bag, sizeof(hero->bag));
    hero->bag_size = breed_bag(look_breed(&hero->look), saved->bag_size);
    // Aki Bozontosból lett más, a zsebeiben hagyott holmihoz is hozzáfér.
    for (int i = hero->bag_size; i < saved->bag_size + 4 && i < BAG_MAX; i++)
        if (hero->bag[i].base_id)
            hero->bag_size = i + 1;
    for (int i = 0; i < SKILL_SLOTS; i++)
        hero->skills.id[i] = c->bar[i];

    Stats stats;
    hero_stats(hero, NULL, &stats);
    fighter_init(&hero->fighter, &stats, hero->progress.level);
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
    hero->pose.wound = hero->pose.charge;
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
        int32_t x = hero->x, z = hero->z;
        hero->x += dx / 4;
        hero->z += dz / 4;
        world_walk(&hero->x, &hero->z, x, z, BODY);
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
        pose->wound = pose->charge; // Az ütés innen folytatódik
        pose->charge = 0;
    }
    if (action < 0 && hero->queued && !hero->recover)
        action = BASIC;
    if (action >= 0)
    {
        hero->queued = false;
        hero->recover = (action == BASIC ? 22 : 26) * 100 / (hero->pace ? hero->pace : 100); // Mint a gazdánál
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
    int32_t ground = world_floor(hero->x, hero->z, hero->y);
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

    int32_t from_x = hero->x, from_z = hero->z;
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

    speed = hero_pace(hero, speed);
    if (speed)
    {
        hero->x += fx_mul(sinLerp(direction), speed);
        hero->z += fx_mul(cosLerp(direction), speed);
        world_walk(&hero->x, &hero->z, from_x, from_z, BODY);
        pose->stride += speed * 4;
    }
    if (hero->dash)
        dash_step(hero);
    if (!pose->swimming)
        bridges_hold(&hero->x, &hero->z, from_x, from_z, hero->y);
    if (!pose->swimming && slope_hold(&hero->x, &hero->z, from_x, from_z, hero->y) && (hero->pose.stride += 90) % 1440 < 90)
        effects_dust(hero->x, hero->y, hero->z);
    pose->moving = fx_clamp(pose->moving + (speed || hero->dash ? 5 : -5), 0, 31);

    // Rögzített célpontnál azzal szemben marad, különben a futás irányába fordul.
    if (camera->locked && !pose->roll)
        direction = fx_heading(camera->target_x - hero->x, camera->target_z - hero->z);
    if (moving || camera->locked)
        hero->yaw += fx_turn(hero->yaw, direction) / 4;

    ground = world_floor(hero->x, hero->z, hero->y);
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
    int32_t ground = world_floor(hero->x, hero->z, hero->y) + 80;
    if (!hero->pose.swimming && gfx_level(ground) && gfx_level(hero->y) && !fx_beyond(hero->x - gfx_origin[0], hero->z - gfx_origin[2], GFX_CLOSE))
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

    if (!hero->mount && !hero->pose.roll && fx_beyond(hero->x - gfx_origin[0], hero->z - gfx_origin[2], FX(20)))
    {
        glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(4) | POLY_FOG);
        glPushMatrix();
        gfx_translate(hero->x, hero->y, hero->z);
        glRotateYi(hero->yaw);
        kobold_far(&hero->look, hero->equipment);
        glPopMatrix(1);
        return;
    }
    if (hero->mount)
    {
        draw_rider(hero, frame);
        return;
    }
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(4) | POLY_FOG);
    if (hero->pose.fallen)
    {
        // Hanyatt, a dereka a saját helyén.
        glPushMatrix();
        gfx_translate(hero->x, hero->y + FX(0.16), hero->z);
        glRotateYi(hero->yaw);
        glRotateXi(-8192);
        glTranslatef32(0, FX(-0.45), 0);
        glRotateYi(-hero->yaw);
        glTranslatef32(-VIEW_X(hero->x), -VIEW_Y(hero->y), -VIEW_Z(hero->z));
        kobold_draw(&hero->look, hero->equipment, &(KoboldPose){ .fallen = true }, hero->x, hero->y, hero->z, hero->yaw, 0);
        glPopMatrix(1);
        return;
    }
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
