#include "stable.h"

#include <nds.h>
#include <string.h>

#include "beasts.h"
#include "creature.h"
#include "net_party.h"
#include "panel.h"
#include "pets.h"
#include "ride.h"
#include "story.h"
#include "world.h"

Stable stable_mine;

// A kísérők helye a képernyőn. Nem utazik a hálózaton, mindenki magának számolja.
static struct { int32_t x, y, z; int16_t yaw, stride; uint8_t moving; int pet; } walkers[NET_MAX_PLAYERS];

void stable_init(void)
{
    stable_mine = (Stable){ 0 };
    memset(walkers, 0, sizeof(walkers));
    net_pets(0, 0);
}

bool stable_owns(int animal)
{
    return animal >> 4 ? stable_mine.mounts >> (animal >> 4) & 1 : stable_mine.pets >> (animal & 15) & 1;
}

int stable_price(int animal)
{
    return animal >> 4 ? mount_def(animal >> 4)->price : pet_def(animal & 15)->price;
}

int stable_level(int animal)
{
    return animal >> 4 ? mount_def(animal >> 4)->level : pet_def(animal & 15)->level;
}

const char *stable_adopt(const Hero *hero, int garas, int animal)
{
    if (stable_owns(animal))
        return "Már a tiéd";
    if (hero->progress.level < stable_level(animal) && !story_trial())
        return "Ehhez még fejlődnöd kell";
    if (garas < stable_price(animal))
        return "Nincs elég garas";
    if (net_craft_busy())
        return "Egy pillanat...";
    net_craft_action(ADOPT, animal, 0);
    if (animal >> 4)
    {
        stable_mine.mounts |= 1 << (animal >> 4);
        stable_mine.mount = animal >> 4;
        return "A tiéd! A nyereg gombbal ülsz fel";
    }
    stable_mine.pets |= 1 << animal;
    stable_mine.pet = animal;
    return "A tiéd! Már jön is melletted";
}

void stable_choose(Hero *hero, int animal)
{
    if (!stable_owns(animal))
        return;
    if (animal >> 4)
    {
        if (!hero->aloft)
            ride_leave(hero);
        if (!hero->mount)
            stable_mine.mount = animal >> 4;
    }
    else
        stable_mine.pet = stable_mine.pet == animal ? 0 : animal;
}

void stable_toggle(Hero *hero)
{
    if (hero->aloft)
        panel_notice("Előbb szállj le: tartsd az Y-t");
    else if (hero->mount)
        ride_leave(hero);
    else
    {
        const char *problem = ride_mount(hero, stable_mine.mount);
        if (problem)
            panel_notice(problem);
    }
}

static bool mate(int pet) { return pet >= 16; }

static bool floats(int pet)
{
    int kind = (pet & 255) - 16;
    return mate(pet) ? kind == MOB_BAT || kind == MOB_LANTERN || kind == MOB_THUNDERBIRD || kind == MOB_WISP
                       || kind == MOB_FROST || kind == MOB_EMBER
                     : beast_floats(pet);
}

void stable_follow(const Hero *hero, int slot, int pet)
{
    bool flier = floats(pet);
    int32_t s = sinLerp(hero->yaw), c = cosLerp(hero->yaw);
    // Mögötte balra a helye.
    int32_t wide = hero->mount ? FX(1.3) : FX(0.8);
    int32_t x = hero->x + fx_mul(c, wide) - fx_mul(s, FX(0.7));
    int32_t z = hero->z - fx_mul(s, wide) - fx_mul(c, FX(0.7));
    int32_t dx = x - walkers[slot].x, dz = z - walkers[slot].z, far = fx_length(dx, dz);
    if (walkers[slot].pet != pet || far > FX(9))
    {
        walkers[slot].x = x;
        walkers[slot].z = z;
        walkers[slot].y = hero->y;
        walkers[slot].pet = pet;
        walkers[slot].yaw = hero->yaw;
        return;
    }
    // Közel nem topog, távolabbról gyorsabban jön.
    int32_t step = far > FX(0.45) ? far / 9 : 0;
    if (step)
    {
        walkers[slot].x += dx / 9;
        walkers[slot].z += dz / 9;
        walkers[slot].yaw += (int16_t)(fx_heading(dx, dz) - walkers[slot].yaw) / 5;
        walkers[slot].stride += step * 6;
    }
    walkers[slot].moving = fx_clamp(walkers[slot].moving + (step ? 4 : -4), 0, 31);
    int32_t ground = world_height(walkers[slot].x, walkers[slot].z);
    if (ground < FX(-0.4))
        ground = FX(-0.4); // Úszik
    if (flier && hero->y > ground)
        ground = hero->y;
    walkers[slot].y += (ground - walkers[slot].y) / 4;
}

void stable_draw(const Hero *hero, int slot, int pet, int frame)
{
    if (!pet || walkers[slot].pet != pet || (hero->aloft && !floats(pet)))
        return;
    if (mate(pet))
    {
        // Kicsiként kezdi, a 10. és a 20. szinten megnő.
        static const uint16_t sizes[] = { 420, 560, 720 };
        int32_t hop = walkers[slot].moving ? sinLerp(walkers[slot].stride * 2 & 16383) / 14 : 0;
        if (floats(pet))
            hop = FX(0.45) + sinLerp(frame * 320 & 32767) / 9;
        creature_beast((pet & 255) - 16, beast_color(pet >> 8 & 255), sizes[beast_stage(pet >> 16)], walkers[slot].x,
                       walkers[slot].y + hop, walkers[slot].z, walkers[slot].yaw, frame);
        return;
    }
    beast_draw(PET_BYTE(0, pet), walkers[slot].x, walkers[slot].y, walkers[slot].z, walkers[slot].yaw,
               walkers[slot].stride, walkers[slot].moving, false, frame);
}
