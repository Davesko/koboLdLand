// Egy játékos koboldja a világban: hely, mozgás, felszerelés. Mindhárom játékos
// ugyanilyen, nincs kitüntetett "a játékos".

#ifndef HERO_H
#define HERO_H

#include "input.h"
#include "kobold.h"
#include "camera.h"

typedef struct
{
    int32_t x, y, z;
    int32_t vy;
    int16_t yaw;
    int16_t roll_yaw;
    KoboldPose pose;

    KoboldLook look;
    uint8_t class_id;
    Item equipment[SLOT_COUNT];
} Hero;

void hero_init(Hero *hero, int32_t x, int32_t z, int16_t yaw, int class_id, KoboldLook look);
// Az adott hely következő tárgya, amit a kaszt viselhet. A végén üres.
void hero_next_item(Hero *hero, SlotId slot, Rng *rng);
void hero_equip_class(Hero *hero, int class_id, Rng *rng);

void hero_update(Hero *hero, const Input *input, const Camera *camera);
void hero_draw(const Hero *hero, int frame);

#endif
