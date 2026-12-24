// A kobold kirajzolása: a külseje (look.h) és a viselt tárgyai (gear.h).

#ifndef KOBOLD_H
#define KOBOLD_H

#include <nds.h>

#include "look.h"
#include "loot.h"

typedef struct KoboldPose
{
    int16_t stride;     // Lépés szöge
    uint8_t moving;     // 0-31: mennyire lendül a lába
    uint8_t attack;     // Hátralévő képkockák, ATTACK_FRAMES-től
    uint8_t roll;       // Hátralévő képkockák, ROLL_FRAMES-től
    uint8_t charge;     // Ennyi képkockája tölti az ütést
    uint8_t wound;      // A mostani ütés előtt eddig töltötte
    bool airborne;
    bool swimming;
    bool riding;        // Nyeregben ül
    bool sitting;
    bool fallen;        // Elterülve fekszik
    uint8_t emote;      // EMOTE_, lásd emote.h
    uint16_t beat;      // Hányadik képkockája tart
} KoboldPose;

#define ATTACK_FRAMES 18
#define ROLL_FRAMES   24

rgb rarity_color(int rarity);
// Világkoordináta, a talp közepe. A frame a tétlen ringatózáshoz kell. A
// festéke azé, akit a gfx_paint_use() utoljára beállított.
void kobold_draw(const KoboldLook *look, const Item equipment[SLOT_COUNT],
                 const KoboldPose *pose, int32_t x, int32_t y, int32_t z,
                 int16_t yaw, int frame);
// Ugyanő messziről: pár doboz a fő színeivel, a talpához tolt mátrixszal. Mozdulatlan.
void kobold_far(const KoboldLook *look, const Item equipment[SLOT_COUNT]);
// Csak a feje, a nyaka helyén álló mátrixszal. A kobold_head.c-ben van.
void kobold_head(const KoboldLook *look, const Item *head);
int kobold_skin_tile(const KoboldLook *look);

#endif
