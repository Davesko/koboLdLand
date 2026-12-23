#include "ride.h"

#include <nds.h>

#include "effects.h"
#include "pets.h"
#include "regions.h"
#include "world.h"

#define WALK    340         // A gyalogos futás, ehhez mér a hátas sebessége
#define BODY    FX(0.35)
#define JUMP    430
#define GRAVITY 22
#define FLOATS  FX(-0.42)   // Úszó hátas talpa
#define OVER    FX(3.0)     // Efölött a fák és a házak nem állítják meg
#define CEILING FX(6.2)
#define LIFT    140         // Emelkedés és süllyedés képkockánként
#define TAKEOFF 100         // Ennyi képkockán át magától emelkedik

const char *ride_mount(Hero *hero, int mount)
{
    const MountDef *def = mount_def(mount);
    if (!def)
        return "Nincs hátasod";
    if (indoor(hero->z >> 12))
        return "Bent nem fér el";
    if (hero->pose.swimming && !def->swims)
        return "Ez nem tud úszni";
    if (hero->dash || hero->pose.roll || hero->pose.airborne)
        return "Előbb állj meg";
    hero->mount = mount;
    hero->aloft = false;
    hero->gallop = hero->climb = 0;
    hero->pose = (KoboldPose){ .riding = true };
    hero->recover = 0;
    hero->queued = false;
    effects_puff(hero->x, hero->y + FX(0.4), hero->z);
    return NULL;
}

void ride_leave(Hero *hero)
{
    if (!hero->mount)
        return;
    hero->mount = 0;
    hero->aloft = false;
    hero->gallop = hero->climb = 0;
    hero->pose = (KoboldPose){ 0 };
    effects_puff(hero->x, hero->y + FX(0.4), hero->z);
}

// Le lehet-e itt szállni: nem áll útban semmi.
static bool free_below(const Hero *hero)
{
    int32_t x = hero->x, z = hero->z;
    world_push_out(&x, &z, BODY);
    return x == hero->x && z == hero->z;
}

static int32_t surface(int32_t x, int32_t z, const MountDef *def)
{
    int32_t ground = world_height(x, z);
    return def->swims && ground < FLOATS ? FLOATS : ground;
}

static void fly(Hero *hero, const Input *input, const MountDef *def)
{
    int32_t floor = surface(hero->x, hero->z, def);
    bool rise = input->held & KEY_B, sink = input->held & KEY_Y;
    if (hero->climb)
    {
        hero->climb--;
        rise = !sink;
    }
    hero->vy += ((rise ? LIFT : 0) - (sink ? LIFT : 0) - hero->vy) / 5;
    hero->y += hero->vy;

    // Domb fölé magától emelkedik, a felhők alatt marad.
    if (hero->y > floor + CEILING)
        hero->y += (floor + CEILING - hero->y) / 8;
    int32_t low = free_below(hero) ? floor : floor + OVER;
    if (hero->y < low)
    {
        int32_t up = (low - hero->y) / 5;
        hero->y += up > 260 ? 260 : up + 1;
    }
    if (sink && low == floor && hero->y <= floor + FX(0.12))
    {
        hero->aloft = false;
        hero->y = floor;
        hero->vy = 0;
        effects_dust(hero->x, hero->y, hero->z);
    }
}

void ride_update(Hero *hero, const Input *input, const Camera *camera)
{
    const MountDef *def = mount_def(hero->mount);
    KoboldPose *pose = &hero->pose;
    if (!def || indoor(hero->z >> 12) || (!hero->aloft && input->pressed & (KEY_A | KEY_Y)))
    {
        ride_leave(hero);
        return;
    }

    int right = !!(input->held & KEY_RIGHT) - !!(input->held & KEY_LEFT);
    int forward = !!(input->held & KEY_UP) - !!(input->held & KEY_DOWN);
    bool moving = right || forward;
    int wanted = moving ? WALK * def->speed / 100 : 0;
    // A földön kicsit lassabb, amelyik repülni szokott.
    if (def->flies && !hero->aloft)
        wanted = wanted * 2 / 3;
    hero->gallop += (wanted - hero->gallop) / 8 + (wanted > hero->gallop) - (wanted < hero->gallop);
    if (moving)
        hero->yaw += (int16_t)(camera->yaw + fx_heading(-right, forward) - hero->yaw) / 5;

    // Kis lépésekben, hogy gyorsan se menjen át a falon.
    int steps = hero->gallop / 400 + 1;
    for (int i = 0; i < steps; i++)
    {
        hero->x += fx_mul(sinLerp(hero->yaw), hero->gallop / steps);
        hero->z += fx_mul(cosLerp(hero->yaw), hero->gallop / steps);
        if (hero->aloft && hero->y > world_height(hero->x, hero->z) + OVER - FX(0.3))
            world_keep_in(&hero->x, &hero->z);
        else
            world_push_out(&hero->x, &hero->z, BODY);
    }
    pose->stride += hero->gallop * 3;
    pose->moving = fx_clamp(hero->gallop / 16, 0, 31);

    if (hero->aloft)
    {
        fly(hero, input, def);
        pose->airborne = hero->aloft;
        return;
    }

    int32_t ground = world_height(hero->x, hero->z), floor = surface(hero->x, hero->z, def);
    if (!def->swims && ground < SWIM_Y && hero->y <= SWIM_Y + FX(0.2))
    {
        ride_leave(hero); // Beleállt a mély vízbe: a lovas úszik tovább
        return;
    }
    bool grounded = hero->y <= floor + 8 || (!hero->vy && hero->y - floor < FX(0.5));
    if (grounded && input->pressed & KEY_B)
    {
        hero->vy = JUMP;
        grounded = false;
        if (def->flies)
        {
            hero->aloft = true;
            hero->vy = 0;
            hero->climb = TAKEOFF;
            effects_dust(hero->x, hero->y, hero->z);
            return;
        }
    }
    if (grounded)
    {
        hero->y = floor;
        hero->vy = 0;
        if (hero->gallop > 300 && (pose->stride & 32767) < hero->gallop * 3)
            effects_dust(hero->x, hero->y, hero->z);
    }
    else
    {
        hero->vy -= GRAVITY;
        hero->y += hero->vy;
        if (hero->y <= floor)
        {
            hero->y = floor;
            hero->vy = 0;
            effects_dust(hero->x, hero->y, hero->z);
        }
    }
    pose->airborne = !grounded;
}
