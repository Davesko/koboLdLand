#include "route.h"

#include <stdlib.h>
#include <string.h>

#include "baked.h"
#include "load.h"
#include "world.h"

#define W       GLOBE_W
#define D       GLOBE_D
#define CELLS   (W * D)
#define UNSEEN  0xffff
#define BUCKETS 16   // Több, mint a legdrágább lépés
#define WAVE    3000 // Egy költségen legfeljebb ennyi mező vár
#define HOP     10   // Egy kapu ára
#define SLACK   300  // Ennyivel árad túl a játékoson, hogy letérve is legyen út
#define BUDGET  700  // Mező képkockánként
#define LEAST   250  // Ugyanez, ha a gép nem bírja a tempót
#define LINKS   ROUTE_LINKS
#define ROOM    24
#define ARRIVAL 128  // A costs bitje: ide kapu vezet
#define TORN_X  64   // A jobb szomszédjába nincs átjárás
#define TORN_Z  32   // Az alsóba sincs
#define PRICE   15   // A többi bit az ára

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

// A világ kicsinyített képén (baked.h) keres: egy lépés 4,5 mező.
static int step_cost(int cell)
{
    if (cell & GLOBE_BLOCKED)
        return 0;
    switch (cell & GLOBE_GROUND)
    {
        case GROUND_PATH: case GROUND_BRIDGE: return 1;
        case GROUND_WATER: return 14;
        case GROUND_LAVA: return 15;
        default: return cell & GLOBE_WOOD ? 12 : 10; // Ami nem út, az csak a végén kell
    }
}

static int spot(int x, int z) { return globe_of(z) * W + globe_of(x); }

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
    const uint8_t *globe = baked()->globe[0];
    for (int i = 0; i < CELLS; i++)
        costs[i] = step_cost(globe[i]);
    for (const uint32_t *t = baked()->tears; *t; t++)
        costs[*t / 2] |= *t & 1 ? TORN_Z : TORN_X;
    link_count = 0;
    for (int i = 0; i < gate_count && link_count < LINKS; i++)
    {
        const Passage *g = &gates[i];
        if (indoor(g->z) || indoor(g->tz))
            continue;
        links[link_count++] = g;
        // Mindkét vége járható, akkor is, ha a kapu tövében áll.
        if (!costs[spot(g->x, g->z)])
            costs[spot(g->x, g->z)] = 3;
        if (!costs[spot(g->tx, g->tz)])
            costs[spot(g->tx, g->tz)] = 3;
        costs[spot(g->tx, g->tz)] |= ARRIVAL;
    }
    for (int i = 0; i < DROP_MAX && baked()->drops[i][1]; i++)
        costs[baked()->drops[i][1]] |= ARRIVAL;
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

static bool wide; // Nem áll meg a játékosnál, a teljes térképet bejárja

static void begin(int tx, int tz, int from)
{
    wide = false;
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
        int cost = level + (costs[at] & PRICE);
        if (x > 0 && !(costs[at - 1] & TORN_X)) visit(x - 1, z, cost);
        if (x < W - 1 && !(costs[at] & TORN_X)) visit(x + 1, z, cost);
        if (z > 0 && !(costs[at - W] & TORN_Z)) visit(x, z - 1, cost);
        if (z < D - 1 && !(costs[at] & TORN_Z)) visit(x, z + 1, cost);
        if (costs[at] & ARRIVAL)
            for (int i = 0; i < link_count; i++)
                if (spot(links[i]->tx, links[i]->tz) == at)
                    visit(globe_of(links[i]->x), globe_of(links[i]->z), level + HOP);
        for (int i = 0; costs[at] & ARRIVAL && i < DROP_MAX && baked()->drops[i][1]; i++)
            if (baked()->drops[i][1] == (uint32_t)at)
                visit(baked()->drops[i][0] % W, baked()->drops[i][0] / W, level + HOP);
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

// Mennyire van a céltól a játékos. Ha a kockája zárt (egy szikla tövében áll), a legközelebbi
// járható számít, ugyanúgy, mint a route_trace-ben: nem a cél van elzárva, csak ő áll rossz helyen.
static int far_from(int x, int z)
{
    int best = UNSEEN;
    for (int reach = 0; reach <= 3 && best == UNSEEN; reach++)
        for (int b = z - reach; b <= z + reach; b++)
            for (int a = x - reach; a <= x + reach; a++)
            {
                if ((unsigned)a >= W || (unsigned)b >= D || !costs[b * W + a])
                    continue;
                if (running && far[b * W + a] == UNSEEN)
                    return UNSEEN;
                if (far[b * W + a] < best)
                    best = far[b * W + a];
            }
    return best;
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
        int number = here.z * REGION_WIDTH + here.x;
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
    x = globe_of(x);
    z = globe_of(z);
    tx = globe_of(tx);
    tz = globe_of(tz);
    if (tx != goal_x || tz != goal_z)
        begin(tx, tz, 1);
    int mine = far_from(x, z);
    if (running && (mine == UNSEEN || level < mine + SLACK || wide))
        spread(BUDGET - (BUDGET - LEAST) * load_ease() / 31);
    else if (!running && mine == UNSEEN && ring < 25)
        begin(tx, tz, ring + 6); // Zárt üregben van a cél: nagyobb körből újra
}

bool route_widen(void)
{
    wide = true;
    return running;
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

int route_cost(int x, int z)
{
    int cost = indoor(z) || !costs || goal_x < 0 ? UNSEEN : distance_at(globe_of(x), globe_of(z), false);
    return cost == UNSEEN ? -1 : cost;
}

static int travelled; // A kiolvasott út hossza fél mezőben, az első kapuig

static bool torn(int x, int z, int dx, int dz)
{
    if (dx && dz) // Átlósan bármelyik oldalon szakadás van, inkább kerül
        return torn(x, z, dx, 0) || torn(x, z, 0, dz) || torn(x + dx, z, 0, dz) || torn(x, z + dz, dx, 0);
    return costs[(z - (dz < 0)) * W + x - (dx < 0)] & (dx ? TORN_X : TORN_Z);
}

int route_trace(int x, int z, RoutePoint *out, int max)
{
    travelled = 0;
    bool inside = indoor(z);
    used = NULL;
    if (!inside && (!costs || goal_x < 0))
        return 0;
    if (!inside)
    {
        x = globe_of(x);
        z = globe_of(z);
    }
    // Fal tövéből, nyeregből a legközelebbi járható mezőről indul.
    int now = distance_at(x, z, inside), from_x = x, from_z = z;
    for (int reach = 0; reach <= 3 && now == UNSEEN; reach++)
        for (int dz = -reach; dz <= reach; dz++)
            for (int dx = -reach; dx <= reach; dx++)
            {
                // Járható, csak még nem ért ide az áradás: megvárja, nem indul át a sziklán.
                int a = from_x + dx, b = from_z + dz;
                if (running && !inside && (unsigned)a < W && (unsigned)b < D && costs[b * W + a] && far[b * W + a] == UNSEEN)
                    return 0;
                if (distance_at(from_x + dx, from_z + dz, inside) < now)
                {
                    x = from_x + dx;
                    z = from_z + dz;
                    now = distance_at(x, z, inside);
                }
            }
    if (now == UNSEEN)
        return 0;
    int n = 0;
    bool jumped = false;
    while (n < max)
    {
        if (out)
            out[n] = inside ? (RoutePoint){ x, z, jumped } : (RoutePoint){ globe_middle(x), globe_middle(z), jumped };
        n++;
        jumped = false;
        // A belépés ára is számít: két egyforma messze lévő közül az út a jobb.
        int best = now, best_x = x, best_z = z, cheap = UNSEEN;
        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++)
            {
                int d = distance_at(x + dx, z + dz, inside);
                // Sarkon átlósan csak akkor, ha mindkét oldala szabad.
                if (d >= now || (!inside && torn(x, z, dx, dz)))
                    continue;
                int whole = inside ? d : d + (costs[(z + dz) * W + x + dx] & PRICE);
                if (whole < cheap && (!dx || !dz || (distance_at(x + dx, z, inside) != UNSEEN
                                                && distance_at(x, z + dz, inside) != UNSEEN)))
                {
                    cheap = whole;
                    best = d;
                    best_x = x + dx;
                    best_z = z + dz;
                }
            }
        for (int i = 0; i < link_count && !inside; i++)
            if (spot(links[i]->x, links[i]->z) == z * W + x && far[spot(links[i]->tx, links[i]->tz)] + HOP <= now)
            {
                best = far[spot(links[i]->tx, links[i]->tz)];
                best_x = globe_of(links[i]->tx);
                best_z = globe_of(links[i]->tz);
                jumped = true;
                if (!used)
                    used = links[i];
            }
        for (int i = 0; i < DROP_MAX && !inside && best >= now && baked()->drops[i][1]; i++)
        {
            int from = baked()->drops[i][0], to = baked()->drops[i][1];
            if (from != z * W + x || far[to] >= now)
                continue;
            best = far[to];
            best_x = to % W;
            best_z = to / W;
        }
        if (best >= now)
            break;
        now = best;
        if (!used)
            travelled += (inside ? 2 : 9) * (x != best_x && z != best_z ? 3 : 2) / 2;
        x = best_x;
        z = best_z;
    }
    return n;
}

int route_far(int x, int z)
{
    int n = route_trace(x, z, NULL, CELLS);
    return n ? travelled / 2 + 1 : 0;
}

const Passage *route_gate(void) { return used; }
