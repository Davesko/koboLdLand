// Egy játékos koboldja a világban: hely, mozgás, felszerelés. Mind a négy játékos
// ugyanilyen, nincs kitüntetett "a játékos".

#ifndef HERO_H
#define HERO_H

#include "input.h"
#include "kobold.h"
#include "camera.h"
#include "save.h"
#include "skills.h"

#define BAG_SIZE    20 // Egy lapnyi, ennyivel indul
#define BAG_MAX     40
#define POTION_REST (10 * COMBAT_FPS)

typedef struct
{
    int32_t x, y, z;
    int32_t vy;
    int16_t yaw;
    int16_t roll_yaw;
    KoboldPose pose;
    uint8_t recover;     // Ennyi képkocka múlva üthet újra
    bool queued;         // Közben már kérte a következő ütést
    uint8_t dash;        // Roham vagy szökkenés hátralévő képkockái
    int32_t dash_x, dash_z;

    uint8_t mount;     // Amin ül: MOUNT_ vagy 0, lásd ride.h
    bool aloft;        // Repül vele
    uint8_t climb;     // Felszállás hátralévő képkockái
    int16_t gallop;

    KoboldLook look;
    Item equipment[SLOT_COUNT];
    Item bag[BAG_MAX];
    uint8_t bag_size;  // Ennyi hely van benne, a szabó növeli
    uint8_t trip;      // Ható mellékhatás: G_ azonosító vagy 0

    Progress progress; // A kaszt is itt van
    Fighter fighter;   // Élet és füst (mana)
    SkillBar skills;
    uint8_t potions;
    uint16_t potion_wait; // Hátralévő képkockák a következő italig
    uint8_t pace; // A játék üteme százalékban, 0: teljes
} Hero;

static inline int hero_pace(const Hero *hero, int speed) { return hero->pace ? speed * hero->pace / 100 : speed; }

void hero_init(Hero *hero, int32_t x, int32_t z, int16_t yaw, int class_id, KoboldLook look);
void hero_load(Hero *hero, const SaveHero *saved); // Mentett felszerelés, táska, szint

// Egy táskahely tárgya a viselt helyére kerül, a régi vissza a táskába.
int hero_item_level(const Item *item); // Ettől a szinttől viselhető
bool hero_can_wear(const Hero *hero, const Item *item);
bool hero_wear(Hero *hero, int bag_index);
bool hero_take_off(Hero *hero, SlotId slot); // Hamis, ha tele a táska
void hero_drop(Hero *hero, int bag_index);
// A jellemzők, ha az adott helyen ez a tárgy lenne. NULL: a mostani felszerelés.
void hero_stats(const Hero *hero, const Item *item, Stats *out);

bool hero_drink(Hero *hero); // Hamis, ha nincs ital, vagy még várni kell

// A támadás, amit most enged el: BASIC, HEAVY, PERFECT, vagy -1.
int hero_update(Hero *hero, const Input *input, const Camera *camera);
// Képességgel járó mozgás. leap: ugorva, ennyi idő alatt ér földet.
void hero_dash(Hero *hero, int32_t x, int32_t z, int frames, bool leap);
// Élet, füst, töltődés és a talaj hatása. Képkockánként egyszer.
void hero_update_body(Hero *hero, int frame);
void hero_draw(const Hero *hero, int frame);

#endif
