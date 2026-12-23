// Hátasok és kísérők: adatok, és a kísérők képességei a gazdagépen. A
// PlayerPacket.pet alsó négy bitje a kísérő, a felső négy a hátas azonosítója.

#ifndef PETS_H
#define PETS_H

#include <stdbool.h>
#include <stdint.h>

enum
{
#define MOUNT(id, key, ...) MOUNT_##key = id,
#define COMPANION(...)
#include "pets.def"
#undef MOUNT
#undef COMPANION
#define MOUNT(...)
#define COMPANION(id, key, ...) PET_##key = id,
#include "pets.def"
#undef MOUNT
#undef COMPANION
    MOUNT_COUNT = 7,
    PET_COUNT = 7,
};

typedef struct
{
    const char *name;
    uint8_t level;
    uint16_t price, speed;
    bool flies, swims;
    uint8_t seat; // 1/32 mező
    const char *text;
} MountDef;

typedef struct
{
    const char *name;
    uint8_t level;
    uint16_t price;
    uint8_t rest, value; // Másodperc két hatás közt
    const char *text;
} PetDef;

const MountDef *mount_def(int id); // NULL, ha nincs ilyen
const PetDef *pet_def(int id);

#define PET_BYTE(mount, pet) ((mount) << 4 | (pet))
#define POSE_CHARGE 32 // Tölti az ütését: a többiek képernyőjén is látszik
#define POSE_ALOFT 64 // A PlayerPacket.pose bitje: repül, nem érik el
#define POSE_GROUP 128 // Dungeonben a csapatos főellenséget választotta, lásd trial.h

struct NetParty;
void pets_tick(struct NetParty *party);
int pets_coins(int pet, int garas); // A szarkával több jár

#endif
