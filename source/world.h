// A nyílt világ adatai: talaj, magasság, tárgyak, ütközés. Nem rajzol.
// Egy mező 1,0 széles. Az x keletre, a z délre nő.
//
// A világ 8x8 mezős darabokból áll (content/world.def). Egyszerre csak a
// játékos környéke van kibontva: menet közben tölt, nincs zónaváltás.

#ifndef WORLD_H
#define WORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "fx.h"

#define CHUNK_CELLS 8
#define WATER_Y     FX(-0.25)
#define SWIM_Y      FX(-0.6) // A lebegő kobold talpa

typedef enum
{
    GROUND_GRASS,
    GROUND_MOSS,
    GROUND_ROCK,
    GROUND_ASH,
    GROUND_SNOW,
    GROUND_SAND,
    GROUND_PATH,
    GROUND_LAVA,
    GROUND_WATER,
    GROUND_BRIDGE,
} GroundId;

typedef enum
{
    PROP_NONE,
    PROP_TREE,
    PROP_MUSHROOM,
    PROP_BIG_MUSHROOM,
    PROP_ROCK,
    PROP_HOUSE,
    PROP_TENT,
    PROP_CAMPFIRE,
    PROP_DUMMY,
    PROP_MINE, PROP_BEACON, PROP_TABLE, PROP_SHELF,
    PROP_HALL,    // Nagy csarnok, 5x5
    PROP_BOAT,    // Felborult hajó, háznak
    PROP_TOWER,
    PROP_WALL,
    PROP_LAMP,
    PROP_STALL,
    PROP_WELL,
    PROP_PILLAR,  // A Lángoszlop
    PROP_BOARD,
    PROP_BARREL,
    PROP_CROP,
    PROP_FENCE,
    PROP_GRAVE,
    PROP_CRYSTAL,
    PROP_PRIVY,
    PROP_PIANO,
} PropId;

typedef struct
{
    int16_t cx, cz;
    bool loaded;
    uint8_t ground[CHUNK_CELLS][CHUNK_CELLS]; // [z][x]
    uint8_t prop[CHUNK_CELLS][CHUNK_CELLS];
    int16_t height[CHUNK_CELLS + 1][CHUNK_CELLS + 1]; // Sarkonként
    uint8_t shade[CHUNK_CELLS + 1][CHUNK_CELLS + 1];  // 0-31
} Chunk;

void world_init(void);
void world_start(int32_t *x, int32_t *z); // A kezdőhely
int world_width(void);                    // Mezőben
int world_depth(void);

// Képkockánként egyszer. Legfeljebb budget darabot bont ki, a közelit előbb.
// Visszaadja, hány darab hiányzik még.
int world_stream(int32_t x, int32_t z, int budget);
const Chunk *world_chunk(int cx, int cz); // NULL, ha nincs betöltve

GroundId world_ground(int cell_x, int cell_z);
PropId world_prop(int cell_x, int cell_z);
const char *world_place_name(int cell_x, int cell_z);

int32_t world_height(int32_t x, int32_t z); // A járható felszín
void world_push_out(int32_t *x, int32_t *z, int32_t radius); // Tárgyakból kitol
bool world_find_target(int32_t x, int32_t z, int32_t range, int32_t *tx, int32_t *tz);

#endif
