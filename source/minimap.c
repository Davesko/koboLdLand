#include "minimap.h"

#include "delve_plan.h"

#include <nds.h>
#include <string.h>

#include "fx.h"
#include "menu_style.h"
#include "ui.h"

#define SLACK 6                       // Ennyi képpontot mozoghat a játékos új alap nélkül
#define LEAD 10
#define BASE_R (MAP_RADIUS + 25)      // Amíg az új alap készül, a régin marad hely továbbmenni
#define BASE (BASE_R * 2 + 4)         // Néggyel osztható, hogy szavanként mehessen ki
#define CELLS (BASE / CELL_PIXELS + 3)
#define SHEET 256                     // A réteg oldala. Körbeér: minden képpontnak állandó helye van rajta

// Az alap itt készül el apránként, aztán a rétegre kerül. Ami közös a régivel, az ott
// ugyanaz és ugyanott van, ezért kiküldés közben sem látszik váltás.
static uint8_t base[BASE][BASE] ALIGN(32);
static int base_x, base_z;            // A közepe, világképpontban
static bool base_built;
static struct { int x, z; bool built; } shown; // Ami már a rétegen van
static enum { STEP_CELLS, STEP_PLANS, STEP_PAINT, STEP_MARKS, STEP_SEND, STEP_DONE } state = STEP_DONE;
static int row;                       // A mostani lépésben itt tart
static uint8_t cells[CELLS][CELLS];   // A mezők színe egyszer kell, nem képpontonként
static int32_t me_x, me_z, turn_s, turn_c;
static int16_t yaw;
static bool known, wanted, visible;
static int layer = -1;
static uint8_t *sheet;

void minimap_init(void)
{
    layer = bgInitHiddenSub(2, BgType_Bmp8, BgSize_B8_256x256, 4, 0); // A felület 64 KB-ja után
    bgSetPriority(layer, 2);
    bgWrapOn(layer);
    sheet = (uint8_t *)bgGetGfxPtr(layer);
}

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

// Az alap egy része. Igaz, ha a lépés minden sora kész.
static bool make_cells(void)
{
    int left = (base_x - BASE_R) >> 2, top = (base_z - BASE_R) >> 2;
    Area area = area_at(base_x >> 2, base_z >> 2);
    for (int end = row + 12; row < end && row < CELLS; row++)
        for (int i = 0; i < CELLS; i++)
        {
            int x = left + i, z = top + row;
            cells[row][i] = outside(&area, x, z) || world_prop(x, z) == PROP_CAVE_WALL || delve_dark(x, z)
                                ? NIGHT : minimap_ground_color(world_ground(x, z));
        }
    return row == CELLS;
}

// Házak és bútorok alaprajza. A nagyok a széléről is belógnak.
static bool make_plans(void)
{
    enum { WIDE = 9 }; // A Lánghajlék fele
    int left = (base_x - BASE_R) >> 2, top = (base_z - BASE_R) >> 2;
    Area area = area_at(base_x >> 2, base_z >> 2);
    for (int end = row + 10; row < end && row < CELLS + 2 * WIDE; row++)
        for (int j = row - WIDE, i = -WIDE; i < CELLS + WIDE; i++)
        {
            if (outside(&area, left + i, top + j) || delve_dark(left + i, top + j))
                continue;
            PropId prop = world_prop(left + i, top + j);
            int color = prop ? minimap_prop_color(prop) : -1;
            if (color < 0)
                continue;
            int half = world_prop_reach(prop, top + j);
            for (int b = j - half; b <= j + half; b++)
                for (int a = i - half; a <= i + half; a++)
                    if (a >= 0 && a < CELLS && b >= 0 && b < CELLS && !outside(&area, left + a, top + b))
                        cells[b][a] = color;
        }
    return row == CELLS + 2 * WIDE;
}

static bool paint(void)
{
    int left = (base_x - BASE_R) >> 2, top = (base_z - BASE_R) >> 2;
    for (int end = row + 32; row < end && row < BASE; row++)
    {
        int z = base_z - BASE_R + row;
        const uint8_t *from = cells[(z >> 2) - top];
        for (int u = 0; u < BASE; u++)
        {
            int x = base_x - BASE_R + u, color = from[(x >> 2) - left];
            // Ritkás pöttyök, hogy ne legyen egyszínű.
            bool spot = ((x * 7 + z * 13) & 15) < 3 && ((x ^ z) & 3) == 1;
            base[row][u] = spot && color >= UI_GROUND && color < UI_WHITE ? color + 1 : color;
        }
    }
    return row == BASE;
}

static bool draw_marks(void)
{
    int reach = BASE_R / CELL_PIXELS;
    Area area = area_at(base_x >> 2, base_z >> 2);
    for (int end = row + 9; row < end && row <= 2 * reach; row++)
        for (int cz = (base_z >> 2) - reach + row, cx = (base_x >> 2) - reach; cx <= (base_x >> 2) + reach; cx++)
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
    return row > 2 * reach;
}

// Az alap következő sorai a rétegre. Ami a szélén túllógna, a másik oldalon folytatódik.
static bool send(void)
{
    int left = (base_x - BASE_R) & (SHEET - 1), first = SHEET - left < BASE ? SHEET - left : BASE;
    int end = row + 40 < BASE ? row + 40 : BASE;
    DC_FlushRange(base[row], (end - row) * BASE);
    for (; row < end; row++)
    {
        uint8_t *to = sheet + ((base_z - BASE_R + row) & (SHEET - 1)) * SHEET;
        dmaCopy(base[row], to + left, first);
        if (first < BASE)
            dmaCopy(base[row] + first, to, BASE - first);
    }
    return row == BASE;
}

static bool old; // Változott, ami rajta van

bool minimap_look(int32_t x, int32_t z, int16_t heading, bool built)
{
    int px = x >> 10, pz = z >> 10;
    bool moving = x != me_x || z != me_z;
    yaw = heading; // A kamera magától is lágyan fordul
    turn_s = sinLerp(yaw);
    turn_c = cosLerp(yaw);
    me_x = x;
    me_z = z;
    // Ugrás után a régi alap már nem ér el idáig: azonnal kell az új.
    int dx = px - shown.x, dz = pz - shown.z, slack = BASE_R - MAP_RADIUS - 2;
    bool lost = !known || dx > slack || dx < -slack || dz > slack || dz < -slack;
    bool off = old || built != shown.built || dx > SLACK || dx < -SLACK || dz > SLACK || dz < -SLACK;
    if (lost || (off && state == STEP_DONE))
    {
        // Menet közben előre készül: mire kész, a játékos már ott jár. Állva nem kell.
        int lead = lost || !moving ? 0 : LEAD;
        base_x = (px + fx_clamp(dx, -lead, lead)) & ~3; // A réteg írása miatt néggyel osztható
        base_z = pz + fx_clamp(dz, -lead, lead);
        base_built = built;
        state = STEP_CELLS;
        old = false;
        row = 0;
        known = true;
    }
    if (lost)
        while (minimap_step()) {}
    return state != STEP_DONE;
}

bool minimap_step(void)
{
    if (state == STEP_DONE)
        return false;
    bool ready = state == STEP_CELLS ? make_cells() : state == STEP_PLANS ? make_plans() : state == STEP_PAINT ? paint()
                 : state == STEP_MARKS ? draw_marks() : send();
    if (!ready)
        return true;
    row = 0;
    state = state == STEP_CELLS ? base_built ? STEP_PLANS : STEP_PAINT
            : state == STEP_PLANS ? STEP_PAINT : state == STEP_PAINT && !base_built ? STEP_MARKS
            : state == STEP_SEND ? STEP_DONE : STEP_SEND;
    if (state == STEP_DONE)
    {
        shown.x = base_x;
        shown.z = base_z;
        shown.built = base_built;
    }
    return true;
}

void minimap_forget(void) { old = true; }
void minimap_show(void) { wanted = true; }

void minimap_commit(void)
{
    if (wanted)
    {
        // Jobbra és lefelé egy-egy képpont mennyit lép a rétegen, 1/256 képpontban.
        int s = turn_s >> 4, c = turn_c >> 4;
        int u = (me_x >> 2 & (SHEET * 256 - 1)) + 128, v = (me_z >> 2 & (SHEET * 256 - 1)) + 128;
        bgSetAffineMatrixScroll(layer, -c, -s, s, -c, u + MAP_X * c + MAP_Y * s, v - MAP_X * s + MAP_Y * c);
    }
    if (wanted != visible)
    {
        if (wanted) bgShow(layer);
        else bgHide(layer);
    }
    visible = wanted;
    wanted = false;
}

int16_t minimap_yaw(void) { return yaw; }

void minimap_point(int32_t x, int32_t z, int *dx, int *dy)
{
    int32_t s = turn_s, c = turn_c, a = (x - me_x) >> 6, b = (z - me_z) >> 6;
    *dx = (b * s - a * c) >> 16;
    *dy = -(a * s + b * c) >> 16;
}

void minimap_world(int dx, int dy, int32_t *x, int32_t *z)
{
    int32_t s = turn_s, c = turn_c;
    *x = me_x - ((dx * c + dy * s) >> 2);
    *z = me_z + ((dx * s - dy * c) >> 2);
}
