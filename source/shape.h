// A földrészek formája: három kontinens és a két portálvilág. Minden táj néhány
// ellipszis, ezek összeolvadnak, a szélüket zaj gyűri partvonallá.

#ifndef SHAPE_H
#define SHAPE_H

#include <stdint.h>

// A tájak a rajz sorrendjében. Az Alvilág és a Tengerfenék barlang, annak nincs alakja.
typedef enum { LAND_NONE, LAND_GREEN, LAND_ASH, LAND_SNOW, LAND_NIGHT, LAND_LAVA, LAND_BLACK, LAND_GOLD, LAND_SAND,
               LAND_JUNGLE, LAND_SMOKE, LAND_EMBER, LAND_DEEP, LAND_ABYSS,
               LAND_HART, LANDS } LandId;

typedef struct
{
    int16_t x, z, w, h; // A közepe és a fél mérete, 1/256 darab
} Oval;

typedef struct
{
    int land;    // SHORE (2048) fölött szárazföld
    int region;  // LandId
    int hills;   // 0-96, a tájhatár hegylánca
    int river;   // A határfolyó közepe ennyi 1/256 világmezőre van
} Shape;

#define SHAPE_FAR 32000
Shape shape_at(int u, int v);       // Hely az elrendezésen, 1/256 mező
Oval shape_oval(LandId region);     // A táj nagyjából
int shape_continent(LandId region); // 1: nyugat, 2: kelet, 3: észak, 4: Szarvasliget, 0: külön világ

#endif
