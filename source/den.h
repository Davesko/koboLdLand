// A saját kobold-odú: tizenhat bútorhely, trófeapolc és a próbabába. Mindenki
// ugyanazon a kapun megy be, de mindig valakinek az odújába: a PlayerPacket.den
// mondja, kiébe. A berendezés a külsővel (Outfit) együtt utazik.

#ifndef DEN_H
#define DEN_H

#include <stdbool.h>
#include <stdint.h>

#define DEN_PLACES   16
#define DEN_TROPHIES 13 // Tizenkét csarnok ura és a Bányarém

typedef struct
{
    uint8_t place[DEN_PLACES]; // Bútor sorszáma, 0: üres
    uint16_t trophies;         // Bitek: hall_index, a 12. a Bányarém
    uint8_t spare[6];
} DenLook;
_Static_assert(sizeof(DenLook) == 24, "A DenLook mérete a protokoll és a mentés része");

typedef struct
{
    DenLook look;
    uint32_t owned; // Megvett bútorok bitjei. Ami egyszer megvan, akárhányszor letehető
    uint32_t spare;
} Den;

typedef struct
{
    const char *name;
    uint16_t price;
    uint8_t prop;  // PROP_
    bool solid;    // Nem lehet átmenni rajta
} Furniture;

extern const int den_furniture_count; // A 0. az üres hely
const Furniture *den_furniture(int id); // NULL, ha nincs ilyen
void den_spot(int place, int *x, int *z); // Mező
void den_clean(DenLook *look);

#endif
