#include "minimap.h"

#include <nds.h>
#include <string.h>

#include "fx.h"
#include "menu_style.h"
#include "ui.h"

#define SLACK 6                       // Ennyi képpontot mozoghat a játékos új alap nélkül
#define BASE_R (MAP_RADIUS + 9)       // Így a sarkok felé mozogva sem lóg ki a korong
#define BASE (BASE_R * 2 + 1)
#define PIXEL 1024                    // Egy képpont a világban (20.12)
#define CELLS (BASE / CELL_PIXELS + 3)

static uint8_t base[BASE][BASE];
static enum { BASE_EMPTY, BASE_GROUND, BASE_DONE } state;
static int base_x, base_z;            // Az alap közepe, világképpontban
static bool base_built;
static int32_t me_x, me_z;
static int16_t yaw;
static bool known;

int minimap_prop_color(PropId prop)
{
    switch(prop)
    {
        case PROP_ELDER_TREE: case PROP_PINE: case PROP_BIRCH: case PROP_MANGROVE:
        case PROP_TREE: case PROP_PLANT: case PROP_CROP: return UI_SMOKE_DARK;
        case PROP_BIG_MUSHROOM: return UI_RED;
        case PROP_BOULDER: case PROP_CRAG: case PROP_ROCK_ARCH:
        case PROP_DEAD_TREE: case PROP_ROCK: case PROP_SPIRE: case PROP_RIBS: case PROP_GRAVE: return SLATE;
        case PROP_WALL: case PROP_TOWER: case PROP_COLUMN: case PROP_MINE: return NIGHT;
        case PROP_ARCH: case PROP_AQUEDUCT: return MUTE;
        case PROP_HOUSE: case PROP_TALL_HOUSE: case PROP_WINDMILL: return UI_LIFE_DARK;
        case PROP_BARREL_HOUSE: case PROP_BOOT_HOUSE: return UI_RAMP(RAMP_LEATHER,1);
        case PROP_HALL: case PROP_BOAT: return UI_RAMP(RAMP_WOOD,0);
        case PROP_CATHEDRAL: case PROP_SOLID: case PROP_ALTAR: return PLUM;
        case PROP_FOUNTAIN: case PROP_WELL: case PROP_TUB: return BLUE;
        case PROP_STATUE: case PROP_PILLAR: case PROP_CAMPFIRE: case PROP_HEARTH: case PROP_CHANDELIER:
        case PROP_BEACON: case PROP_LAVAFALL: return UI_GOLD;
        case PROP_STALL: case PROP_TENT: case PROP_CURTAIN: case PROP_BED: return ROSE;
        case PROP_SHIP: case PROP_CRANE: case PROP_BAR: case PROP_BOOKS: case PROP_TABLE: case PROP_SHELF:
        case PROP_PEW: case PROP_PIANO: case PROP_CART: case PROP_FENCE: return UI_RAMP(RAMP_WOOD,1);
        case PROP_ROULETTE: case PROP_SLOTS: return UI_RED;
        case PROP_ANVIL: case PROP_TELESCOPE: return PAPER;
        case PROP_SMOKE_GATE: return MINT;
        case PROP_EMBER_GATE: return UI_RED;
        case PROP_CRYSTAL: return MINT;
        case PROP_BUTT: return PAPER;
        case PROP_DRIFT: return UI_SMOKE;
        case PROP_RUG: return UI_LIFE_DARK;
        case PROP_PALM: case PROP_CACTUS: case PROP_KELP: case PROP_TRAP_FLOWER: return UI_SMOKE_DARK;
        case PROP_GOLD_TREE: case PROP_GIANT_TREE: case PROP_PYRAMID: return UI_GOLD;
        case PROP_CAVE_WALL: return NIGHT;
        case PROP_STALAGMITE: case PROP_MENHIR: case PROP_CAVE_MOUTH: return SLATE;
        case PROP_GLOW_SHROOM: return MINT;
        case PROP_TEMPLE: case PROP_PALACE: return PLUM;
        case PROP_MUD_HOUSE: return UI_LIFE_DARK;
        case PROP_COLOSSUS: return PAPER;
        case PROP_CORAL: return ROSE;
        default: return -1;
    }
}

int minimap_ground_color(GroundId ground)
{
    return UI_GROUND+2*(ground==GROUND_BRIDGE?GROUND_PATH:ground);
}

static int map_mark(PropId prop, GroundId ground)
{
    switch (prop)
    {
        case PROP_PINE: case PROP_BIRCH: case PROP_ELDER_TREE: case PROP_MANGROVE:
        case PROP_TREE:         return ground == GROUND_SNOW ? 1 : 0;
        case PROP_GOLD_TREE: case PROP_PALM: case PROP_GIANT_TREE: case PROP_KELP: return 0;
        case PROP_GLOW_SHROOM: case PROP_CORAL: return 2;
        case PROP_CACTUS: case PROP_STALAGMITE: case PROP_MENHIR: case PROP_COLOSSUS: return 3;
        case PROP_MUD_HOUSE: case PROP_TEMPLE: case PROP_PALACE: case PROP_PYRAMID: return 4;
        case PROP_CAVE_MOUTH: return 7;
        case PROP_BIG_MUSHROOM: return 2;
        case PROP_ROCK: case PROP_BOULDER: case PROP_CRAG: case PROP_ROCK_ARCH: return 3;
        case PROP_HOUSE: case PROP_TALL_HOUSE: case PROP_BARREL_HOUSE: case PROP_BOOT_HOUSE:
        case PROP_HALL: case PROP_BOAT: case PROP_TOWER: case PROP_CATHEDRAL: case PROP_WINDMILL:
            return 4;
        case PROP_TENT: case PROP_STALL: return 5;
        case PROP_CAMPFIRE: case PROP_PILLAR: case PROP_VENT: case PROP_LAVAFALL: return 6;
        case PROP_MINE: case PROP_SMOKE_GATE: case PROP_EMBER_GATE: return 7;
        case PROP_WALL: case PROP_GRAVE: case PROP_CRYSTAL: case PROP_SPIRE: case PROP_DEAD_TREE:
        case PROP_RIBS: case PROP_BUTT: return 3;
        default:                return -1;
    }
}

static bool outside(const Area *area, int x, int z)
{
    return (unsigned)(x - area->x) >= (unsigned)area->w || (unsigned)(z - area->z) >= (unsigned)area->h;
}

static void draw_ground(void)
{
    // A mezők színe egyszer kell, nem képpontonként.
    static uint8_t cells[CELLS][CELLS];
    int left = (base_x - BASE_R) >> 2, top = (base_z - BASE_R) >> 2;
    Area area = area_at(base_x >> 2, base_z >> 2);
    for (int j = 0; j < CELLS; j++)
        for (int i = 0; i < CELLS; i++)
        {
            int x = left + i, z = top + j;
            cells[j][i] = outside(&area, x, z) || world_prop(x, z) == PROP_CAVE_WALL
                              ? NIGHT : minimap_ground_color(world_ground(x, z));
        }
    // Házak és bútorok alaprajza. A nagyok a széléről is belógnak.
    enum { WIDE = 9 }; // A Lánghajlék fele
    for (int j = -WIDE; j < CELLS + WIDE && base_built; j++)
        for (int i = -WIDE; i < CELLS + WIDE; i++)
        {
            if (outside(&area, left + i, top + j))
                continue;
            PropId prop = world_prop(left + i, top + j);
            int color = minimap_prop_color(prop), half = world_prop_reach(prop, top + j);
            for (int b = j - half; b <= j + half && color >= 0; b++)
                for (int a = i - half; a <= i + half; a++)
                    if (a >= 0 && a < CELLS && b >= 0 && b < CELLS && !outside(&area, left + a, top + b))
                        cells[b][a] = color;
        }
    for (int v = 0; v < BASE; v++)
    {
        int z = base_z - BASE_R + v;
        const uint8_t *from = cells[(z >> 2) - top];
        for (int u = 0; u < BASE; u++)
        {
            int x = base_x - BASE_R + u, color = from[(x >> 2) - left];
            // Ritkás pöttyök, hogy ne legyen egyszínű.
            bool spot = ((x * 7 + z * 13) & 15) < 3 && ((x ^ z) & 3) == 1;
            base[v][u] = spot && color >= UI_GROUND && color < UI_WHITE ? color + 1 : color;
        }
    }
}

static void draw_marks(void)
{
    int reach = BASE_R / CELL_PIXELS;
    Area area = area_at(base_x >> 2, base_z >> 2);
    for (int cz = (base_z >> 2) - reach; cz <= (base_z >> 2) + reach; cz++)
        for (int cx = (base_x >> 2) - reach; cx <= (base_x >> 2) + reach; cx++)
        {
            int mark = outside(&area, cx, cz) ? -1 : map_mark(world_prop(cx, cz), world_ground(cx, cz));
            if (mark < 0)
                continue;
            int left = cx * CELL_PIXELS - 2 - base_x + BASE_R, top = cz * CELL_PIXELS - 3 - base_z + BASE_R;
            for (int v = 0; v < 8; v++)
                for (int u = 0; u < 8; u++)
                {
                    int color = ui_sheet(mark * 8 + u, SHEET_MARKS + v);
                    if (color && (unsigned)(left + u) < BASE && (unsigned)(top + v) < BASE)
                        base[top + v][left + u] = color;
                }
        }
}

bool minimap_look(int32_t x, int32_t z, int16_t heading, bool built)
{
    int px = x >> 10, pz = z >> 10;
    yaw = heading; // A kamera magától is lágyan fordul
    me_x = x;
    me_z = z;
    int dx = px - base_x, dz = pz - base_z;
    if (!known || built != base_built || dx > SLACK || dx < -SLACK || dz > SLACK || dz < -SLACK)
    {
        base_x = px;
        base_z = pz;
        base_built = built;
        state = BASE_EMPTY;
        known = true;
    }
    return state != BASE_DONE;
}

bool minimap_step(void)
{
    if (state == BASE_DONE)
        return false;
    if (state == BASE_EMPTY)
        draw_ground();
    else
        draw_marks();
    state = state == BASE_EMPTY && !base_built ? BASE_GROUND : BASE_DONE;
    return true;
}

void minimap_show(void)
{
    // A képernyő jobbra és lefelé egy-egy képpontja mennyit lép az alapon (20.12).
    int32_t s = sinLerp(yaw), c = cosLerp(yaw);
    int32_t middle_u = (me_x - base_x * PIXEL) * 4 + BASE_R * FX_ONE + FX_ONE / 2;
    int32_t middle_v = (me_z - base_z * PIXEL) * 4 + BASE_R * FX_ONE + FX_ONE / 2;
    for (int dy = -MAP_RADIUS, half = 0; dy <= MAP_RADIUS; dy++)
    {
        while (half < MAP_RADIUS && on_map(half + 1, dy))
            half++;
        while (!on_map(half, dy))
            half--;
        int32_t u = middle_u + half * c - dy * s, v = middle_v - half * s - dy * c;
        uint8_t *to = ui_row(MAP_Y + dy) + MAP_X - half, *end = to + half * 2 + 1;
        for (; to < end; to++, u -= c, v += s)
            *to = base[v >> 12][u >> 12];
    }
}

int16_t minimap_yaw(void) { return yaw; }

void minimap_point(int32_t x, int32_t z, int *dx, int *dy)
{
    int32_t s = sinLerp(yaw), c = cosLerp(yaw), a = (x - me_x) >> 6, b = (z - me_z) >> 6;
    *dx = (b * s - a * c) >> 16;
    *dy = -(a * s + b * c) >> 16;
}

void minimap_world(int dx, int dy, int32_t *x, int32_t *z)
{
    int32_t s = sinLerp(yaw), c = cosLerp(yaw);
    *x = me_x - ((dx * c + dy * s) >> 2);
    *z = me_z + ((dx * s - dy * c) >> 2);
}
