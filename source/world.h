// A nyílt világ adatai: talaj, magasság, tárgyak, ütközés. Nem rajzol.
// Egy mező 1,0 széles. Az x keletre, a z délre nő.
//
// A világot a land modul számolja ki 8x8 mezős darabokban. Egyszerre csak a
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
    PROP_SOLID,     // Nagy épület lába: nem látszik, csak megállít
    PROP_CATHEDRAL, // Lánghajlék, 9x9
    PROP_ARCH,      // Kapuív a kétmezős út fölött, átjárható
    PROP_STATUE,
    PROP_FOUNTAIN,  // Söröskorsó, 3x3
    PROP_TALL_HOUSE, PROP_BARREL_HOUSE, PROP_BOOT_HOUSE, // 3x3
    PROP_AQUEDUCT,  // Egy pillér, az ív négy mezőre keletre ér
    PROP_SHIP,      // Vízen áll
    PROP_WINDMILL, PROP_CRANE,
    PROP_DEAD_TREE, PROP_EYE_FLOWER, PROP_RIBS,
    PROP_SPIRE,     // Bazaltoszlop izzó erekkel
    PROP_VENT, PROP_LAVAFALL,
    PROP_BUTT,      // Óriási csikk
    PROP_DRIFT,     // Lebegő szikla, át lehet menni alatta
    PROP_SMOKE_GATE, PROP_EMBER_GATE,
    PROP_BAR, PROP_BOOKS, PROP_HEARTH, PROP_CHANDELIER, PROP_ALTAR, PROP_PEW,
    PROP_COLUMN, PROP_ROULETTE, PROP_SLOTS, PROP_CURTAIN, PROP_STOOL, PROP_PLANT,
    PROP_ANVIL, PROP_TELESCOPE, PROP_CART, PROP_BED, PROP_RUG, PROP_TUB,
    PROP_CAVE_WALL,  // Barlangfal: csak a szabad oldalai látszanak
    PROP_PALM, PROP_CACTUS, PROP_GOLD_TREE,
    PROP_GIANT_TREE, // 5x5
    PROP_PYRAMID,    // 9x9, hordókból
    PROP_GLOW_SHROOM, PROP_STALAGMITE,
    PROP_CAVE_MOUTH, // 3x3, a kapuhely tőle két mezővel délre van
    PROP_TEMPLE,     // 5x5
    PROP_PALACE,     // 7x7
    PROP_MUD_HOUSE, PROP_MENHIR,
    PROP_COLOSSUS,   // Kőből faragott óriásliba
    PROP_TRAP_FLOWER,
    PROP_CHEST,      // Rejtett láda, a chests modul rajzolja
    PROP_CORAL, PROP_KELP,
    // A nagy vadon növényei és sziklái, lásd flora.c
    PROP_ELDER_TREE, PROP_PINE, PROP_BIRCH, PROP_MANGROVE, PROP_BOULDER, PROP_CRAG,
    PROP_BUSH, PROP_FERN, PROP_LOG, PROP_STUMP, PROP_FLOWERS, PROP_REEDS, PROP_PEBBLES, PROP_THORNS, PROP_ICICLES,
    PROP_WATERFALL, PROP_ROCK_ARCH,
    PROP_SIGNPOST, // Lásd signs.c
    PROP_COUNT
} PropId;

typedef struct
{
    int16_t cx, cz;
    bool loaded;
    uint8_t mood;  // MOOD_
    int32_t base;  // A legmélyebb sarka: a rajzhoz ehhez képest kell a magasság
    bool tall;      // Több, mint 16 a szintkülönbsége: fél léptékben rajzoljuk
    uint8_t water; // 0: száraz, 1: vegyes, 2: csupa víz
    bool rocky;    // Van benne barlangfal (bare)
    uint8_t ground[CHUNK_CELLS][CHUNK_CELLS]; // [z][x]
    uint8_t prop[CHUNK_CELLS][CHUNK_CELLS];
    uint8_t cut[CHUNK_CELLS][CHUNK_CELLS];  // 0, vagy 1 + sarok (ÉK, DK, DNy, ÉNy) + 4 * a másik talaj
    uint8_t wet[CHUNK_CELLS]; // Soronként nyolc bit: vízfelszín kell fölé
    uint8_t bare[CHUNK_CELLS][CHUNK_CELLS]; // Barlangfal szabad oldalai: É, K, D, Ny bit
    int32_t height[CHUNK_CELLS + 1][CHUNK_CELLS + 1]; // Sarkonként
    uint8_t shade[CHUNK_CELLS + 1][CHUNK_CELLS + 1];  // 0-31
} Chunk;

typedef struct { int x,z,y; } SkyIsle;
#define SKY_COUNT 4
extern SkyIsle sky_isles[SKY_COUNT];
int32_t world_floor(int32_t x,int32_t z,int32_t feet);
void world_init(void);
void world_start(int32_t *x, int32_t *z); // A főváros tere
void world_home(int breed, int32_t *x, int32_t *z); // A fajta szülőfaluja, BREED_
int world_width(void);                    // Mezőben
int world_depth(void);

// Képkockánként egyszer. Legfeljebb budget darabot bont ki, a közelit előbb.
// Visszaadja, hány darab hiányzik még.
#define WORLD_ALL 200 // A teljes környék 169 darab, a budget 1 már menet közbeni
int world_stream(int32_t x, int32_t z, int budget);
const Chunk *world_chunk(int cx, int cz); // NULL, ha nincs betöltve

GroundId world_ground(int cell_x, int cell_z);
PropId world_prop(int cell_x, int cell_z);
void world_both(int cell_x, int cell_z, GroundId *ground, PropId *prop); // A kettő együtt feleannyi munka
bool world_tall(PropId prop); // Fal vagy ház: a kamera nem mehet át rajta
// Meddig szabad a kilátás a dir irányba (egységvektor), legfeljebb length.
int32_t world_clear_view(int32_t x, int32_t z, int32_t dir_x, int32_t dir_z, int32_t length);
void world_prop_solid(PropId prop, int cell_z, int32_t *half_x, int32_t *half_z); // Ekkora részén áll meg a test, 0: átjárható
bool world_blocks(PropId prop, int dx, int dz); // A közepétől ennyi mezőre állva útban van-e
int world_prop_half(PropId prop); // Ennyi mezőt foglal a közepétől minden irányban, a rajzán
// Kint minden nagyobb, mint a rajza: a házak és a fák kétszeresek. Tizenhatodban.
int world_prop_width(PropId prop, int cell_z);
int world_prop_height(PropId prop, int cell_z);
int world_prop_reach(PropId prop, int cell_z); // Ennyi mezőt foglal a közepétől a világban
// Mennyire meredek a terep, ha (dx, dz) egységvektor felé lép: emelkedés mezőnként.
#define STEEP FX(0.82) // Ennél meredekebbre nem lehet felmenni
int32_t world_climb(int32_t x, int32_t z, int32_t dx, int32_t dz);
// A lejtő iránya lefelé, egységvektor. Visszaadja a meredekségét.
int32_t world_downhill(int32_t x, int32_t z, int32_t *dx, int32_t *dz);
const char *world_place_name(int cell_x, int cell_z);

int32_t world_height(int32_t x, int32_t z); // A járható felszín, hídnál a pályája
int32_t world_rough(int32_t x, int32_t z);  // Ugyanaz, de a még be nem töltött tájon is tudja, nagyjából
void world_push_out(int32_t *x, int32_t *z, int32_t radius); // Tárgyakból kitol
// Egy 8 x 8-as darab fél mezős rácsa: 1-es bit, ahol egy ekkora test tárgyba lógna.
void world_stamp(int cx, int cz, int32_t radius, uint16_t rows[16]);
bool world_free(int32_t x, int32_t z, int32_t radius);        // Semmi sem áll ott útban
// Egy lépés után: kitol, vagy ha nincs hova, visszaállít a kiindulópontra.
void world_walk(int32_t *x, int32_t *z, int32_t from_x, int32_t from_z, int32_t radius);
void world_keep_in(int32_t *x, int32_t *z); // Csak a világ széle állítja meg
bool world_find_target(int32_t x, int32_t z, int32_t range, int32_t *tx, int32_t *tz);

#endif
