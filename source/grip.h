// Hogyan tartja a kobold a fegyverét: hol a két keze, merre áll a fegyver, és
// mennyire húzta fel. Csak számol, a kobold.c és a weapons.c ebből rajzol.
// A töltés és az ütés minden fegyverfajtánál a saját mozgása (grip.c, táblázat).

#ifndef GRIP_H
#define GRIP_H

#include <stdbool.h>
#include <stdint.h>

#define GRIP_ONE  256 // Ennyi egy Box-egység (gfx.h)
#define GRIP_PULL 32  // A teljesen felhúzott fegyver

typedef struct { int32_t x, y, z; } V3; // A kobold talpától, +z előre, +x a bal keze

typedef struct
{
    V3 at;                    // A markolat helye
    int16_t yaw, pitch, twist; // Ebben a sorrendben fordul. 0: hegyével fölfelé
    V3 left, right;           // A két kéz helye
    int16_t body;             // A felsőtest csavarása, a lábak maradnak
    int16_t lean;             // Előredőlés
    uint8_t pull;             // 0-GRIP_PULL
    bool ready;               // Most kell elengedni
    bool loosed;              // Kilőtte vagy eldobta: nincs a kezében
    bool stowed;              // A hátán van
} Grip;

struct KoboldPose;
// kind: a fegyver KIND_ fajtája, busy: a bal kezében pajzs vagy más van.
void grip_pose(Grip *grip, int kind, bool busy, const struct KoboldPose *pose, int frame);

// Egy kar két csontja a válltól a kézig. A csont a -y tengelye mentén nyúlik.
typedef struct { V3 from; int16_t angle, roll; int32_t length; } Bone;
void grip_arm(V3 shoulder, V3 hand, V3 elbow, Bone out[2]); // elbow: merre hajlik
V3 grip_turn(V3 v, int yaw);                // A függőleges tengely körül
V3 grip_point(const Grip *grip, V3 local);  // A fegyver pontja a kobold terében

#endif
