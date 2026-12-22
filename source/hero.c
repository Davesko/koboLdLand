#include "hero.h"

#include <string.h>

#include "effects.h"
#include "gfx.h"
#include "world.h"

#define RUN_SPEED  340
#define SWIM_SPEED 170
#define ROLL_SPEED 560
#define JUMP_SPEED 380
#define GRAVITY    22
#define BODY       FX(0.25)

void hero_init(Hero *hero, int32_t x, int32_t z, int16_t yaw, int class_id, KoboldLook look)
{
    memset(hero, 0, sizeof(*hero));
    hero->x = x;
    hero->z = z;
    hero->y = world_height(x, z);
    hero->yaw = yaw;
    hero->look = look;
    hero->class_id = class_id;
}

static int next_usable(const Hero *hero, SlotId slot, int after)
{
    const ClassDef *cls = content_class(hero->class_id);
    for (int i = 0; i < content_item_count; i++)
    {
        const ItemDef *item = &content_items[i];
        if (item->slot == slot && item->id > after && class_can_use(cls, item))
            return item->id;
    }
    return 0;
}

void hero_next_item(Hero *hero, SlotId slot, Rng *rng)
{
    Item *item = &hero->equipment[slot];
    int base = item->base_id;
    int rarity = item->rarity;

    // Előbb a ritkaságok sorban, aztán a következő alaptípus.
    if (base && rarity < RARITY_LEGENDARY)
        rarity++;
    else
    {
        base = next_usable(hero, slot, base);
        rarity = RARITY_COMMON;
    }

    if (base)
        item_make(rng, base, rarity, 10, item);
    else
        memset(item, 0, sizeof(*item));
}

void hero_equip_class(Hero *hero, int class_id, Rng *rng)
{
    hero->class_id = class_id;
    memset(hero->equipment, 0, sizeof(hero->equipment));
    for (int slot = 0; slot < SLOT_COUNT; slot++)
    {
        int base = next_usable(hero, slot, 0);
        if (base)
            item_make(rng, base, (slot + class_id) % 5, 10, &hero->equipment[slot]);
    }
}

static void start_roll(Hero *hero, int16_t yaw)
{
    hero->pose.roll = ROLL_FRAMES;
    hero->roll_yaw = yaw;
    hero->yaw = yaw;
}

void hero_update(Hero *hero, const Input *input, const Camera *camera)
{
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
    if ((input->pressed & KEY_A) && !pose->attack && !pose->roll && !pose->swimming)
        pose->attack = ATTACK_FRAMES;
    if ((input->pressed & KEY_Y) && grounded && !pose->roll && !pose->swimming)
        start_roll(hero, moving ? direction : hero->yaw);
    if ((input->pressed & KEY_B) && grounded && !pose->roll)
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
        speed = pose->swimming ? SWIM_SPEED : RUN_SPEED;

    if (speed)
    {
        hero->x += fx_mul(sinLerp(direction), speed);
        hero->z += fx_mul(cosLerp(direction), speed);
        world_push_out(&hero->x, &hero->z, BODY);
        pose->stride += speed * 4;
    }
    pose->moving = fx_clamp(pose->moving + (speed ? 5 : -5), 0, 31);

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
        hero->vy -= GRAVITY;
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
}

void hero_draw(const Hero *hero, int frame)
{
    // Árnyék a talajon, hogy ugrásnál látszódjon, hova érkezik.
    int32_t ground = world_height(hero->x, hero->z) + 80;
    if (!hero->pose.swimming)
    {
        v16 x = VIEW_X(hero->x), y = VIEW_Y(ground), z = VIEW_Z(hero->z), s = FX(0.16);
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

    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(4) | POLY_FOG);
    kobold_draw(&hero->look, hero->equipment, &hero->pose, hero->x, hero->y, hero->z,
                hero->yaw, frame);
}
