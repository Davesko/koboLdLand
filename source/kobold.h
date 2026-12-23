// A kobold kinézete és kirajzolása. A viselt tárgyak látszanak rajta.

#ifndef KOBOLD_H
#define KOBOLD_H

#include <nds.h>

#include "loot.h"

typedef enum
{
    BREED_HORNED, // Gyíkszerű, szarvas
    BREED_SHAGGY, // Kutyaszerű, lógó fülű
    BREED_EARED,  // Manószerű, nagy fülű
    BREED_COUNT
} BreedId;

typedef enum
{
    HAIR_BEANIE,
    HAIR_DREADS,
    HAIR_MOHAWK,
    HAIR_COUNT
} HairId;

#define SKIN_COUNT 6

// Ezt választja a játékos. A többit a felszerelés adja.
typedef struct
{
    uint8_t breed, hair, skin, coat;
} KoboldLook;

typedef struct
{
    int16_t stride;     // Lépés szöge
    uint8_t moving;     // 0-31: mennyire lendül a lába
    uint8_t attack;     // Hátralévő képkockák, ATTACK_FRAMES-től
    uint8_t roll;       // Hátralévő képkockák, ROLL_FRAMES-től
    uint8_t charge;     // Ennyi képkockája tölti az ütést
    bool airborne;
    bool swimming;
    bool riding;        // Nyeregben ül
    bool sitting;
} KoboldPose;

#define ATTACK_FRAMES 18
#define ROLL_FRAMES   24

rgb rarity_color(int rarity);
// Világkoordináta, a talp közepe. A frame a tétlen ringatózáshoz kell.
void kobold_draw(const KoboldLook *look, const Item equipment[SLOT_COUNT],
                 const KoboldPose *pose, int32_t x, int32_t y, int32_t z,
                 int16_t yaw, int frame);

#endif
