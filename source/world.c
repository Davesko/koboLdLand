#include "world.h"

#include <stdlib.h>
#include <string.h>

#include "bridges.h"
#include "delve_plan.h"
#include "fx.h"
#include "land.h"
#include "look.h"
#include "load.h"
#include "plan.h"
#include "regions.h"

#define LOAD_RANGE 6  // Ennyi darabnyira lát el a kamera

// A betöltött darabok gyűrűje: egy darab helye a koordinátáiból adódik.
// Amelyik mellett a játékos nemrég járt, az megmarad: visszafordulva nem kell újra.
static Chunk *cache;
static int done_x = -1, done_z = -1; // E körül minden megvan, nem kell újra végigjárni
static int cache_size; // Kettő hatványa. A betöltött terület elfér benne.

static bool dry(GroundId ground)
{
    return ground != GROUND_WATER && ground != GROUND_BRIDGE && ground != GROUND_LAVA;
}

static LandCell cell_at(int x, int z)
{
    const Chunk *chunk = world_chunk(x >> 3, z >> 3);
    if (chunk)
        return (LandCell){ chunk->ground[z & 7][x & 7], chunk->prop[z & 7][x & 7] };
    if (z < OUTDOOR_DEPTH)
        return land_cell(x, z);
    if (in_hall(z))
        return delve_cell(x, z);
    int inner = z - OUTDOOR_DEPTH + PLAN_DEPTH;
    if ((unsigned)x >= PLAN_WIDTH || inner >= PLAN_END)
        return (LandCell){ GROUND_WATER, PROP_NONE };
    return (LandCell){ plan_ground(x, inner), plan_prop_of(plan_letter(x, inner)) };
}

GroundId world_ground(int x, int z)
{
    const Chunk *chunk = world_chunk(x >> 3, z >> 3);
    if (chunk)
        return chunk->ground[z & 7][x & 7];
    return z < OUTDOOR_DEPTH ? land_ground(x, z) : cell_at(x, z).ground;
}

PropId world_prop(int x, int z) { return cell_at(x, z).prop; }

void world_both(int x, int z, GroundId *ground, PropId *prop)
{
    LandCell cell = cell_at(x, z);
    *ground = cell.ground;
    *prop = cell.prop;
}

const char *world_place_name(int x, int z)
{
    int px, pz;
    if (delve_hall(x, z) >= 0)
        return gates[HALL_GATE + 2 * delve_hall(x, z)].label;
    if (z < OUTDOOR_DEPTH)
        land_to_layout(x, z, &px, &pz);
    else
        land_to_plan(x, z, &px, &pz);
    const Settlement *town = z < OUTDOOR_DEPTH ? settlement_at(x, z) : NULL;
    // A nagyváros negyedeinek saját neve van, a települések körül a vadoné.
    return town && town->w < 100 ? town->name : plan_name(px, pz);
}

static int32_t bed(int32_t x,int32_t z); // A talaj, a híd alatt is

// Hegyi ugrópont és lebegő udvarok. Alattuk a felszín is járható.
SkyIsle sky_isles[SKY_COUNT]={{98,20,9},{106,24,12},{218,18,11},{87,14,12}}; // Induláskor kerülnek a világ mezőire

int32_t world_floor(int32_t x,int32_t z,int32_t feet)
{
    int32_t ground=world_height(x,z);
    // A magas híd alatt át lehet úszni.
    if(world_ground(x>>12,z>>12)==GROUND_BRIDGE && feet<ground-FX(1)) return bed(x,z);
    for(int i=0;i<SKY_COUNT;i++)
    {
        SkyIsle p=sky_isles[i];
        int32_t deck=p.y*FX_ONE;
        if(feet>=deck && ground<deck && abs(x-p.x*FX_ONE)<=FX(3) && abs(z-p.z*FX_ONE)<=FX(3))
            return deck;
    }
    return ground;
}

#define EDGE (CHUNK_CELLS + 1) // Az árnyékhoz egy sarokkal több kell

// Egy darab kiszámolása a DS-en több ezredmásodperc: menet közben részletekben
// készül, soronként, és csak a kész darab kerül a gyűrűbe.
static struct
{
    int cx, cz, row; // row < 0: nincs munka
    LandCell cells[EDGE + 2][EDGE + 2];
    int32_t high[EDGE / 2 + 2][EDGE / 2 + 2];
} job = { .row = -1 };
#define JOB_ROWS (EDGE + 2 + EDGE / 2 + 2)

static void job_row(void)
{
    int x0 = job.cx * CHUNK_CELLS, z0 = job.cz * CHUNK_CELLS, z = job.row++;
    if (z < EDGE + 2)
    {
        for (int x = 0; x < EDGE + 2; x++)
            job.cells[z][x] = x0 + x - 1 < 0 || z0 + z - 1 < 0 ? (LandCell){ GROUND_WATER, PROP_NONE } : cell_at(x0 + x - 1, z0 + z - 1);
        return;
    }
    z -= EDGE + 2;
    for (int x = 0; x < EDGE / 2 + 2; x++)
        job.high[z][x] = indoor(z0) ? 0 : land_height(x0 + x * 2, z0 + z * 2);
}

static void chunk_finish(Chunk *chunk)
{
    int cx = job.cx, cz = job.cz, x0 = cx * CHUNK_CELLS, z0 = cz * CHUNK_CELLS;
    LandCell (*cells)[EDGE + 2] = job.cells;
    int32_t (*high)[EDGE / 2 + 2] = job.high;
    bool wet[EDGE + 2][EDGE + 2];
    int32_t out[EDGE + 1][EDGE + 1];
    int water = 0, bare = 0, middle_x, middle_z;
    const Area room = area_at(x0, z0);

    job.row = -1;
    chunk->loaded = false; // A régi tartalma közben ne válaszoljon
    for (int z = 0; z <= EDGE + 1; z++)
        for (int x = 0; x <= EDGE + 1; x++)
            // A szobák falán túl a rajzban víz áll: az nem folyhat be a fal tövébe.
            // A híd alatt ott van víz, ahol a hídfő partja már véget ért.
            wet[z][x] = (cells[z][x].ground == GROUND_WATER || (cells[z][x].ground == GROUND_BRIDGE && land_wet(x0 + x - 1, z0 + z - 1)))
                        && (!indoor(z0) || ((unsigned)(x0 + x - 1 - room.x) < (unsigned)room.w && (unsigned)(z0 + z - 1 - room.z) < (unsigned)room.h));
    chunk->cx = cx;
    chunk->cz = cz;
    middle_x = x0 + 4;
    middle_z = z0 + 4;
    chunk->mood = mood(middle_x, middle_z);
    #define WALL(a, b) (cells[z + 1 + (b)][x + 1 + (a)].prop == PROP_CAVE_WALL)
    for (int z = 0; z < CHUNK_CELLS; z++)
        for (int x = 0; x < CHUNK_CELLS; x++)
        {
            chunk->ground[z][x] = cells[z + 1][x + 1].ground;
            chunk->prop[z][x] = cells[z + 1][x + 1].prop;
            chunk->bare[z][x] = WALL(0, 0) ? (!WALL(0, -1)) | (!WALL(1, 0)) << 1 | (!WALL(0, 1)) << 2 | (!WALL(-1, 0)) << 3 : 0;
            bare |= chunk->bare[z][x];
            water += wet[z + 1][x + 1];
        }
    chunk->rocky = bare;
    chunk->water = water == 0 ? 0 : water == CHUNK_CELLS * CHUNK_CELLS ? 2 : 1;
    // Vízfelszín a parti mezők fölé is jut, ahol a lejtő metszi: ettől kerek a part.
    for (int z = 0; z < CHUNK_CELLS; z++)
    {
        chunk->wet[z] = 0;
        for (int x = 0; x < CHUNK_CELLS; x++)
        {
            int near = 0;
            for (int k = 0; k < 9; k++)
                near += wet[z + k / 3][x + k % 3];
            chunk->wet[z] |= (near != 0) << x;
        }
    }
    if (!chunk->water)
        for (int z = 0; z < CHUNK_CELLS; z++)
            chunk->water |= chunk->wet[z] != 0;
    // Ahol két szomszéd oldalon ugyanaz a másik talaj, ott átlósan vágja le a sarkot.
    for (int z = 0; z < CHUNK_CELLS; z++)
        for (int x = 0; x < CHUNK_CELLS; x++)
        {
            int own = chunk->ground[z][x];
            chunk->cut[z][x] = 0;
            if (!dry(own) || indoor(z0))
                continue;
            const int side[4] = { cells[z][x + 1].ground, cells[z + 1][x + 2].ground, cells[z + 2][x + 1].ground,
                                  cells[z + 1][x].ground };
            for (int k = 0; k < 4; k++)
                if (side[k] == side[(k + 1) & 3] && side[k] != own && dry(side[k])
                    && side[(k + 2) & 3] == own && side[(k + 3) & 3] == own)
                    chunk->cut[z][x] = 1 + k + side[k] * 4;
        }
    // Csak minden második sarok szabad, köztük egyenes a lejtő. Így a távoli, két
    // mező széles lapok széle hézag nélkül illik a közeliekhez.
    for (int z = 0; z <= EDGE; z++)
        for (int x = 0; x <= EDGE; x++)
        {
            int around = wet[z][x] + wet[z][x + 1] + wet[z + 1][x] + wet[z + 1][x + 1];
            int a = x / 2, b = z / 2, c = (x + 1) / 2, d = (z + 1) / 2;
            // Az út a parton és a hídfőnél is a maga magasságán fut, nem lejt a víz alá.
            bool paved = cells[z][x].ground == GROUND_PATH || cells[z][x + 1].ground == GROUND_PATH
                         || cells[z + 1][x].ground == GROUND_PATH || cells[z + 1][x + 1].ground == GROUND_PATH;
            out[z][x] = around == 4 ? FX(-1.2) : around && !paved ? FX(-0.45)
                        : (high[b][a] + high[b][c] + high[d][a] + high[d][c]) / 4;
        }
    chunk->base = out[0][0];
    for (int z = 0; z <= CHUNK_CELLS; z++)
        for (int x = 0; x <= CHUNK_CELLS; x++)
        {
            chunk->height[z][x] = out[z][x];
            if (out[z][x] < chunk->base)
                chunk->base = out[z][x];
            // Északnyugatról süt a nap: a felé forduló lejtő világosabb.
            int32_t slope = out[z + 1][x + 1] - out[z][x];
            chunk->shade[z][x] = fx_clamp(25 + slope / 300 + (int)(plan_hash(x0 + x, z0 + z) % 4),
                                          12, 31);
        }
    chunk->tall = false;
    for (int i = 0; i < (CHUNK_CELLS + 1) * (CHUNK_CELLS + 1); i++)
        chunk->tall |= chunk->height[i / (CHUNK_CELLS + 1)][i % (CHUNK_CELLS + 1)] - chunk->base >= FX(15.9);
    chunk->loaded = true;
}

static Chunk *cache_slot(int cx, int cz)
{
    return &cache[(cz & (cache_size - 1)) * cache_size + (cx & (cache_size - 1))];
}

const Chunk *world_chunk(int cx, int cz)
{
    const Chunk *chunk = cache_slot(cx, cz);
    return chunk->loaded && chunk->cx == cx && chunk->cz == cz ? chunk : NULL;
}

void world_init(void)
{
    static bool moved;
    // A nagyobb gyűrű egy megabájt: ha nem jut rá, a kisebb is elég.
    for (cache_size = cache ? cache_size : 32; !cache; cache_size /= 2)
        if ((cache = malloc(cache_size * cache_size * sizeof(Chunk))))
            break;
        else if (cache_size == 16)
            abort();
    done_x = -1;
    memset(cache, 0, cache_size * cache_size * sizeof(Chunk));
    bridges_init();
    regions_init();
    for (int i = 0; i < SKY_COUNT && !moved; i++)
    {
        // A hegyek fölé emeli: a környék legmagasabb pontjánál is feljebb lebeg.
        SkyIsle *p = &sky_isles[i];
        LAND_FIX(*p);
        int32_t top = land_height(p->x, p->z);
        p->y += top >> 12;
        for (int k = 0; k < 25; k++)
        {
            int32_t h = land_height(p->x + (k % 5 - 2) * 2, p->z + (k / 5 - 2) * 2);
            top = h > top ? h : top;
        }
        if (p->y < (top >> 12) + 3)
            p->y = (top >> 12) + 3;
    }
    moved = true;
}

void world_start(int32_t *x, int32_t *z) { world_home(BREED_EARED, x, z); }

void world_home(int breed, int32_t *x, int32_t *z)
{
    // Szarvasliget kereszteződése, Dérfalva főutcája, Alsókorty főtere a Lángoszloppal szemben.
    static const uint8_t at[][2] = { [BREED_HORNED] = { 106, 177 }, [BREED_SHAGGY] = { 251, 118 }, [BREED_EARED] = { 68, 48 } };
    int cell_x, cell_z;
    if ((unsigned)breed >= BREED_COUNT)
        breed = BREED_EARED;
    land_from_plan(at[breed][0], at[breed][1], &cell_x, &cell_z);
    *x = cell_x * FX_ONE;
    *z = cell_z * FX_ONE;
}

int world_width(void)
{
    return REGION_WIDTH;
}

int world_depth(void)
{
    return WORLD_END;
}

// Egy sor ára a kioltás méréséhez képest változik (tenger, hegy), ezért menet közben
// nem sort, hanem időt oszt be: amennyi a képkockából marad.
static bool time_left(int started, int rows)
{
    if (rows < 2)
        return true; // Enélkül teli képkockáknál sosem érne a végére
    return rows < 24 && load_since(started) < 34 - load_ease() * 3 / 4;
}

static int32_t way_x, way_z; // Merre halad a játékos: az utóbbi képkockák lépései, simítva
static void follow(int32_t x, int32_t z)
{
    static int32_t last_x, last_z;
    int32_t step_x = x - last_x, step_z = z - last_z;
    bool jumped = fx_beyond(step_x, step_z, FX(2));
    way_x = jumped ? 0 : way_x + (step_x * 8 - way_x) / 8;
    way_z = jumped ? 0 : way_z + (step_z * 8 - way_z) / 8;
    last_x = x;
    last_z = z;
}

// Menet közben képkockánként néhány sor készül el, időre. Előbb az, amelyik felé a
// játékos halad: repülve a táj széle különben a szeme előtt bukkanna fel.
static int stream_ahead(int32_t x, int32_t z, int reach, int started)
{
    int cx = x >> 15, cz = z >> 15, missing, rows = 0;
    do
    {
        int best = 1 << 30, best_x = 0, best_z = 0;
        missing = 0;
        for (int dz = -reach; dz <= reach; dz++)
            for (int dx = -reach; dx <= reach; dx++)
            {
                if (world_chunk(cx + dx, cz + dz))
                    continue;
                missing++;
                int range = abs(dx) > abs(dz) ? abs(dx) : abs(dz);
                int score = range * 4096 - (dx * way_x + dz * way_z) / 4;
                if (range < 2)
                    score = -(1 << 20) + range; // A lába alatt mindenképp kell
                else if (job.row > 0 && job.cx == cx + dx && job.cz == cz + dz)
                    score = -100000; // A megkezdettet csak közeli hiány miatt hagyja félbe
                if (score < best)
                {
                    best = score;
                    best_x = cx + dx;
                    best_z = cz + dz;
                }
            }
        if (!missing)
            break;
        if (job.row < 0 || job.cx != best_x || job.cz != best_z)
        {
            job.cx = best_x;
            job.cz = best_z;
            job.row = 0;
        }
        bool now = best < -200000;
        for (; job.row < JOB_ROWS && (now || time_left(started, rows)); rows++)
            job_row();
        if (job.row < JOB_ROWS)
            break;
        chunk_finish(cache_slot(best_x, best_z));
        missing--;
    } while (missing && time_left(started, rows));
    done_x = missing ? -1 : cx;
    done_z = missing ? -1 : cz;
    return missing;
}

int world_stream(int32_t x, int32_t z, int budget)
{
    follow(x, z);
    if (budget == 1 && done_x == (x >> 15) && done_z == (z >> 15))
        return 0;
    int started = load_line();
    int cx = (x >> 12) >> 3, cz = (z >> 12) >> 3;
    int missing = 0, reach = in_hall(z >> 12) ? 4 : indoor(z >> 12) ? 2 : LOAD_RANGE; // Szobából nem látni tovább
    if (budget == 1)
        return stream_ahead(x, z, reach, started);

    for (int range = 0; range <= reach; range++)
    {
        for (int dz = -range; dz <= range; dz++)
        {
            for (int dx = -range; dx <= range; dx++)
            {
                if (dz > -range && dz < range && dx > -range && dx < range)
                    continue; // A belső gyűrűk már megvannak
                if (world_chunk(cx + dx, cz + dz))
                    continue;
                if (budget > 0)
                {
                    if (job.row < 0 || job.cx != cx + dx || job.cz != cz + dz)
                    {
                        job.cx = cx + dx;
                        job.cz = cz + dz;
                        job.row = 0;
                    }
                    while (job.row < JOB_ROWS)
                        job_row();
                    chunk_finish(cache_slot(cx + dx, cz + dz));
                    budget--;
                }
                else
                    missing++;
            }
        }
    }
    done_x = missing ? -1 : cx;
    done_z = missing ? -1 : cz;
    return missing;
}

int32_t world_height(int32_t x, int32_t z)
{
    return world_ground(x >> 12, z >> 12) == GROUND_BRIDGE ? bridges_deck(x, z, FX(0.12)) : bed(x, z);
}

static int32_t bed(int32_t x, int32_t z)
{
    int cell_x = x >> 12, cell_z = z >> 12;
    const Chunk *chunk = world_chunk(cell_x >> 3, cell_z >> 3);
    if (!chunk)
        return 0;

    int lx = cell_x & 7, lz = cell_z & 7;
    int32_t tx = x & 4095, tz = z & 4095;
    int32_t a = chunk->height[lz][lx], b = chunk->height[lz][lx + 1];
    int32_t c = chunk->height[lz + 1][lx], d = chunk->height[lz + 1][lx + 1];
    int32_t north = a + fx_mul(b - a, tx);
    int32_t south = c + fx_mul(d - c, tx);
    return north + fx_mul(south - north, tz);
}

int32_t world_rough(int32_t x, int32_t z)
{
    int cell_x = x >> 12, cell_z = z >> 12;
    if (world_chunk(cell_x >> 3, cell_z >> 3) || indoor(cell_z) || cell_x < 0 || cell_z < 0)
        return world_height(x, z);
    return land_height(cell_x, cell_z);
}

int32_t world_climb(int32_t x, int32_t z, int32_t dx, int32_t dz)
{
    // Fél mezőre előre néz: ennél rövidebb zökkenő nem akadály.
    int32_t reach = FX(0.5);
    return (world_height(x + fx_mul(dx, reach), z + fx_mul(dz, reach)) - world_height(x, z)) * 2;
}

int32_t world_downhill(int32_t x, int32_t z, int32_t *dx, int32_t *dz)
{
    int32_t reach = FX(0.5);
    int32_t a = world_height(x - reach, z) - world_height(x + reach, z);
    int32_t b = world_height(x, z - reach) - world_height(x, z + reach);
    int32_t slope = fx_length(a, b);
    *dx = slope ? a * FX_ONE / slope : 0;
    *dz = slope ? b * FX_ONE / slope : 0;
    return slope;
}

static const int16_t radii[PROP_COUNT] = {
    [PROP_ELDER_TREE] = FX(0.55), [PROP_PINE] = FX(0.35), [PROP_BIRCH] = FX(0.16), [PROP_MANGROVE] = FX(0.4),
    [PROP_BOULDER] = FX(0.62), [PROP_CRAG] = FX(0.5), [PROP_LOG] = FX(0.3), [PROP_STUMP] = FX(0.34),
    [PROP_WATERFALL] = FX(1.1), [PROP_SIGNPOST] = FX(0.12), [PROP_ROCK_ARCH] = FX(0.4),
    [PROP_TREE] = FX(0.3), [PROP_BIG_MUSHROOM] = FX(0.35), [PROP_ROCK] = FX(0.5),
    [PROP_HOUSE] = FX(1.4), [PROP_TENT] = FX(0.8), [PROP_CAMPFIRE] = FX(0.35),
    [PROP_DUMMY] = FX(0.3), [PROP_MINE] = FX(1.3), [PROP_BEACON] = FX(0.35),
    [PROP_TABLE] = FX(0.58), [PROP_SHELF] = FX(0.48), [PROP_HALL] = FX(2.1),
    [PROP_BOAT] = FX(1.4), [PROP_TOWER] = FX(0.75), [PROP_WALL] = FX(0.5),
    [PROP_LAMP] = FX(0.12), [PROP_STALL] = FX(0.6), [PROP_WELL] = FX(0.55),
    [PROP_PILLAR] = FX(0.75), [PROP_BOARD] = FX(0.4), [PROP_BARREL] = FX(0.3),
    [PROP_FENCE] = FX(0.4), [PROP_GRAVE] = FX(0.3), [PROP_CRYSTAL] = FX(0.35),
    [PROP_PRIVY] = FX(0.5), [PROP_PIANO] = FX(0.6),
    [PROP_SOLID] = FX(0.6), [PROP_CATHEDRAL] = FX(2.2), [PROP_STATUE] = FX(0.95),
    [PROP_FOUNTAIN] = FX(1.3), [PROP_TALL_HOUSE] = FX(1.4), [PROP_BARREL_HOUSE] = FX(1.3),
    [PROP_BOOT_HOUSE] = FX(1.3), [PROP_AQUEDUCT] = FX(0.4), [PROP_SHIP] = FX(1.7),
    [PROP_WINDMILL] = FX(0.9), [PROP_CRANE] = FX(0.6), [PROP_DEAD_TREE] = FX(0.25),
    [PROP_RIBS] = FX(0.3), [PROP_SPIRE] = FX(0.62), [PROP_VENT] = FX(0.6),
    [PROP_LAVAFALL] = FX(0.6), [PROP_BUTT] = FX(0.6), [PROP_SMOKE_GATE] = FX(0.4),
    [PROP_CAVE_WALL] = FX(0.5), [PROP_PALM] = FX(0.2), [PROP_CACTUS] = FX(0.35), [PROP_GOLD_TREE] = FX(0.25),
    [PROP_GIANT_TREE] = FX(1.9), [PROP_PYRAMID] = FX(1), [PROP_GLOW_SHROOM] = FX(0.4), [PROP_STALAGMITE] = FX(0.5),
    [PROP_CAVE_MOUTH] = FX(1), [PROP_TEMPLE] = FX(1), [PROP_PALACE] = FX(1), [PROP_MUD_HOUSE] = FX(1),
    [PROP_MENHIR] = FX(0.5), [PROP_COLOSSUS] = FX(1), [PROP_TRAP_FLOWER] = FX(0.3), [PROP_CHEST] = FX(0.45),
    [PROP_CORAL] = FX(0.25), [PROP_KELP] = FX(0.15),
    [PROP_EMBER_GATE] = FX(0.4), [PROP_BAR] = FX(0.5), [PROP_BOOKS] = FX(0.5),
    [PROP_HEARTH] = FX(0.7), [PROP_ALTAR] = FX(0.9), [PROP_PEW] = FX(0.4),
    [PROP_COLUMN] = FX(0.4), [PROP_ROULETTE] = FX(0.8), [PROP_SLOTS] = FX(0.45),
    [PROP_CURTAIN] = FX(0.4), [PROP_STOOL] = FX(0.25), [PROP_PLANT] = FX(0.4),
    [PROP_ANVIL] = FX(0.45), [PROP_TELESCOPE] = FX(1.0), [PROP_CART] = FX(0.55),
    [PROP_BED] = FX(0.6), [PROP_TUB] = FX(0.7),
    // Apró növények: csak a tövük akaszt meg. A virág, a kavics és a szőnyeg lapos, azon át lehet lépni.
    [PROP_MUSHROOM] = FX(0.2), [PROP_CROP] = FX(0.22), [PROP_EYE_FLOWER] = FX(0.24), [PROP_BUSH] = FX(0.42),
    [PROP_FERN] = FX(0.14), [PROP_REEDS] = FX(0.16), [PROP_THORNS] = FX(0.22), [PROP_ICICLES] = FX(0.3),
};

// Aminek egyenes fala van: fél szélesség és fél mélység, tizenhatod mezőben.
// A tall elemek a kamera elől is takarnak.
static const struct { uint8_t w, d; bool tall; } walls[PROP_COUNT] = {
    [PROP_HOUSE] = { 20, 18, true }, [PROP_HALL] = { 36, 32, true }, [PROP_BOAT] = { 24, 17, true },
    [PROP_TALL_HOUSE] = { 21, 20, true }, [PROP_BARREL_HOUSE] = { 21, 21, true },
    [PROP_BOOT_HOUSE] = { 20, 24, true }, [PROP_TOWER] = { 13, 13, true }, [PROP_WALL] = { 8, 8, true },
    [PROP_MINE] = { 26, 21, true }, [PROP_SOLID] = { 9, 9, true }, [PROP_WINDMILL] = { 14, 14, true },
    [PROP_GIANT_TREE] = { 30, 30, true }, [PROP_CAVE_WALL] = { 8, 8, true },
    [PROP_CAVE_MOUTH] = { 28, 15, true }, [PROP_TEMPLE] = { 37, 35, true },
    [PROP_MUD_HOUSE] = { 20, 19, true }, [PROP_COLOSSUS] = { 22, 30, true },
    [PROP_BAR] = { 8, 6, false }, [PROP_BOOKS] = { 8, 6, true }, [PROP_CURTAIN] = { 8, 4, true },
    [PROP_STALL] = { 10, 6, false }, [PROP_TENT] = { 13, 13, false },
    [PROP_TABLE] = { 11, 6, false }, [PROP_SHELF] = { 7, 4, false }, [PROP_BOARD] = { 10, 3, false },
    [PROP_FENCE] = { 8, 5, false }, [PROP_PIANO] = { 12, 7, false }, [PROP_SHIP] = { 49, 17, false },
    [PROP_SMOKE_GATE] = { 25, 10, false }, [PROP_EMBER_GATE] = { 25, 10, false },
    [PROP_HEARTH] = { 12, 8, false }, [PROP_ALTAR] = { 12, 10, false }, [PROP_PEW] = { 8, 4, false },
    [PROP_SLOTS] = { 8, 5, false }, [PROP_ANVIL] = { 9, 5, false }, [PROP_BED] = { 8, 13, false },
    [PROP_TUB] = { 13, 10, false }, [PROP_LAVAFALL] = { 13, 9, false },
};

// Kinti méret a rajzhoz képest, tizenhatodban: széltében és magasságban. Ami nincs
// itt, az épület vagy nagy tárgy, és kétszeres.
static const struct { uint8_t w, h; } sizes[PROP_COUNT] = {
    [PROP_TREE] = { 34, 38 }, [PROP_GOLD_TREE] = { 34, 38 }, [PROP_DEAD_TREE] = { 30, 36 }, [PROP_PALM] = { 30, 38 },
    [PROP_BIG_MUSHROOM] = { 32, 34 }, [PROP_GLOW_SHROOM] = { 26, 28 }, [PROP_CACTUS] = { 26, 32 },
    [PROP_MUSHROOM] = { 20, 20 }, [PROP_ROCK] = { 28, 28 }, [PROP_CAMPFIRE] = { 20, 20 }, [PROP_DUMMY] = { 18, 18 },
    [PROP_BEACON] = { 28, 32 }, [PROP_LAMP] = { 24, 30 }, [PROP_STALL] = { 28, 28 }, [PROP_WELL] = { 26, 28 },
    [PROP_BOARD] = { 24, 24 }, [PROP_BARREL] = { 20, 20 }, [PROP_CROP] = { 30, 22 }, [PROP_FENCE] = { 32, 22 },
    [PROP_GRAVE] = { 20, 22 }, [PROP_CRYSTAL] = { 28, 32 }, [PROP_PRIVY] = { 26, 26 }, [PROP_PIANO] = { 20, 20 },
    [PROP_TENT] = { 28, 28 }, [PROP_STATUE] = { 26, 30 }, [PROP_FOUNTAIN] = { 28, 28 }, [PROP_CATHEDRAL] = { 32, 32 },
    [PROP_EYE_FLOWER] = { 24, 28 }, [PROP_TRAP_FLOWER] = { 24, 28 }, [PROP_RIBS] = { 30, 34 }, [PROP_SPIRE] = { 28, 34 },
    [PROP_VENT] = { 26, 26 }, [PROP_CORAL] = { 26, 30 }, [PROP_KELP] = { 22, 32 }, [PROP_STALAGMITE] = { 28, 34 },
    [PROP_CART] = { 20, 20 }, [PROP_CHEST] = { 16, 16 }, [PROP_TELESCOPE] = { 20, 20 }, [PROP_CAVE_WALL] = { 16, 16 },
    [PROP_GIANT_TREE] = { 32, 34 }, [PROP_COLUMN] = { 28, 28 }, [PROP_ALTAR] = { 24, 24 },
    [PROP_BUSH] = { 20, 20 }, [PROP_FERN] = { 20, 20 }, [PROP_LOG] = { 22, 22 }, [PROP_STUMP] = { 22, 20 },
    [PROP_FLOWERS] = { 16, 16 }, [PROP_REEDS] = { 18, 22 }, [PROP_PEBBLES] = { 18, 18 }, [PROP_THORNS] = { 20, 20 },
    [PROP_ICICLES] = { 22, 24 },
    // Ezek már eleve kinti méretben vannak megrajzolva.
    [PROP_ELDER_TREE] = { 32, 32 }, [PROP_PINE] = { 32, 34 }, [PROP_BIRCH] = { 32, 34 }, [PROP_MANGROVE] = { 32, 32 },
    [PROP_BOULDER] = { 30, 30 }, [PROP_CRAG] = { 30, 34 }, [PROP_WATERFALL] = { 32, 32 }, [PROP_SIGNPOST] = { 26, 28 }, [PROP_ROCK_ARCH] = { 32, 32 },
};

int world_prop_width(PropId prop, int cell_z) { return indoor(cell_z) ? 16 : sizes[prop].w ? sizes[prop].w : 32; }
int world_prop_height(PropId prop, int cell_z) { return indoor(cell_z) ? 16 : sizes[prop].h ? sizes[prop].h : 32; }

int world_prop_reach(PropId prop, int cell_z)
{
    return ((world_prop_half(prop) * 2 + 1) * world_prop_width(prop, cell_z) / 16 - 1) / 2;
}

int32_t world_clear_view(int32_t x, int32_t z, int32_t dir_x, int32_t dir_z, int32_t length)
{
    int mid_x = (x + fx_mul(dir_x, length / 2)) >> 12, mid_z = (z + fx_mul(dir_z, length / 2)) >> 12;
    int32_t margin = FX(0.35);
    int far = indoor(mid_z) ? 4 : 6;
    for (int cz = mid_z - far; cz <= mid_z + far; cz++)
        for (int cx = mid_x - far; cx <= mid_x + far; cx++)
        {
            PropId prop = world_prop(cx, cz);
            if (!walls[prop].tall)
                continue;
            int size = world_prop_width(prop, cz);
            // A sugár és a kibővített téglalap metszete tengelyenként.
            int32_t from = 0, to = length;
            const int32_t start[2] = { cx * FX_ONE + FX_ONE / 2 - x, cz * FX_ONE + FX_ONE / 2 - z };
            const int32_t dir[2] = { dir_x, dir_z };
            const int32_t half[2] = { walls[prop].w * 16 * size + margin, walls[prop].d * 16 * size + margin };
            for (int i = 0; i < 2; i++)
            {
                if (dir[i] > -40 && dir[i] < 40)
                {
                    if (start[i] > half[i] || start[i] < -half[i])
                        to = -1;
                    continue;
                }
                int32_t a = (start[i] - half[i]) * FX_ONE / dir[i], b = (start[i] + half[i]) * FX_ONE / dir[i];
                if (a > b)
                {
                    int32_t swap = a;
                    a = b;
                    b = swap;
                }
                from = a > from ? a : from;
                to = b < to ? b : to;
            }
            if (from < to)
                length = from;
        }
    return length;
}

bool world_tall(PropId prop)
{
    return walls[prop].tall;
}

int world_prop_half(PropId prop)
{
    switch (prop)
    {
        case PROP_CATHEDRAL: return 4;
        case PROP_HALL: case PROP_TEMPLE: case PROP_GIANT_TREE: return 2;
        case PROP_PYRAMID: return 4;
        case PROP_PALACE: return 3;
        case PROP_CAVE_MOUTH: case PROP_MUD_HOUSE: case PROP_COLOSSUS: return 1;
        default: return radii[prop] >= FX(1.2) ? 1 : 0;
    }
}

void world_prop_solid(PropId prop, int cell_z, int32_t *half_x, int32_t *half_z)
{
    int size = world_prop_width(prop, cell_z);
    *half_x = !radii[prop] ? 0 : walls[prop].w ? walls[prop].w * 16 * size : radii[prop] * size / 16;
    *half_z = !radii[prop] ? 0 : walls[prop].w ? walls[prop].d * 16 * size : radii[prop] * size / 16;
}

bool world_blocks(PropId prop, int dx, int dz)
{
    if (!radii[prop])
        return false;
    // Amibe csak a széle lóg bele, abból a test kicsúszik.
    int32_t slip = FX(0.12);
    int32_t x = (dx < 0 ? -dx : dx) * FX_ONE, z = (dz < 0 ? -dz : dz) * FX_ONE;
    if (walls[prop].w)
        return x < walls[prop].w * 256 - slip && z < walls[prop].d * 256 - slip;
    return fx_length(x, z) < radii[prop] - slip;
}

void world_keep_in(int32_t *x, int32_t *z)
{
    // Se falon, se a másik világba nem lehet átsétálni.
    Area area = area_at(*x >> 12, *z >> 12);
    int32_t edge = indoor(*z >> 12) ? FX(0.65) : FX_ONE;
    *x = fx_clamp(*x, area.x * FX_ONE + edge, (area.x + area.w) * FX_ONE - edge);
    *z = fx_clamp(*z, area.z * FX_ONE + edge, (area.z + area.h) * FX_ONE - edge);
}

// Egy tömör rész a hős közelében: kör vagy egyenes falú tömb.
typedef struct { int32_t x, z, w, d; } Solid; // w 0: kör, a sugara d

// 256 a teljes kör. Parabolával közelít, egy farönkhöz ez bőven elég.
static int32_t rough_sin(int turn)
{
    int half = turn & 127;
    int32_t value = half * (128 - half);
    return turn & 128 ? -value : value;
}

// Aminek a közepe alatt át lehet menni, vagy hosszabb, mint széles: külön lábai vannak.
static int add_solid(Solid *to, PropId prop, int cx, int cz)
{
    int size = world_prop_width(prop, cz), seed = (cx * 31 + cz * 17) & 255;
    int32_t x = cx * FX_ONE + FX_ONE / 2, z = cz * FX_ONE + FX_ONE / 2;
    switch (prop)
    {
        case PROP_ROCK_ARCH: // A boltív alatt szabad az út
            for (int i = 0; i < 2; i++)
                to[i] = (Solid){ x + (i ? 1 : -1) * 21 * 16 * size, z, 7 * 16 * size, 7 * 16 * size };
            return 2;
        case PROP_RIBS:
            to[0] = (Solid){ x, z, 5 * 16 * size, 8 * 16 * size };
            for (int i = 0; i < 2; i++)
                to[1 + i] = (Solid){ x + (i ? 1 : -1) * 17 * 16 * size, z, 0, 3 * 16 * size };
            return 3;
        case PROP_LOG: // Úgy fordul, ahogy a flora_draw rajzolja
            for (int i = 0; i < 3; i++)
                to[i] = (Solid){ x + (i - 1) * rough_sin(seed + 64) * 3 / 4, z - (i - 1) * rough_sin(seed) * 3 / 4, 0, FX(0.42) };
            return 3;
        default:
            break;
    }
    if (!radii[prop])
        return 0;
    to[0] = (Solid){ x, z, 0, radii[prop] * size / 16 };
    if (walls[prop].w)
        to[0] = (Solid){ x, z, walls[prop].w * 16 * size, walls[prop].d * 16 * size };
    return 1;
}

static bool push_from(const Solid *s, int32_t *x, int32_t *z, int32_t radius)
{
    int32_t dx = *x - s->x, dz = *z - s->z;
    if (s->w)
    {
        int32_t in_x = s->w + radius - (dx < 0 ? -dx : dx), in_z = s->d + radius - (dz < 0 ? -dz : dz);
        if (in_x <= 0 || in_z <= 0)
            return false;
        if (in_x < in_z)
            *x += dx < 0 ? -in_x : in_x;
        else
            *z += dz < 0 ? -in_z : in_z;
        return true;
    }
    int32_t limit = s->d + radius;
    if (dx >= limit || dx <= -limit || dz >= limit || dz <= -limit)
        return false;
    int32_t distance = fx_length(dx, dz);
    if (distance >= limit)
        return false;
    if (!distance)
        dz = distance = 1;
    *x += dx * (limit - distance) / distance;
    *z += dz * (limit - distance) / distance;
    return true;
}

void world_push_out(int32_t *x, int32_t *z, int32_t radius)
{
    enum { MOST = 40, ROUNDS = 5 };
    static Solid near[MOST + 3];
    int cell_x = *x >> 12, cell_z = *z >> 12, count = 0;
    // A hajó hosszabb minden másnál, de csak vízről lehet nekimenni.
    int far = indoor(cell_z) ? 2 : world_ground(cell_x, cell_z) == GROUND_WATER ? 7 : 5;
    for (int cz = cell_z - far; cz <= cell_z + far; cz++)
        for (int cx = cell_x - far; cx <= cell_x + far; cx++)
        {
            PropId prop = world_prop(cx, cz);
            if (prop == PROP_NONE && delve_shut(cx, cz)) // Zárt kapu: fal
                prop = PROP_CAVE_WALL;
            if (!radii[prop] || count >= MOST)
                continue;
            int parts = add_solid(&near[count], prop, cx, cz), kept = 0;
            for (int i = 0; i < parts; i++)
            {
                Solid s = near[count + i];
                int32_t w = (s.w ? s.w : s.d) + radius + FX(1), d = s.d + radius + FX(1);
                if (s.x - *x < w && *x - s.x < w && s.z - *z < d && *z - s.z < d)
                    near[count + kept++] = s;
            }
            count += kept;
        }
    // Két tárgy közt az egyikből a másikba tolna: addig ismétli, amíg mindegyikből kint van.
    for (int round = 0; round < ROUNDS; round++)
    {
        bool moved = false;
        for (int i = 0; i < count; i++)
            moved |= push_from(&near[i], x, z, radius);
        if (!moved)
            break;
    }
    world_keep_in(x, z);
}

void world_stamp(int cx, int cz, int32_t radius, uint16_t rows[16])
{
    for (int i = 0; i < 16; i++)
        rows[i] = 0;
    for (int z = cz * 8 - 5; z < cz * 8 + 13; z++)
        for (int x = cx * 8 - 5; x < cx * 8 + 13; x++)
        {
            PropId prop = world_prop(x, z);
            if (!radii[prop])
                continue;
            Solid parts[3];
            int count = add_solid(parts, prop, x, z);
            for (int k = 0; k < count; k++)
            {
                const Solid *s = &parts[k];
                int32_t w = (s->w ? s->w : s->d) + radius, d = s->d + radius, left = s->x - cx * FX(8), top = s->z - cz * FX(8);
                // A rács pontjai negyed mezőnél kezdődnek, félenként.
                int from_a = (left - w - FX(0.25)) >> 11, to_a = (left + w - FX(0.25)) >> 11;
                int from_b = (top - d - FX(0.25)) >> 11, to_b = (top + d - FX(0.25)) >> 11;
                for (int b = from_b < 0 ? 0 : from_b; b <= to_b && b < 16; b++)
                    for (int a = from_a < 0 ? 0 : from_a; a <= to_a && a < 16; a++)
                    {
                        int32_t px = s->x - left + a * FX(0.5) + FX(0.25), pz = s->z - top + b * FX(0.5) + FX(0.25);
                        if (push_from(s, &px, &pz, radius))
                            rows[b] |= 1 << a;
                    }
            }
        }
}

bool world_free(int32_t x, int32_t z, int32_t radius)
{
    int32_t to_x = x, to_z = z;
    world_push_out(&to_x, &to_z, radius);
    return !fx_beyond(to_x - x, to_z - z, FX(0.03)); // A kerekítés miatt pár egység még szabad
}

void world_walk(int32_t *x, int32_t *z, int32_t from_x, int32_t from_z, int32_t radius)
{
    world_push_out(x, z, radius);
    // Szűk résben, ahonnan nincs hova kitolni, inkább marad, ahol volt.
    if (!world_free(*x, *z, radius) && world_free(from_x, from_z, radius))
    {
        *x = from_x;
        *z = from_z;
    }
}

bool world_find_target(int32_t x, int32_t z, int32_t range, int32_t *tx, int32_t *tz)
{
    int cells = range >> 12;
    int32_t best = range;
    bool found = false;

    for (int cz = (z >> 12) - cells; cz <= (z >> 12) + cells; cz++)
    {
        for (int cx = (x >> 12) - cells; cx <= (x >> 12) + cells; cx++)
        {
            if (world_prop(cx, cz) != PROP_DUMMY)
                continue;
            int32_t px = cx * FX_ONE + FX_ONE / 2, pz = cz * FX_ONE + FX_ONE / 2;
            int32_t distance = fx_length(px - x, pz - z);
            if (distance < best)
            {
                best = distance;
                *tx = px;
                *tz = pz;
                found = true;
            }
        }
    }
    return found;
}
