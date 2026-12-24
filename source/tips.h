// Első lépések: a kezdő a maga helyzetéhez illő tanácsot kap az alsó szalagon.
// Mindegyik egyszer jön. Amit a játékos már magától megtett, azt nem magyarázza.

#ifndef TIPS_H
#define TIPS_H

#include <stdbool.h>
#include <stdint.h>

#define TIPS_LEVEL  6   // Efölött már nem szól
#define TIP_FRAMES  240 // Ennyi ideig olvasható
#define TIP_GAP     300 // Két tanács közt

typedef enum
{
    TIP_WALK, TIP_GOAL, TIP_STRIKE, TIP_ROLL, TIP_LOCK, TIP_DRINK, TIP_SKILL, TIP_REST,
    TIP_COUNT // Egy bájtba fér a mentésben: Prefs.tips
} TipId;

typedef struct
{
    int level, action;  // action: amit most tesz, vagy -1
    bool moving, fight, danger, locked;
    bool weak, hurt;    // Fele alatt, illetve háromnegyede alatt az élete
    bool potion, skill; // Van itala, van kész képessége
    bool quiet;         // Szabad a szalag, más üzenet nem él
} TipView;

void tips_reset(void);
const char *tips_text(int tip);
// Képkockánként. A kiírandó szöveg, vagy NULL. A seen a mentett bitek.
const char *tips_update(const TipView *view, uint8_t *seen);

#endif
