// Amit a világról előre kiszámoltunk: a térkép kicsinyített képe, a lelőhelyek és a
// táborok. A data/world.bin tartalma, a tools/bake.c készíti (make bake). A DSi-nek
// ezeket induláskor kiszámolni percekig tartana.

#ifndef BAKED_H
#define BAKED_H

#include "bridges.h"
#include "camps.h"
#include "nodes.h"
#include "plan.h"
#include "regions.h"
#include "rests.h"

#define BAKED_MAGIC 0x3a444c4bu

// A világ kicsinyített képe: mezője az elrendezés (plan.h) egy mezője, azaz 4,5 mező.
enum { GLOBE_W = PLAN_WIDTH, GLOBE_D = PLAN_DEPTH };
enum { GLOBE_GROUND = 15, GLOBE_WOOD = 16, GLOBE_BLOCKED = 32, GLOBE_LIT = 64, GLOBE_DARK = 128 };
static inline int globe_of(int cell) { return cell * 2 / 9; }
static inline int globe_middle(int g) { return (g * 9 + 4) / 2; }
static inline int globe_from(int g) { return (g * 9 + 1) / 2 * 2; } // A mező első pontja, fél mezőben

// A lelőhelyek és a táborok 64 mezős tömbök szerint sorban állnak.
#define BLOCK_CELLS  64
#define BLOCKS_W     (REGION_WIDTH / BLOCK_CELLS)
#define BLOCKS_D     (OUTDOOR_DEPTH / BLOCK_CELLS + 1) // Az utolsó sor a szobáké
#define BLOCKS       (BLOCKS_W * BLOCKS_D)

// Gödör: be lehet csúszni, de a meredek fala miatt gyalog nincs belőle kiút. Ezeken a
// mezőkön a slope modul enged kikapaszkodni.
typedef struct { int16_t x, z; uint8_t w, h; } Pit;
#define PIT_MAX 400
#define TEAR_MAX 160
#define DROP_MAX 600
#define WAY_PIECES 9000 // Ennyi szakasza lehet az utaknak, lásd ways.h

typedef struct
{
    uint32_t magic;
    uint16_t node_count, camp_count, rest_count, route_count;
    uint16_t node_first[BLOCKS + 1], camp_first[BLOCKS + 1];
    uint8_t globe[GLOBE_D][GLOBE_W];
    Pit pits[PIT_MAX]; // A végén üresek
    Bridge bridges[BRIDGE_MAX];
    uint16_t bridge_count, level_count;
    uint32_t tears[TEAR_MAX]; // A globe két élő szomszédja, ami közt nincs átjárás: hely * 2 + (lefelé), a végén 0
    // Fennsík, ahonnan sétálva nincs út, csak lecsúszva: a globe honnan és hova mezője, a végén 0.
    uint32_t drops[DROP_MAX][2];
    uint8_t levels[WAY_PIECES][2]; // Az utak szakaszainak magassága a két végén, 1/8 mező
    // Utána a Node, a Camp, a Rest, a GangRoute és a GangPoint tömb.
} Baked;

const Baked *baked(void);
const Node *baked_nodes(void);
const Camp *baked_camps(void);
const Rest *baked_rests(void);
bool baked_pit(int x, int z); // Mezőben
bool baked_pit_in(int x, int z, int side); // Van-e gödör a négyzetben
void baked_pits_use(const Pit *all); // Csak a saját gépen: a make bake még csak keresi őket
static inline uint8_t globe_at(int x, int z) // A világ mezőin, csak kültér
{
    int a = globe_of(x), b = globe_of(z);
    return (unsigned)a < GLOBE_W && (unsigned)b < GLOBE_D ? baked()->globe[b][a] : GROUND_WATER;
}
static inline int block_of(int x, int z)
{
    int b = z / BLOCK_CELLS < BLOCKS_D ? z / BLOCK_CELLS : BLOCKS_D - 1;
    return b * BLOCKS_W + x / BLOCK_CELLS;
}
// Az index a hely körüli reach mezőn belüli tömbök elemein fut végig. A break csak az
// épp futó tömbből lép ki.
#define BAKED_NEAR(i, first, x, z, reach) \
    for (int near_b = block_row((z) - (reach)), near_last = block_row((z) + (reach)); near_b <= near_last; near_b++) \
        for (int near_a = block_column((x) - (reach)); near_a <= block_column((x) + (reach)); near_a++) \
            for (int i = (first)[near_b * BLOCKS_W + near_a]; i < (first)[near_b * BLOCKS_W + near_a + 1]; i++)
static inline int block_row(int z) { return z < 0 ? 0 : z / BLOCK_CELLS < BLOCKS_D ? z / BLOCK_CELLS : BLOCKS_D - 1; }
static inline int block_column(int x) { return x < 0 ? 0 : x / BLOCK_CELLS < BLOCKS_W ? x / BLOCK_CELLS : BLOCKS_W - 1; }

#endif
