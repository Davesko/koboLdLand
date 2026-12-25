// Előre kiszámolja a world.bin tartalmát: a világ kicsinyített képét, a lelőhelyeket és
// a táborokat. Futtatás: make bake. Akkor kell, ha a táj, a fajok vagy a műhelyek helye
// változik; a make test szól, ha a fájl régi.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "baked.h"
#include "craft.h"
#include "journal.h"
#include "land.h"
#include "lay.h"
#include "mafia.h"
#include "packs.h"
#include "shape.h"
#include "walk.h"
#include "ways.h"
#include "world.h"

static Baked out;
static Node nodes[8000];
static Camp camps[CAMP_MAX + 200];
static int node_total, camp_total;
static bool full;

static uint32_t scramble(uint32_t v)
{
    v = (v ^ (v >> 15)) * 0x2c1b3c6du;
    v = (v ^ (v >> 12)) * 0x297a2d39u;
    return v ^ (v >> 15);
}

static int distance2(int x, int z, int a, int b) { return (x - a) * (x - a) + (z - b) * (z - b); }

// --- A közös rész: ki hol férhet el ------------------------------------------

static bool dry(int x, int z)
{
    GroundId g = world_ground(x, z);
    return g != GROUND_WATER && g != GROUND_LAVA && g != GROUND_BRIDGE;
}

static int32_t steepness(int x, int z)
{
    int32_t a = land_height(x, z) - land_height(x + 2, z), b = land_height(x, z) - land_height(x, z + 2);
    return fx_length(a, b) / 2;
}

static bool near_road(int x, int z, int range)
{
    for (int dz = -range; dz <= range; dz++)
        for (int dx = -range; dx <= range; dx++)
            if (world_ground(x + dx, z + dz) == GROUND_PATH)
                return true;
    return false;
}

// Nagy épület, fa és szikla szomszéd mezőre is kilóg.
static bool stands_free(int x, int z, int32_t radius)
{
    int32_t at_x = x * FX_ONE + FX_ONE / 2, at_z = z * FX_ONE + FX_ONE / 2, to_x = at_x, to_z = at_z;
    world_push_out(&to_x, &to_z, radius);
    return to_x == at_x && to_z == at_z;
}

static bool off_gates(int x, int z, int range)
{
    for (int i = 0; i < gate_count; i++)
        if (distance2(x, z, gates[i].x, gates[i].z) < range * range)
            return false;
    return true;
}

static bool off_stations(int x, int z, int range)
{
    for (int i = 0; i < station_count; i++)
        if (distance2(x, z, stations[i].x, stations[i].z) < range * range)
            return false;
    return true;
}

// --- Pihenőhelyek ------------------------------------------------------------

static Rest rests[256];
static int rest_total;

// Itt elfér a gazdája, és mellé is oda lehet állni.
static bool good_rest(int x, int z)
{
    for (int i = -1; i <= 1; i++)
        for (int k = -1; k <= 1; k++)
            if (!dry(x + i, z + k))
                return false;
    return stands_free(x, z, FX(0.6)) && stands_free(x, z + 2, FX(0.3)) && dry(x, z + 2) && steepness(x, z) < FX(0.5)
           && off_gates(x, z, 5) && off_stations(x, z, 5);
}

// A megadott hely körül a legközelebbi jó. A tűzhöz (fire) közel, de nem bele.
static bool find_rest(int x, int z, int reach, int town)
{
    int best = 1 << 30;
    Rest found = { 0 };
    for (int nz = z - reach; nz <= z + reach; nz++)
        for (int nx = x - reach; nx <= x + reach; nx++)
        {
            int d = distance2(x, z, nx, nz);
            bool paved = world_ground(nx, nz) == GROUND_PATH;
            d += town >= 0 && !paved ? 60 : 0; // A városban az utcán áll
            if (d >= best || d < 6 || !good_rest(nx, nz))
                continue;
            best = d;
            found = (Rest){ nx, nz, town };
        }
    if (best < 1 << 30)
        rests[rest_total++] = found;
    return best < 1 << 30;
}

static void find_rests(void)
{
    for (int i = 0; i < settlement_count; i++)
    {
        const Settlement *s = &settlements[i];
        if (!find_rest(s->x + s->w / 2, s->z + s->h / 2, s->w < s->h ? s->w / 2 : s->h / 2, i))
        {
            fprintf(stderr, "Nincs hely a reptetőnek: %s\n", s->name);
            exit(1);
        }
    }
    for (int cz = 0; cz < PLAN_DEPTH / 8; cz++)
        for (int cx = 0; cx < PLAN_WIDTH / 8; cx++)
        {
            int x, z, best = 1 << 30, fire_x = 0, fire_z = 0;
            if (plan_site(cx, cz) != PLAN_INN)
                continue;
            land_from_layout(cx * 8 + 4, cz * 8 + 4, &x, &z);
            for (int k = 0; k < 41 * 41; k++)
            {
                int nx = x + k % 41 - 20, nz = z + k / 41 - 20, d = distance2(x, z, nx, nz);
                if (d >= best || world_prop(nx, nz) != PROP_CAMPFIRE)
                    continue;
                best = d;
                fire_x = nx;
                fire_z = nz;
            }
            if (best < 1 << 30)
                find_rest(fire_x, fire_z, 9, -1);
            else
                fprintf(stderr, "Fogadó tűz nélkül: %d %d\n", x, z);
        }
}

// Aki itt pihen vagy magához tér, azt nem várhatja ellenség.
static bool off_rests(int x, int z, int range)
{
    for (int i = 0; i < rest_total; i++)
        if (distance2(x, z, rests[i].x, rests[i].z) < range * range)
            return false;
    return true;
}

// --- Táborok -----------------------------------------------------------------

enum { ROAD_CAMP = 6, ROAD_CLOSE = 3, APART = 9 };

// Rács a gyors szomszédkereséshez.
#define GRID 16
#define BUCKET 8 // Ennyi tábor fér egy cellába: ha betelik, a többiek nem vennék észre egymást
static int16_t bucket[WORLD_END / GRID + 1][REGION_WIDTH / GRID + 1][BUCKET];

static bool crowded(int x, int z, int range)
{
    for (int b = (z - range) / GRID; b <= (z + range) / GRID; b++)
        for (int a = (x - range) / GRID; a <= (x + range) / GRID; a++)
            for (int k = 0; k < BUCKET && a >= 0 && b >= 0 && a <= REGION_WIDTH / GRID && b <= WORLD_END / GRID; k++)
            {
                int i = bucket[b][a][k] - 1;
                if (i >= 0 && distance2(x, z, camps[i].x, camps[i].z) < range * range)
                    return true;
            }
    return false;
}

static void add_camp(Camp c)
{
    if (camp_total == CAMP_MAX)
    {
        full = true;
        return;
    }
    camps[camp_total++] = c;
    int16_t *b = bucket[c.z / GRID][c.x / GRID];
    for (int k = 0; k < BUCKET; k++)
        if (!b[k])
        {
            b[k] = camp_total;
            return;
        }
    fprintf(stderr, "Betelt egy cella: %d %d\n", c.x, c.z);
    exit(1);
}

// A piramis és a palota lába körben áll, belül üres: aki oda születik, azt nem látni
// és nem elérni, ő viszont kilő. A falka szélének is ki kell férnie.
static bool inside_landmark(int x, int z)
{
    enum { FAR = 14, MARGIN = 4 };
    for (int cz = z - FAR; cz <= z + FAR; cz++)
        for (int cx = x - FAR; cx <= x + FAR; cx++)
        {
            PropId prop = world_prop(cx, cz);
            if (world_prop_half(prop) < 2)
                continue;
            int reach = world_prop_reach(prop, cz) + MARGIN;
            if (abs(cx - x) <= reach && abs(cz - z) <= reach)
                return true;
        }
    return false;
}

// Ahol egy jóval gyengébb vidék kezdődik a közelben, ott csendes sáv marad: a kezdőre
// ne a szomszéd dzsungel vesse rá magát.
static bool over_weak_land(int x, int z)
{
    int level = region_level(habitat(x, z), x, z);
    for (int far = 8; far <= 16; far += 8)
        for (int k = 0; k < 8; k++)
        {
            static const int8_t ways[8][2] = { { 0, 4 }, { 3, 3 }, { 4, 0 }, { 3, -3 }, { 0, -4 }, { -3, -3 }, { -4, 0 }, { -3, 3 } };
            int nx = x + ways[k][0] * far / 4, nz = z + ways[k][1] * far / 4;
            if (nx < 0 || nz < 0 || nx >= REGION_WIDTH || nz >= OUTDOOR_DEPTH)
                continue;
            int area = habitat(nx, nz);
            if (dry(nx, nz) && !sanctuary(area) && region_pack(area, 0) && region_level(area, nx, nz) + 10 <= level)
                return true;
        }
    return false;
}

// A küldetésadó mellett ne falka várjon: beszélgetés közben széttépné a játékost.
static bool off_folk(int x, int z)
{
    enum { PEACE = 12 };
    static struct { int x, z; } folk[] = {
        #include "folk_spots.h"
    };
    static bool ready;
    for (unsigned i = 0; i < sizeof(folk) / sizeof(folk[0]) && !ready; i++)
        LAND_FIX(folk[i]);
    ready = true;
    for (unsigned i = 0; i < sizeof(folk) / sizeof(folk[0]); i++)
        if (distance2(x, z, folk[i].x, folk[i].z) < PEACE * PEACE)
            return false;
    return true;
}

static bool good_camp(int x, int z)
{
    int32_t start_x, start_z;
    world_start(&start_x, &start_z);
    Area area = area_at(x, z);
    if (x < area.x + 5 || x >= area.x + area.w - 5 || z < area.z + 5 || z >= area.z + area.h - 5
        || !dry(x, z) || sanctuary(habitat(x, z)) || !region_pack(habitat(x, z), 0))
        return false;
    // A kezdőhely, az átjárók és a műhelyek környéke szabad marad.
    if (distance2(x, z, start_x >> 12, start_z >> 12) < 20 * 20 || !off_gates(x, z, indoor(z) ? 5 : 9) || !off_stations(x, z, 12)
        || !off_rests(x, z, 14) || !off_folk(x, z))
        return false;
    for (int i = -2; i <= 2; i++)
        if (!dry(x + i, z) || !dry(x, z + i) || world_prop(x + i, z) == PROP_CAVE_WALL
            || world_prop(x, z + i) == PROP_CAVE_WALL)
            return false;
    if (!walk_reach(x, z)) // Meredek hegy zugában csak a repülők érnék el
        return false;
    return indoor(z) || (steepness(x, z) < FX(0.5) && stands_free(x, z, FX(0.5)) && !inside_landmark(x, z)
                         && !over_weak_land(x, z));
}

static const Pack *lives_there(int area, int kind)
{
    for (int k = 0; region_pack(area, k); k++)
        if (region_pack(area, k)->kind == kind)
            return region_pack(area, k);
    return NULL;
}

// Ki lakja a helyet: a vidék fajai közül, a súlyuk szerint. A veszélyes foltoknak van
// egy uralkodó fajuk. A békés állatok a nyugodt részeken legelnek.
static void settle(int x, int z, uint32_t r, bool calm)
{
    Camp c = { .x = x, .z = z, .area = habitat(x, z) };
    int total = 0, slot = 0;
    int px, pz, lord, few, most;
    land_to_layout(x, z, &px, &pz);
    // A résztáj ura: a veszélyes táborok nagyobb fele az övé.
    if (!calm && !indoor(z) && !plan_block(px >> 3, pz >> 3) && scramble(r + 7) % 100 < 58
        && plan_zone_lord(plan_zone(px >> 3, pz >> 3), &lord, &few, &most))
    {
        c.kind = lord;
        c.count = few + (r >> 12) % (most - few + 1);
        c.level = region_level(c.area, x, z);
        add_camp(c);
        return;
    }
    #define FITS(p) (mob_peaceful((p)->kind) == calm)
    for (int i = 0; region_pack(c.area, i); i++)
        total += FITS(region_pack(c.area, i)) ? region_pack(c.area, i)->weight : 0;
    if (!total)
        return;
    uint32_t ruler = scramble((x / 72) * 9176 + (z / 72) * 353);
    int left = (r % 100 < 55 && !calm ? ruler : r / 128) % total;
    for (;; slot++)
    {
        const Pack *p = region_pack(c.area, slot);
        if (!FITS(p))
            continue;
        if (left < p->weight)
            break;
        left -= p->weight;
    }
    const Pack *pack = region_pack(c.area, slot);
    c.kind = pack->kind;
    c.count = pack->min + (r >> 12) % (pack->max - pack->min + 1);
    c.level = region_level(c.area, x, z);
    add_camp(c);
}

// A legutóbbi walk_around helyétől rövid úton, lecsúszás nélkül odaér-e.
static bool strolls(int x, int z, int from_x, int from_z)
{
    int far = walk_steps(x, z);
    return far >= 0 && far <= fx_length(x - from_x, z - from_z) * 4 + 24;
}

// Hányan vannak egy fajból a hely körül, akikhez oda is lehet sétálni.
static int herd(int x, int z, int kind)
{
    int n = 0;
    for (int i = 0; i < camp_total; i++)
        if (camps[i].kind == kind && distance2(x, z, camps[i].x, camps[i].z) < 65 * 65 && strolls(camps[i].x, camps[i].z, x, z))
            n += camps[i].count;
    return n;
}

// Ahova egy küldetés szörnyért küld, ott lakjon is ilyen: a legközelebbi csendes helyen.
// guest: ha a faj nem a vidék lakója, akkor ennyien költöznek át a tanyájáról.
static bool beside_within(int x, int z, int kind, int reach, int guest, bool stroll)
{
    for (int road = ROAD_CLOSE; road >= 0; road--)
    {
        int best = reach * reach;
        Camp found = { 0 };
        for (int nz = z - reach; nz <= z + reach; nz++)
            for (int nx = x - reach; nx <= x + reach; nx++)
            {
                int d = distance2(x, z, nx, nz);
                if (d >= best || !dry(nx, nz))
                    continue;
                int area = habitat(nx, nz);
                const Pack *own = lives_there(area, kind);
                if ((!own && !guest) || crowded(nx, nz, 7) || !good_camp(nx, nz) || (road && near_road(nx, nz, road)))
                    continue;
                if (stroll && (!strolls(nx, nz, x, z) || walk_ledge(nx, nz, 4)))
                    continue;
                best = d;
                found = (Camp){ .x = nx, .z = nz, .area = area, .kind = kind, .count = own ? own->max : guest,
                                .level = region_level(area, nx, nz) };
            }
        if (found.kind)
        {
            add_camp(found);
            return true;
        }
    }
    return false;
}

static bool beside(int x, int z, int kind) { return beside_within(x, z, kind, 34, 0, false); }

// Mobtanya: középen a vezér, körülötte őrök.
static void stronghold(int cx, int cz)
{
    int x, z, posts = 0;
    land_from_layout(cx * 8 + 4, cz * 8 + 4, &x, &z);
    const Pack *guard = NULL, *chief = NULL;
    int area = habitat(x, z);
    for (int i = 0; region_pack(area, i); i++)
    {
        const Pack *p = region_pack(area, i);
        if (mob_peaceful(p->kind))
            continue;
        if (!guard || p->max * 10 + plan_hash(cx, cz + i) % 9 > guard->max * 10u)
            guard = p;
        if (!chief || content_mob(p->kind)->hp > content_mob(chief->kind)->hp)
            chief = p;
    }
    if (!guard)
        return;
    for (int far = 0; far < 17 && posts < 4; far++)
        for (int k = 0; k < 8 && posts < 4; k++)
        {
            static const int8_t ways[8][2] = { { 0, -4 }, { 3, 3 }, { -3, 3 }, { 4, 0 }, { -4, 0 }, { 3, -3 }, { -3, -3 }, { 0, 4 } };
            int nx = x + ways[k][0] * far / 4, nz = z + ways[k][1] * far / 4;
            if ((posts && far < 8) || habitat(nx, nz) != area || crowded(nx, nz, 7) || !good_camp(nx, nz) || near_road(nx, nz, ROAD_CLOSE))
                continue;
            const Pack *p = posts ? guard : chief;
            int level = region_level(area, nx, nz) + (posts ? 0 : 2);
            add_camp((Camp){ .x = nx, .z = nz, .area = area, .kind = p->kind, .count = posts ? p->max : 1, .level = level, .chief = !posts });
            posts++;
        }
}

// 0-255: mennyire veszélyes itt a vadon. Foltokban sűrű, köztük nyugalom van.
static int danger(int x, int z)
{
    int a = x / 60, b = z / 60, tx = x % 60, tz = z % 60;
    #define AT(i, j) (int)(scramble((a + (i)) * 7919 + (b + (j)) * 104729 + 17) & 255)
    int top = AT(0, 0) * (60 - tx) + AT(1, 0) * tx, low = AT(0, 1) * (60 - tx) + AT(1, 1) * tx;
    #undef AT
    return (top * (60 - tz) + low * tz) / 3600;
}

static void find_camps(void)
{
    static const struct { int16_t x, z; uint8_t kind; } wanted[] = {
        { 52, 52, MOB_SLIME }, { 52, 52, MOB_WOLF }, { 44, 132, MOB_GOOSE }, { 12, 100, MOB_BONES },
        { 108, 44, MOB_REEF_CRAB }, { 172, 52, MOB_LAVA_GIANT }, { 260, 52, MOB_WARDEN_ICE }, { 58, 203, MOB_SHADE },
        { 166, 203, MOB_MAGMA }, { 250, 187, MOB_FROST }, { 52, 108, MOB_SLIME }, { 60, 108, MOB_SPORE },
        { 362, 72, MOB_WILD_PIANO }, { 362, 233, MOB_STUB }, { 104, 176, MOB_LANTERN }, { 108, 240, MOB_SANDMAGE },
        { 108, 240, MOB_SCARAB }, { 108, 280, MOB_THUNDERBIRD }, { 108, 280, MOB_RIMEWOLF },
        { 80, 340, MOB_STUMP }, { 140, 72, MOB_EMBER }, { 176, 400, MOB_SCORPION }, { 204, 404, MOB_MUMMY },
        { 268, 380, MOB_PUFFER }, { 276, 412, MOB_MONKEY },
    };
    static const int mine[2] = { IN_ROOM(MINE, 7, 8) };
    settle(mine[0], mine[1], 0, false);
    for (unsigned i = 0; i < sizeof(wanted) / sizeof(wanted[0]); i++)
    {
        int x, z;
        land_from_plan(wanted[i].x, wanted[i].z, &x, &z);
        hunting_ground(&x, &z);
        if (!beside(x, z, wanted[i].kind))
        {
            fprintf(stderr, "Nincs hely: faj %d, %d %d\n", wanted[i].kind, x, z);
            exit(1);
        }
    }
    // Ahova egy küldetés vadászni küld, ott több táboruk is legyen.
    for (int i = 0; i < quest_count; i++)
    {
        const Quest *q = quest_at(i);
        int x, z;
        if (q->hall || (q->kind != Q_KILL && q->kind != Q_DROP && q->kind != Q_SKIN))
            continue;
        land_from_plan(q->x, q->z, &x, &z);
        hunting_ground(&x, &z);
        // A különleges helyek faja csak a maga tanyáján él, a próba nézi, hogy elég közel van-e.
        for (int k = 0; k < 3 && beside(x, z, q->mob); k++)
            continue;
    }
    for (int cz = 0; cz < PLAN_DEPTH / 8; cz++)
        for (int cx = 0; cx < PLAN_WIDTH / 8; cx++)
            if (plan_site(cx, cz) == PLAN_STRONGHOLD)
                stronghold(cx, cz);
    enum { STEP = 13 };
    for (int gz = 0; gz * STEP + STEP < OUTDOOR_DEPTH; gz++)
        for (int gx = 0; gx * STEP + STEP < REGION_WIDTH; gx++)
        {
            int px, pz, wild = danger(gx * STEP, gz * STEP);
            uint32_t seed = scramble(gx * 7919 + gz * 104729 + 5);
            bool calm = wild < 118;
            land_to_layout(gx * STEP, gz * STEP, &px, &pz);
            const PlanBlock *block = plan_block(px >> 3, pz >> 3);
            // A kis kézi rajzokon sűrűbben laknak: oda küldetések is visznek.
            if (block && !settlement_at(gx * STEP, gz * STEP))
                calm = false;
            else if (seed % 100 >= (calm ? 22u : 78u))
                continue;
            for (int i = 0; i < 12; i++)
            {
                uint32_t r = scramble(seed + i * 31);
                int x = gx * STEP + (int)(r % STEP), z = gz * STEP + (int)(r / 16 % STEP);
                if (!dry(x, z) || crowded(x, z, APART) || near_road(x, z, ROAD_CAMP) || !good_camp(x, z))
                    continue;
                // A nyugodt részeken is akad egy-egy magányos fenevad.
                settle(x, z, scramble(r + 99), calm ? seed / 128 % 4 != 0 : seed / 128 % 9 == 0);
                break;
            }
        }
    // Annyi legyen a közelben, amennyit a küldetés kér: ládából egy táborban csak egy él, a tanyák
    // pedig kicsik. Kettő ráadás, mert az elérhetetlen táborok később kiesnek.
    for (int i = 0; i < quest_count; i++)
    {
        const Quest *q = quest_at(i);
        int x, z, near = -1;
        if (q->hall || (q->kind != Q_KILL && q->kind != Q_DROP && q->kind != Q_SKIN))
            continue;
        land_from_plan(q->x, q->z, &x, &z);
        hunting_ground(&x, &z);
        for (int k = 0; k < camp_total; k++) // A játék is a legközelebbi táborhoz visz
            if (camps[k].kind == q->mob && !indoor(camps[k].z) && (near < 0 || distance2(x, z, camps[k].x, camps[k].z) < distance2(x, z, camps[near].x, camps[near].z)))
                near = k;
        if (near < 0)
            continue;
        x = camps[near].x;
        z = camps[near].z;
        walk_around(x, z);
        while (herd(x, z, q->mob) < q->count + 2 && (beside_within(x, z, q->mob, 34, 0, true) || beside_within(x, z, q->mob, 60, 0, true) || beside_within(x, z, q->mob, 60, 2, true)))
            continue;
        if (herd(x, z, q->mob) < q->count)
            printf("Kevés a vad séta-közelben: %d %s, %d a %d helyett, %d %d\n", q->id, q->title, herd(x, z, q->mob), q->count, x, z);
    }
    // A küldetés vadja nem lehet sokkal erősebb, mint amennyire a küldetés szól.
    for (int i = 0; i < quest_count; i++)
    {
        const Quest *q = quest_at(i);
        int x, z;
        if (q->hall || (q->kind != Q_KILL && q->kind != Q_DROP && q->kind != Q_SKIN))
            continue;
        land_from_plan(q->x, q->z, &x, &z);
        hunting_ground(&x, &z);
        for (int k = 0; k < camp_total; k++)
            if (camps[k].kind == q->mob && !camps[k].chief && camps[k].level > q->level + 1 && distance2(x, z, camps[k].x, camps[k].z) < 70 * 70)
                camps[k].level = q->level + 1;
    }
}

// --- A maffiák útjai ----------------------------------------------------------

#define LANE 2 // A keresés rácsa mezőben
enum { LANES_W = REGION_WIDTH / LANE, LANES_D = OUTDOOR_DEPTH / LANE, ROUTE_POINTS = 6000, FAR = 1 << 30 };
static GangRoute routes[GANGS];
static GangPoint route_points[ROUTE_POINTS];
static int route_total, point_total;
// 0: még nem tudjuk, 1: út, 2: járható, -1: nem. Tömbönként számoljuk ki: a táj darabjai
// kis tárban várnak, és az útkeresés összevissza kérdez.
static int8_t footing[OUTDOOR_DEPTH][REGION_WIDTH];
static int lane_cost[LANES_D][LANES_W];
static int8_t lane_from[LANES_D][LANES_W];
static const int8_t ways[8][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };

// Mint a steepness, de a már kiszámolt darabokból.
static bool gentle(int x, int z)
{
    int32_t wx = x * FX_ONE, wz = z * FX_ONE, h = world_rough(wx, wz);
    return fx_length(h - world_rough(wx + FX(2), wz), h - world_rough(wx, wz + FX(2))) / 2 < FX(0.9);
}

static int tread(int x, int z)
{
    enum { TILE = 32, AROUND = 5, SIDE = TILE + 2 * AROUND };
    static LandCell cells[SIDE][SIDE];
    if (x < 8 || z < 8 || x >= REGION_WIDTH - 8 || z >= OUTDOOR_DEPTH - 8)
        return -1;
    if (footing[z][x])
        return footing[z][x];
    int left = x / TILE * TILE, top = z / TILE * TILE;
    for (int b = 0; b < SIDE; b++)
        for (int a = 0; a < SIDE; a++)
            cells[b][a] = land_cell(fx_clamp(left + a - AROUND, 0, REGION_WIDTH - 1), fx_clamp(top + b - AROUND, 0, OUTDOOR_DEPTH - 1));
    for (int b = 0; b < TILE; b++)
        for (int a = 0; a < TILE; a++)
        {
            GroundId g = cells[b + AROUND][a + AROUND].ground;
            bool paved = g == GROUND_PATH || g == GROUND_BRIDGE, good = g != GROUND_WATER && g != GROUND_LAVA;
            for (int k = 0; k < (2 * AROUND + 1) * (2 * AROUND + 1) && good; k++)
            {
                int i = k % (2 * AROUND + 1), j = k / (2 * AROUND + 1);
                good = !world_blocks(cells[b + j][a + i].prop, AROUND - i, AROUND - j);
            }
            good = good && (paved || gentle(left + a, top + b));
            footing[top + b][left + a] = !good ? -1 : paved ? 1 : 2;
        }
    return footing[z][x];
}

static bool walkable(int x, int z) { return tread(x, z) > 0; }
static int lane(int a, int b) { return tread(a * LANE, b * LANE); }

// Egyenesen át lehet-e menni rajta. A két lépés közti sarkokat is nézi.
static bool clear_line(GangPoint a, GangPoint b)
{
    int dx = b.x - a.x, dz = b.z - a.z, n = abs(dx) > abs(dz) ? abs(dx) : abs(dz), px = a.x, pz = a.z;
    for (int i = 1; i <= n; i++)
    {
        int x = a.x + dx * i / n, z = a.z + dz * i / n;
        if (!walkable(x, z) || !walkable(x, pz) || !walkable(px, z))
            return false;
        px = x;
        pz = z;
    }
    return n < 60;
}

// A legolcsóbb út két település közt, az utakat kedvelve. A távolságok kicsik, ezért
// elég a körbeforgó vödörsor.
static void add_route(int family, int from, int to)
{
    enum { BUCKETS = 32, ROOM = 1 << 20 };
    static int pile[BUCKETS][ROOM], size[BUCKETS];
    static GangPoint raw[LANES_W * 4];
    const Rest *a = NULL, *b = NULL;
    for (int i = 0; i < rest_total; i++)
    {
        a = rests[i].town == from ? &rests[i] : a;
        b = rests[i].town == to ? &rests[i] : b;
    }
    memset(size, 0, sizeof(size));
    for (int z = 0; z < LANES_D; z++)
        for (int x = 0; x < LANES_W; x++)
            lane_cost[z][x] = FAR;
    // A fogadós mellől indulnak, nem a hátán át.
    int sx = a->x / LANE, sz = a->z / LANE + 2, ex = b->x / LANE, ez = b->z / LANE + 2, left = 1;
    // Nagy kerülőre nem mennek: a keresés a két végpont közti oválisban marad.
    int span = fx_length(ex - sx, ez - sz) * 5 / 4 + 50;
    lane_cost[sz][sx] = 0;
    pile[0][size[0]++] = sz * LANES_W + sx;
    for (int cost = 0; left && lane_cost[ez][ex] == FAR; cost++)
    {
        int k = cost % BUCKETS;
        for (int i = 0; i < size[k]; i++)
        {
            int z = pile[k][i] / LANES_W, x = pile[k][i] % LANES_W;
            left--;
            if (lane_cost[z][x] != cost)
                continue;
            for (int w = 0; w < 8; w++)
            {
                int nx = x + ways[w][0], nz = z + ways[w][1], kind = lane(nx, nz);
                if (kind < 0 || fx_length(nx - sx, nz - sz) + fx_length(nx - ex, nz - ez) > span || !clear_line((GangPoint){ x * LANE, z * LANE }, (GangPoint){ nx * LANE, nz * LANE }))
                    continue;
                int next = cost + (kind == 1 ? 2 : 5) * (w < 4 ? 2 : 3);
                if (next >= lane_cost[nz][nx])
                    continue;
                lane_cost[nz][nx] = next;
                lane_from[nz][nx] = w;
                if (size[next % BUCKETS] == ROOM)
                {
                    fprintf(stderr, "Kicsi a vödör az útkereséshez\n");
                    exit(1);
                }
                pile[next % BUCKETS][size[next % BUCKETS]++] = nz * LANES_W + nx;
                left++;
            }
        }
        size[k] = 0;
    }
    if (lane_cost[ez][ex] == FAR)
    {
        fprintf(stderr, "Nincs út a bandának: %s - %s\n", settlements[from].name, settlements[to].name);
        exit(1);
    }
    int n = 0;
    for (int x = ex, z = ez;;)
    {
        raw[n++] = (GangPoint){ x * LANE, z * LANE };
        if ((x == sx && z == sz) || n == LANES_W * 4)
            break;
        int w = lane_from[z][x];
        x -= ways[w][0];
        z -= ways[w][1];
    }
    // Csak a fordulók maradnak: ameddig egyenesen el lehet látni, addig egy szakasz.
    GangRoute *r = &routes[route_total++];
    *r = (GangRoute){ .first = point_total, .family = family };
    int length = 0;
    for (int i = 0; i < n;)
    {
        if (point_total == ROUTE_POINTS)
        {
            fprintf(stderr, "Betelt az útpontok tömbje\n");
            exit(1);
        }
        route_points[point_total++] = raw[i];
        int k = i + 1;
        while (k + 1 < n && clear_line(raw[i], raw[k + 1]))
            k++;
        if (k < n)
            length += fx_length((raw[k].x - raw[i].x) * 4, (raw[k].z - raw[i].z) * 4);
        i = k;
    }
    r->count = point_total - r->first;
    r->length = length;
}

static void find_routes(void)
{
    // Család és a két végpont, a regions.c településeinek sorszámával.
    static const uint8_t ends[GANGS][3] = {
        { FAMILY_HAND, 15, 0 }, { FAMILY_HAND, 1, 5 }, { FAMILY_HAND, 2, 3 }, { FAMILY_HAND, 7, 8 },
        { FAMILY_SPOON, 15, 4 }, { FAMILY_SPOON, 5, 12 }, { FAMILY_SPOON, 3, 6 }, { FAMILY_SPOON, 9, 10 },
        { FAMILY_SOCK, 15, 11 }, { FAMILY_SOCK, 1, 12 }, { FAMILY_SOCK, 8, 7 }, { FAMILY_SOCK, 0, 4 },
    };
    for (int i = 0; i < GANGS; i++)
        add_route(ends[i][0], ends[i][1], ends[i][2]);
}

// --- Lelőhelyek --------------------------------------------------------------

static int tier_of(int x, int z)
{
    switch (habitat(x, z))
    {
        case GREEN: return 0;
        case GROVE: case COAST: case SWAMP: case GRAVES: case GEESE: case DARKWOOD: case GOLDWOOD:
        case HARTWOOD: return 1;
        case FIRE: case LAVAFIELD: case DREAM: case DESERT: case DEPTHS:
        case AMBER: return 2;
        case ICE: case BLACK_ICE: case ASHTRAY: case JUNGLE: case ABYSS:
        case STORMPEAK: return 3;
        default:    return -1;
    }
}

static bool open_cell(int x, int z)
{
    return world_prop(x, z) == PROP_NONE && dry(x, z) && world_ground(x, z) != GROUND_PATH;
}

static bool good_node(int x, int z)
{
    if (!open_cell(x, z) || open_cell(x - 1, z) + open_cell(x + 1, z) + open_cell(x, z - 1) + open_cell(x, z + 1) < 3)
        return false;
    return walk_reach(x, z) && off_gates(x, z, 5) && off_stations(x, z, 8) && steepness(x, z) < FX(0.5) && stands_free(x, z, FX(0.3));
}

static bool near_node(int x, int z, int range)
{
    for (int i = 0; i < node_total; i++)
        if (distance2(x, z, nodes[i].x, nodes[i].z) < range * range)
            return true;
    return false;
}

static void find_nodes(void)
{
    enum { STEP = 36 };
    int turn = 0;
    // A romok, a barlangok és a tengerfenék ládái. Előbb ezek, a növény kerül odébb.
    for (int pz = 0; pz < PLAN_DEPTH; pz++)
        for (int px = 0; px < PLAN_WIDTH; px++)
        {
            int mx, mz;
            if (plan_prop_of(plan_letter(px, pz)) != PROP_CHEST)
                continue;
            land_from_layout(px, pz, &mx, &mz);
            for (int k = 0; k < 25; k++)
            {
                int x = mx + k % 5 - 2, z = mz + k / 5 - 2, tier = tier_of(x, z);
                if (world_prop(x, z) != PROP_CHEST || near_node(x, z, 2))
                    continue;
                nodes[node_total++] = (Node){ x, z, GROUP_CHEST, tier < 0 ? 0 : tier };
                break;
            }
        }
    for (int gz = 0; gz * STEP + STEP <= OUTDOOR_DEPTH; gz++)
        for (int gx = 0; gx * STEP + STEP <= REGION_WIDTH; gx++)
            for (int i = 0; i < 30; i++)
            {
                uint32_t r = scramble(gx * 6151 + gz * 50021 + i * 7919 + 11);
                int x = gx * STEP + (int)(r % (STEP - 5)), z = gz * STEP + (int)(r / 512 % (STEP - 5));
                if (!dry(x, z) || tier_of(x, z) < 0 || near_node(x, z, 6) || !good_node(x, z))
                    continue;
                // Körbe a fajtákkal, hogy egyikből se legyen hiány. Néha elásott hely.
                int group = r / 65536 % 24 == 0 ? GROUP_NONE : turn++ % GATHER_GROUPS;
                nodes[node_total++] = (Node){ x, z, group, tier_of(x, z) };
                break;
            }
}

// --- A világ képe ------------------------------------------------------------

static void draw_globe(void)
{
    static const uint8_t woods[] = { PROP_TREE, PROP_ELDER_TREE, PROP_PINE, PROP_BIRCH, PROP_MANGROVE, PROP_PALM,
                                     PROP_GOLD_TREE, PROP_DEAD_TREE, PROP_BIG_MUSHROOM, PROP_GLOW_SHROOM, PROP_GIANT_TREE };
    for (int g = 0; g < GLOBE_D; g++)
        for (int f = 0; f < GLOBE_W; f++)
        {
            int x = globe_middle(f), z = globe_middle(g), trees = 0;
            GroundId ground = world_ground(x, z);
            bool road = false, water = !dry(x, z) && ground != GROUND_BRIDGE;
            // Az út keskenyebb, mint két minta távolsága: a közelében is út.
            for (int b = -2; b <= 2 && !water; b += 2)
                for (int a = -2; a <= 2; a += 2)
                {
                    GroundId near = world_ground(x + a, z + b);
                    road |= near == GROUND_PATH || near == GROUND_BRIDGE;
                }
            if (ground != GROUND_WATER && ground != GROUND_LAVA)
                for (int b = -2; b <= 2; b++)
                    for (int a = -2; a <= 2; a++)
                        trees += memchr(woods, world_prop(x + a, z + b), sizeof(woods)) != NULL;
            int v = road ? GROUND_PATH : ground;
            if (!water)
            {
                int32_t slope = land_height(x - 3, z - 3) - land_height(x + 3, z + 3);
                v |= slope < -FX(1.1) ? GLOBE_LIT : slope > FX(1.1) ? GLOBE_DARK : 0;
                v |= trees > 1 ? GLOBE_WOOD : 0;
                bool cliff = steepness(x, z) > STEEP && steepness(x - 1, z - 1) > STEEP;
                if (!road && (cliff || world_prop(x, z) == PROP_CAVE_WALL || !stands_free(x, z, FX(0.2))))
                    v |= GLOBE_BLOCKED;
            }
            out.globe[g][f] = v;
        }
}

// --- Rendezés és írás --------------------------------------------------------

static int by_node(const void *a, const void *b)
{
    const Node *m = a, *n = b;
    int d = block_of(m->x, m->z) - block_of(n->x, n->z);
    d = d ? d : m->z - n->z;
    return d ? d : m->x - n->x;
}

static int by_camp(const void *a, const void *b)
{
    const Camp *m = a, *n = b;
    int d = block_of(m->x, m->z) - block_of(n->x, n->z);
    d = d ? d : m->z - n->z;
    return d ? d : m->x - n->x;
}

int main(int argc, char **argv)
{
    // Előbb a nyers táj, ebből az utak magassága, abból a hidak, és csak utána a többi.
    ways_use(NULL, 0);
    bridges_use(NULL, 0);
    world_init();
    out.level_count = lay_levels(out.levels, WAY_PIECES);
    if (!out.level_count)
        return 1;
    ways_use(out.levels, out.level_count);
    land_init();
    out.bridge_count = lay_bridges(out.bridges, BRIDGE_MAX);
    bridges_use(out.bridges, out.bridge_count);
    world_init();
    int pits = walk_init(out.pits, true);
    nodes_init();
    find_rests();
    find_camps();
    find_nodes();
    draw_globe();
    walk_globe(out.globe, out.tears);
    // Ahova csak leesve lehet bejutni, ott ne lakjon senki: a küldetés másik tábort talál.
    int kept = 0;
    bool *shut = calloc(camp_total, sizeof(*shut));
    for (int i = 0; i < camp_total; i++)
        shut[i] = !indoor(camps[i].z) && !walk_goal(out.globe, camps[i].x, camps[i].z);
    for (int i = 0; i < camp_total; i++)
        if (indoor(camps[i].z) || (!shut[i] && walk_linked(out.globe, out.tears, rests[0].x, rests[0].z, camps[i].x, camps[i].z)))
            camps[kept++] = camps[i];
        else
            printf("Elérhetetlen tábor: %d, %d %d\n", camps[i].kind, camps[i].x, camps[i].z);
    free(shut);
    camp_total = kept;
    for (int i = 0; i < rest_total; i++)
        if (!walk_goal(out.globe, rests[i].x, rests[i].z))
            printf("Elérhetetlen fogadó: %d %d\n", rests[i].x, rests[i].z);
    for (int i = 0; i < quest_count; i++)
    {
        const Quest *q = quest_at(i);
        int x, z;
        if (q->hall || q->kind == Q_KILL || q->kind == Q_DROP || q->kind == Q_SKIN)
            continue; // A vadászat a táboroknál van
        for (int step = 0; step < (q->trail ? q->count : 1); step++)
        {
            quest_spot(q, step, &x, &z);
            if (!walk_goal(out.globe, x, z) || !walk_linked(out.globe, out.tears, rests[0].x, rests[0].z, x, z))
                printf("Elérhetetlen küldetés: %d %s, %d %d\n", q->id, q->title, x, z);
        }
    }
    walk_drops(out.globe, out.tears, out.drops, rests[0].x, rests[0].z);
    walk_shortcuts(out.globe, out.drops);
    find_routes();
    qsort(nodes, node_total, sizeof(Node), by_node);
    qsort(camps, camp_total, sizeof(Camp), by_camp);
    out.magic = BAKED_MAGIC;
    out.node_count = node_total;
    out.camp_count = camp_total;
    out.rest_count = rest_total;
    out.route_count = route_total;
    for (int b = 0, n = 0, c = 0; b <= BLOCKS; b++)
    {
        out.node_first[b] = n;
        out.camp_first[b] = c;
        while (n < node_total && block_of(nodes[n].x, nodes[n].z) == b)
            n++;
        while (c < camp_total && block_of(camps[c].x, camps[c].z) == b)
            c++;
    }
    if (full)
        fprintf(stderr, "Betelt a táborok tömbje\n");
    FILE *f = fopen(argc > 1 ? argv[1] : "data/world.bin", "wb");
    if (!f || full)
        return 1;
    fwrite(&out, sizeof(out), 1, f);
    fwrite(nodes, sizeof(Node), (node_total + 1) & ~1, f);
    fwrite(camps, sizeof(Camp), camp_total, f);
    fwrite(rests, sizeof(Rest), rest_total, f);
    fwrite(routes, sizeof(GangRoute), route_total, f);
    fwrite(route_points, sizeof(GangPoint), point_total, f);
    fclose(f);
    printf("%d lelőhely, %d tábor, %d pihenőhely, %d útpont, %d gödör\n", node_total, camp_total, rest_total, point_total, pits);
    return 0;
}
