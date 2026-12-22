// Egy játékos koboldja a világban: hely, mozgás, felszerelés. Mindhárom játékos
// ugyanilyen, nincs kitüntetett "a játékos".

#ifndef HERO_H
#define HERO_H

#include "input.h"
#include "kobold.h"
#include "camera.h"
#include "skills.h"

#define BAG_SIZE    20
#define POTION_REST (10 * COMBAT_FPS)

typedef struct
{
    int32_t x, y, z;
    int32_t vy;
    int16_t yaw;
    int16_t roll_yaw;
    KoboldPose pose;

    KoboldLook look;
    Item equipment[SLOT_COUNT];
    Item bag[BAG_SIZE];

    Progress progress; // A kaszt is itt van
    Fighter fighter;   // Élet és füst (mana)
    SkillBar skills;
    uint8_t potions;
    uint16_t potion_wait; // Hátralévő képkockák a következő italig
} Hero;

void hero_init(Hero *hero, int32_t x, int32_t z, int16_t yaw, int class_id, KoboldLook look);
// Új kaszt: kezdő felszerelés, képességek, teli élet és füst. A táska marad.
void hero_equip_class(Hero *hero, int class_id, Rng *rng);
void hero_fill_bag(Hero *hero, Rng *rng); // Próbatárgyak, amíg nincs loot

// Egy táskahely tárgya a viselt helyére kerül, a régi vissza a táskába.
bool hero_can_wear(const Hero *hero, const Item *item);
bool hero_wear(Hero *hero, int bag_index);
bool hero_take_off(Hero *hero, SlotId slot); // Hamis, ha tele a táska
void hero_drop(Hero *hero, int bag_index);
// A jellemzők, ha az adott helyen ez a tárgy lenne. NULL: a mostani felszerelés.
void hero_stats(const Hero *hero, const Item *item, Stats *out);

bool hero_drink(Hero *hero); // Hamis, ha nincs ital, vagy még várni kell

void hero_update(Hero *hero, const Input *input, const Camera *camera);
// Élet, füst, töltődés és a talaj hatása. Képkockánként egyszer.
void hero_update_body(Hero *hero, int frame);
void hero_draw(const Hero *hero, int frame);

#endif
