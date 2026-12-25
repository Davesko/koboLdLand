#include "ride.h"

#include <nds.h>

#include "bridges.h"
#include "effects.h"
#include "pets.h"
#include "regions.h"
#include "slope.h"
#include "world.h"

#define WALK    340         // A gyalogos futás, ehhez mér a hátas sebessége
#define BODY    FX(0.35)
#define JUMP    430
#define GRAVITY 22
#define FLOATS  FX(-0.42)   // Úszó hátas talpa
#define OVER    FX(3.0)     // Efölött a fák és a házak nem állítják meg
#define CEILING FX(18)      // Ennyire a táj fölé. Aki ennél magasabban van, lassan ereszkedik.
#define LIFT    140         // Emelkedés és süllyedés képkockánként
#define SWOOP   FX(0.3)     // Akadály fölé legfeljebb ilyen gyorsan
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
    // Aki egy fához simul, azt a kitolás kerekítése még arrébb tenné pár egységgel: az szabad.
    return !fx_beyond(x - hero->x, z - hero->z, FX(0.03));
}

static int32_t surface(int32_t x, int32_t z, int32_t feet, const MountDef *def)
{
    int32_t ground = world_floor(x, z, feet);
    return def->swims && ground < FLOATS ? FLOATS : ground;
}

// Ennyivel közelít a célhoz egy képkocka alatt: lassul a végén, de pontosan odaér.
static int32_t glide(int32_t left, int part, int32_t most)
{
    int32_t step = (left + part - 1) / part;
    return step < most ? step : most;
}

static void fly(Hero *hero, const Input *input, const MountDef *def)
{
    int32_t floor = surface(hero->x, hero->z, hero->y, def);
    bool rise = input->held & KEY_B, sink = input->held & KEY_Y;
    if (sink) { hero->climb=0; rise=false; }
    if (hero->climb)
    {
        hero->climb--;
        rise = !sink;
    }
    hero->vy += ((rise ? LIFT : 0) - (sink ? LIFT : 0) - hero->vy) / 5;
    if (!rise && !sink && hero->vy > -5 && hero->vy < 5) hero->vy=0;

    // A felhők alatt marad. A plafon a tájat követi, ezért puhán: a dombok ne rázzák.
    int32_t land = world_rough(hero->x, hero->z), top = (land > 0 ? land : 0) + CEILING;
    if (hero->y < top)
    {
        int32_t room = glide(top - hero->y, 8, LIFT);
        if (hero->vy > room) hero->vy = room;
    }
    else
    {
        if (hero->vy > 0) hero->vy = 0;
        hero->y -= glide(hero->y - top, 16, LIFT);
    }
    hero->y += hero->vy;
    bool deck = floor > land + OVER; // Lebegő udvar: az alatta lévő fák nem zavarnak
    int32_t low = deck || free_below(hero) ? floor : floor + OVER;
    if (!def->swims && low < FLOATS) low=FLOATS;
    if (hero->y < low)
    {
        // Domb vagy háztető fölé puhán emelkedik, de a földbe sosem merül.
        hero->y += glide(low - hero->y, 6, SWOOP);
        if (hero->y < floor) hero->y = floor;
        if (hero->vy<0) hero->vy=0;
    }
    if (sink && (def->swims || floor >= SWIM_Y) && low == floor && hero->y <= floor + FX(0.12))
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
    int wanted = moving ? hero_pace(hero, WALK * def->speed / 100) : 0;
    // A földön kicsit lassabb, amelyik repülni szokott.
    if (def->flies && !hero->aloft)
        wanted = wanted * 2 / 3;
    hero->gallop += (wanted - hero->gallop) / 8 + (wanted > hero->gallop) - (wanted < hero->gallop);
    if (moving)
        hero->yaw += fx_turn(hero->yaw, camera->yaw + fx_heading(-right, forward)) / 5;

    // Kis lépésekben, hogy gyorsan se menjen át a falon.
    int32_t from_x = hero->x, from_z = hero->z;
    int steps = hero->gallop / 400 + 1;
    for (int i = 0; i < steps; i++)
    {
        int32_t step_x = hero->x, step_z = hero->z;
        hero->x += fx_mul(sinLerp(hero->yaw), hero->gallop / steps);
        hero->z += fx_mul(cosLerp(hero->yaw), hero->gallop / steps);
        if (hero->aloft && hero->y > world_rough(hero->x, hero->z) + OVER - FX(0.3))
            world_keep_in(&hero->x, &hero->z);
        else
            world_walk(&hero->x, &hero->z, step_x, step_z, BODY);
    }
    if (!hero->aloft)
        bridges_hold(&hero->x, &hero->z, from_x, from_z, hero->y);
    if (!hero->aloft && hero->y > FLOATS + FX(0.1) && slope_hold(&hero->x, &hero->z, from_x, from_z, hero->y))
        hero->gallop = hero->gallop * 7 / 8;
    pose->stride += hero->gallop * 3;
    pose->moving = fx_clamp(hero->gallop / 16, 0, 31);

    if (hero->aloft)
    {
        fly(hero, input, def);
        pose->airborne = hero->aloft;
        return;
    }

    int32_t ground = world_floor(hero->x, hero->z, hero->y), floor = surface(hero->x, hero->z, hero->y, def);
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
            hero->aloft = pose->airborne = true;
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
