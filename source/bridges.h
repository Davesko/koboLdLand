// A hidak: egyenes deszkapálya két part közt, korláttal. A két vége az út magasságán
// fekszik, közte enyhén ível. A helyüket a make bake számolja ki, lásd tools/lay.c.

#ifndef BRIDGES_H
#define BRIDGES_H

#include <stdbool.h>
#include <stdint.h>

#define BRIDGE_MAX 40
typedef struct
{
    uint16_t x0, z0, x1, z1; // A két vége, 1/16 mező
    int16_t y0, y1;          // Ott a magassága, 1/256 mező
    uint8_t half, arch;      // Fél szélesség és ívelés, 1/16 mező. Az arch 64 és 128 bitje: az eleje, a vége vízben áll
} Bridge;

typedef struct
{
    int32_t x, z, length, ux, uz; // Az egyik vége, a hossza és az iránya
    int32_t y0, y1, half, arch;
    bool shore0, shore1; // Azon a végén part van
} BridgeSpan;

void bridges_init(void);                         // A baked szerint
void bridges_use(const Bridge *all, int count);  // A make bake még csak készíti
int bridges_count(void);
const BridgeSpan *bridges_span(int i);
// A híd, amelyik a pont fölött van, vagy NULL. margin: ennyivel a szélén, slack: a végén túl is számít.
// along: az elejétől mért út, side: oldalra a közepétől.
const BridgeSpan *bridges_at(int32_t x, int32_t z, int32_t margin, int32_t slack, int32_t *along, int32_t *side);
// A hídfő körül a talaj a híd végéhez igazodik: 0-256, mennyire. level: ott a magasság.
int bridges_ramp(int x, int z, int32_t *level);
int32_t bridges_deck(int32_t x, int32_t z, int32_t none); // A pálya magassága egy GROUND_BRIDGE mezőn, vagy none
int32_t bridges_height(const BridgeSpan *s, int32_t along);
bool bridges_rail(int32_t x, int32_t z);          // Itt a korlát fut
bool bridges_over(int x, int z);                 // A mező a pálya alatt van
bool bridges_beside(int x, int z);               // Vagy pár mezőre mellette
// A korlát: aki a pályán jár, nem léphet le oldalt, csak ha átugorja. y: a talpa.
void bridges_hold(int32_t *x, int32_t *z, int32_t from_x, int32_t from_z, int32_t y);

#endif
