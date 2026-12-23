// 3D rajzolás alapjai: textúralap, fényerő, dobozok és kamera felé forduló lapok.

#ifndef GFX_H
#define GFX_H

#include <nds.h>

#include "fx.h"

// A sorrend megegyezik a tools/make_atlas.py csempéivel.
typedef enum
{
    TILE_GRASS, TILE_GRASS2, TILE_FLOWERS, TILE_PATH, TILE_MOSS, TILE_ROCK, TILE_ASH, TILE_SNOW,
    TILE_SAND, TILE_WATER, TILE_PLANKS, TILE_BARK, TILE_LEAVES, TILE_WALL, TILE_ROOF, TILE_DOOR,
    TILE_CAP, TILE_STEM, TILE_DARK, TILE_CANVAS, TILE_ORE, TILE_LAVA, TILE_SNOW_LEAVES, TILE_LOG,
    TILE_SKIN, TILE_EYES, TILE_RASTA, TILE_CLOTH, TILE_LEATHER, TILE_MAIL, TILE_PLATE, TILE_BLADE,
    TILE_SMOKE, TILE_FLAME, TILE_SPARK, TILE_PLAIN, TILE_GEM, TILE_SHIELD, TILE_HAIR, TILE_STRAW,
    TILE_TENT_DOOR,
    TILE_DIGITS, // Három csempe, bennük négy-négy számjegy
} TileId;

// 1/32 mező egységben. A w és a d fél szélesség, a h teljes magasság, az y az
// alja. A top a teteje mérete: 32 egyenes doboz, 0 csúcsos.
typedef struct
{
    int8_t x, y, z;
    uint8_t w, h, d, top;
    uint8_t side, front, cap; // TILE_
} Box;

#define UNIT 64 // Egy Box-egység a GPU koordinátáiban

#define WHITE RGB15(31, 31, 31)

bool gfx_init(void);
void gfx_exit(void);
void gfx_begin_frame(void);

// A világ pontjai a gazdapont körül kerülnek a GPU-hoz, mert az csak -8..8-ig lát.
void gfx_set_origin(int32_t x, int32_t y, int32_t z);
static inline v16 gfx_view(int32_t value, int32_t origin)
{
    return (value - origin) >> 1;
}
extern int32_t gfx_origin[3];
extern int gfx_count; // Nagyjából ennyi látható lap ment ki ebben a képkockában
#define VIEW_X(v) gfx_view(v, gfx_origin[0])
#define VIEW_Y(v) gfx_view(v, gfx_origin[1])
#define VIEW_Z(v) gfx_view(v, gfx_origin[2])
void gfx_translate(int32_t x, int32_t y, int32_t z); // Világkoordinátába tol

// Látszhat-e, ami a hely körül margin sugarú körben van. A lista elemeit rajzolás
// előtt érdemes vele kiszűrni. A gfx_set_view adja meg, honnan nézünk.
#define GFX_FAR FX(24) // Kint eddig látni, a köd épp előtte zár
void gfx_set_view(int32_t x, int32_t z, int16_t yaw);
bool gfx_visible(int32_t x, int32_t z, int32_t margin);

void gfx_set_light(int r, int g, int b); // 0-31
void gfx_glow(bool on);                  // Igaz: a napszak nem sötétíti
void gfx_haze(rgb color, int amount);    // Távoli tárgyak párája, 0: nincs
void gfx_color(rgb tint, int shade);     // 0-31
rgb gfx_mix(rgb a, rgb b, int t);        // t: 0-31

// A csempe széle egy hajszállal beljebb van, különben a szomszéd csempe színe
// vékony vonalként átüt.
static inline void gfx_uv(int tile, int u, int v) // u, v: 0-16
{
    glTexCoord2t16(inttot16((tile & 7) * 16 + u) - (u == 16), inttot16((tile >> 3) * 16 + v) - (v == 16));
}

void gfx_box(const Box *box, rgb tint);
void gfx_set_billboard(int16_t camera_yaw);
// Kamera felé forduló sáv két pont között: nyíl, villám, csóva.
void gfx_beam(const int32_t from[3], const int32_t to[3], int32_t half, int tile);
void gfx_number(int32_t x, int32_t y, int32_t z, int32_t half, int value);
void gfx_billboard(int32_t x, int32_t y, int32_t z, int32_t half, int tile); // Világkoordináta

#endif
