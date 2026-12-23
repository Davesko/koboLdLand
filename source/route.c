#include "route.h"

#include <stdlib.h>
#include <string.h>

#include "load.h"
#include "story.h"
#include "world.h"

#define W       REGION_WIDTH
#define D       OUTDOOR_DEPTH
#define CELLS   (W * D)
#define UNSEEN  0xffff
#define BUCKETS 16   // Több, mint a legdrágább lépés
#define WAVE    3000 // Egy költségen legfeljebb ennyi mező vár
#define HOP     10   // Egy kapu ára
#define SLACK   150  // Ennyivel árad túl a játékoson, hogy letérve is legyen út
#define BUDGET  700  // Mező képkockánként
#define LEAST   250  // Ugyanez, ha a gép nem bírja a tempót
#define LINKS   32
#define ROOM    24
#define ARRIVAL 128  // A costs bitje: ide kapu vezet

static uint8_t *costs;  // 0: nem járható, különben egy lépés ára
static uint16_t *far;   // A céltól mért költség
static uint32_t (*wave)[WAVE];
static uint16_t waiting[BUCKETS], done;
static int level;       // Az éppen feldolgozott költség
static int goal_x = -1, goal_z;
static int ring;        // Ekkora körből indult a célnál
static bool running;
static const Passage *links[LINKS], *used;
static int link_count;

static uint8_t room_far[ROOM * ROOM];
static Area room;

static int step_cost(int x, int z)
{
    switch (world_ground(x, z))
    {
        case GROUND_PATH: case GROUND_BRIDGE: return 2;
        case GROUND_WATER: return 9;
        case GROUND_LAVA: return 12;
        default: return 3;
    }
}

void route_init(void)
{
    if (!costs)
    {
        costs = malloc(CELLS);
        far = malloc(CELLS * sizeof(*far));
        wave = malloc(BUCKETS * sizeof(*wave));
    }
    if (!costs || !far || !wave)
    {
        // Kevés a memória: a térkép egyenes vonalat mutat.
        free(costs);
        free(far);
        free(wave);
        costs = NULL;
        far = NULL;
        wave = NULL;
        return;
    }
    for (int z = 0; z < D; z++)
        for (int x = 0; x < W; x++)
            costs[z * W + x] = step_cost(x, z);
    // Tárgyanként egyszer számolja ki, melyik szomszédos mezőket foglalja el.
    static uint32_t taken[256];
    memset(taken, 0, sizeof(taken));
    for (int z = 0; z < D; z++)
        for (int x = 0; x < W; x++)
        {
            PropId prop = world_prop(x, z);
            if (prop == PROP_NONE)
                continue;
            uint32_t bits = taken[prop];
            if (!bits)
            {
                bits = 1u << 31; // Már kiszámolva
                for (int i = 0; i < 25; i++)
                    if (world_blocks(prop, i % 5 - 2, i / 5 - 2))
                        bits |= 1u << i;
                taken[prop] = bits;
            }
            bits &= 0x1ffffff;
            for (int i = 0; bits; i++, bits >>= 1)
            {
                int a = x + i % 5 - 2, b = z + i / 5 - 2;
                if (bits & 1 && (unsigned)a < W && (unsigned)b < D)
                    costs[b * W + a] = 0;
            }
        }
    link_count = 0;
    for (int i = 0; i < gate_count && link_count < LINKS; i++)
    {
        const Passage *g = &gates[i];
        if (indoor(g->z) || indoor(g->tz))
            continue;
        links[link_count++] = g;
        // Mindkét vége járható, akkor is, ha a kapu tövében áll.
        if (!costs[g->z * W + g->x])
            costs[g->z * W + g->x] = 3;
        if (!costs[g->tz * W + g->tx])
            costs[g->tz * W + g->tx] = 3;
        costs[g->tz * W + g->tx] |= ARRIVAL;
    }
    goal_x = -1;
}

static void visit(int x, int z, int cost)
{
    int at = z * W + x, bucket = cost % BUCKETS;
    if (!costs[at] || cost >= far[at] || waiting[bucket] >= WAVE)
        return;
    far[at] = cost;
    wave[bucket][waiting[bucket]++] = at;
}

static void begin(int tx, int tz, int from)
{
    goal_x = tx;
    goal_z = tz;
    memset(far, 0xff, CELLS * sizeof(*far));
    memset(waiting, 0, sizeof(waiting));
    level = done = 0;
    running = true;
    // A cél gyakran fal vagy tárgy tövében van: a környéke is jó.
    for (int reach = from; reach <= 25; reach += 2)
    {
        ring = reach;
        for (int z = tz - reach; z <= tz + reach; z++)
            for (int x = tx - reach; x <= tx + reach; x++)
                if ((unsigned)x < W && (unsigned)z < D)
                    visit(x, z, (abs(x - tx) + abs(z - tz)) * (BUCKETS - 2) / (reach * 2) + 1); // Egy körbe férjen
        for (int i = 0; i < BUCKETS; i++)
            if (waiting[i])
                return;
    }
    running = false;
}

static void spread(int budget)
{
    while (budget > 0)
    {
        int bucket = level % BUCKETS;
        if (done >= waiting[bucket])
        {
            waiting[bucket] = done = 0;
            level++;
            bool any = false;
            for (int i = 0; i < BUCKETS; i++)
                any |= waiting[i];
            if (!any || level > UNSEEN - 64)
            {
                running = false;
                return;
            }
            continue;
        }
        int at = wave[bucket][done++], x = at % W, z = at / W;
        if (far[at] != level)
            continue; // Közben olcsóbban is elérték
        budget--;
        int cost = level + (costs[at] & ~ARRIVAL);
        if (x > 0) visit(x - 1, z, cost);
        if (x < W - 1) visit(x + 1, z, cost);
        if (z > 0) visit(x, z - 1, cost);
        if (z < D - 1) visit(x, z + 1, cost);
        if (costs[at] & ARRIVAL)
            for (int i = 0; i < link_count; i++)
                if (links[i]->tx == x && links[i]->tz == z && story_open(links[i]))
                    visit(links[i]->x, links[i]->z, level + HOP);
    }
}

// A szoba kicsi: egyben kész.
static void room_spread(int tx, int tz)
{
    static uint16_t queue[ROOM * ROOM];
    static uint8_t open[ROOM * ROOM];
    memset(room_far, 0xff, sizeof(room_far));
    memset(open, 0, sizeof(open));
    for (int z = 0; z < room.h && z < ROOM; z++)
        for (int x = 0; x < room.w && x < ROOM; x++)
        {
            open[z * ROOM + x] = 1;
            for (int dz = -2; dz <= 2; dz++)
                for (int dx = -2; dx <= 2; dx++)
                    if ((unsigned)(x + dx) < (unsigned)room.w && (unsigned)(z + dz) < (unsigned)room.h
                        && world_blocks(world_prop(room.x + x + dx, room.z + z + dz), -dx, -dz))
                        open[z * ROOM + x] = 0;
        }
    int head = 0, tail = 0;
    for (int z = tz - 1; z <= tz + 1; z++)
        for (int x = tx - 1; x <= tx + 1; x++)
        {
            int a = x - room.x, b = z - room.z;
            if ((unsigned)a >= ROOM || (unsigned)b >= ROOM || (!open[b * ROOM + a] && (x != tx || z != tz)))
                continue;
            room_far[b * ROOM + a] = x == tx && z == tz ? 0 : 1;
            queue[tail++] = b * ROOM + a;
        }
    while (head < tail)
    {
        int at = queue[head++], x = at % ROOM, z = at / ROOM;
        for (int i = 0; i < 4; i++)
        {
            int a = x + (i == 0) - (i == 1), b = z + (i == 2) - (i == 3);
            if ((unsigned)a >= ROOM || (unsigned)b >= ROOM || !open[b * ROOM + a]
                || room_far[b * ROOM + a] != 255 || room_far[at] >= 253)
                continue;
            room_far[b * ROOM + a] = room_far[at] + 1;
            queue[tail++] = b * ROOM + a;
        }
    }
}

void route_update(int x, int z, int tx, int tz)
{
    if (indoor(z))
    {
        static int known_x = -1, known_z, known_room;
        Area here = area_at(x, z), there = area_at(tx, tz);
        int out_x = tx, out_z = tz;
        bool leaving = !indoor(tz) || here.x != there.x || here.z != there.z;
        if (leaving)
        {
            const Passage *way_out = &gates[inner_gate(x, z) + 1];
            tx = way_out->x;
            tz = way_out->z;
        }
        int number = here.z * W + here.x;
        if (tx != known_x || tz != known_z || number != known_room)
        {
            known_x = tx;
            known_z = tz;
            known_room = number;
            room = here;
            room_spread(tx, tz);
        }
        if (!leaving)
            return;
        // Közben a kinti út is készül, a világtérképen már bentről látszik.
        const Passage *entry = &gates[inner_gate(x, z)];
        x = entry->x;
        z = entry->z;
        tx = out_x;
        tz = out_z;
    }
    if (!costs)
        return;
    if (indoor(tz))
    {
        const Passage *entry = &gates[inner_gate(tx, tz)];
        tx = entry->x;
        tz = entry->z;
    }
    if (tx != goal_x || tz != goal_z)
        begin(tx, tz, 1);
    int mine = (unsigned)x < W && (unsigned)z < D ? far[z * W + x] : UNSEEN;
    if (running && (mine == UNSEEN || level < mine + SLACK))
        spread(BUDGET - (BUDGET - LEAST) * load_ease() / 31);
    else if (!running && mine == UNSEEN && ring < 25)
        begin(tx, tz, ring + 6); // Zárt üregben van a cél: nagyobb körből újra
}

void route_stop(void)
{
    goal_x = -1;
    running = false;
}

static int distance_at(int x, int z, bool inside)
{
    if (inside)
    {
        int a = x - room.x, b = z - room.z;
        return (unsigned)a < (unsigned)room.w && (unsigned)b < (unsigned)room.h && a < ROOM && b < ROOM
               && room_far[b * ROOM + a] != 255 ? room_far[b * ROOM + a] : UNSEEN;
    }
    return (unsigned)x < W && (unsigned)z < D ? far[z * W + x] : UNSEEN;
}

int route_trace(int x, int z, RoutePoint *out, int max)
{
    bool inside = indoor(z);
    used = NULL;
    if (!inside && (!costs || goal_x < 0))
        return 0;
    // Fal tövéből, nyeregből a legközelebbi járható mezőről indul.
    int now = distance_at(x, z, inside), from_x = x, from_z = z;
    for (int reach = 1; reach <= 3 && now == UNSEEN; reach++)
        for (int dz = -reach; dz <= reach; dz++)
            for (int dx = -reach; dx <= reach; dx++)
                if (distance_at(from_x + dx, from_z + dz, inside) < now)
                {
                    x = from_x + dx;
                    z = from_z + dz;
                    now = distance_at(x, z, inside);
                }
    if (now == UNSEEN)
        return 0;
    int n = 0;
    bool jumped = false;
    while (n < max)
    {
        out[n++] = (RoutePoint){ x, z, jumped };
        jumped = false;
        int best = now, best_x = x, best_z = z;
        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++)
            {
                int d = distance_at(x + dx, z + dz, inside);
                // Sarkon átlósan csak akkor, ha mindkét oldala szabad.
                if (d < best && (!dx || !dz || (distance_at(x + dx, z, inside) != UNSEEN
                                                && distance_at(x, z + dz, inside) != UNSEEN)))
                {
                    best = d;
                    best_x = x + dx;
                    best_z = z + dz;
                }
            }
        for (int i = 0; i < link_count && !inside; i++)
            if (links[i]->x == x && links[i]->z == z && distance_at(links[i]->tx, links[i]->tz, false) + HOP <= now)
            {
                best = distance_at(links[i]->tx, links[i]->tz, false);
                best_x = links[i]->tx;
                best_z = links[i]->tz;
                jumped = true;
                if (!used)
                    used = links[i];
            }
        if (best >= now)
            break;
        now = best;
        x = best_x;
        z = best_z;
    }
    return n;
}

const Passage *route_gate(void) { return used; }
