#include "walk.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "bridges.h"
#include "escape.h"
#include "fx.h"
#include "regions.h"
#include "world.h"

// Fél mezős rács. OPEN: elfér rajta a kobold. STEEP_AT: innen csak lefelé visz út.
enum { OPEN = 1, STEEP_AT = 2, THERE = 4, BACK = 8, IN_PIT = 16, SEEN = 32, ROADWAY = 64, RAIL = 128 }; // RAIL: korlát vagy szűk rés, arra ne vezessen út
enum { WINDOW = 64, WORKERS = 6, HOP = FX(0.7), STEP_UP = FX(0.3), HOP_FAR = 4 };

static int width, depth;
static int32_t *height;
static uint8_t *flags;
static uint16_t *room;
static uint32_t *queue;

static size_t index_of(int x, int z) { return (size_t)z * width + x; }

// A partra mindig ki lehet mászni, lásd slope.c.
static bool shore(int x, int z)
{
    for (int i = 0; i < 9; i++)
    {
        GroundId g = world_ground(x + i % 3 - 1, z + i / 3 - 1);
        if (g == GROUND_WATER || g == GROUND_BRIDGE)
            return true;
    }
    return false;
}

static void survey(int from_x, int from_z)
{
    world_stream((from_x + WINDOW / 2) * FX_ONE, (from_z + WINDOW / 2) * FX_ONE, WORLD_ALL);
    for (int z = from_z; z < from_z + WINDOW && z < depth / 2; z++)
        for (int x = from_x; x < from_x + WINDOW && x < width / 2; x++)
        {
            Area a = area_at(x, z);
            if (!indoor(z) && (x <= a.x || z <= a.z || x >= a.x + a.w - 1 || z >= a.z + a.h - 1))
                continue;
            if (world_prop(x, z) == PROP_CAVE_WALL) // A vastag fal belsejében a kitolás tévedhet
                continue;
            GroundId ground = world_ground(x, z);
            bool flat = indoor(z) || shore(x, z), road = ground == GROUND_PATH || ground == GROUND_BRIDGE;
            for (int k = 0; k < 4; k++)
            {
                int32_t wx = x * FX_ONE + FX(0.25) + (k & 1) * FX(0.5), wz = z * FX_ONE + FX(0.25) + (k >> 1) * FX(0.5), dx, dz;
                size_t i = index_of(x * 2 + (k & 1), z * 2 + (k >> 1));
                height[i] = world_height(wx, wz);
                room[i] = a.x / 8 + a.z / 8 * 37;
                flags[i] = (road ? ROADWAY : 0) | (bridges_rail(wx, wz) || !world_free(wx, wz, FX(0.28)) ? RAIL : 0) | (world_free(wx, wz, FX(0.25)) ? OPEN : 0) | (!flat && world_downhill(wx, wz, &dx, &dz) > STEEP ? STEEP_AT : 0);
            }
        }
}

static bool step(size_t from, size_t to)
{
    if (!(flags[from] & OPEN) || !(flags[to] & OPEN) || room[from] != room[to])
        return false;
    if (flags[from] & IN_PIT)
        return true;
    if (flags[from] & STEEP_AT)
        return height[to] <= height[from];
    return !(flags[to] & STEEP_AT) || height[to] <= height[from] + STEP_UP;
}

// Ugrás egyenesen: sík helyről sík helyre, ha közben semmi nem áll ki a talpa fölé.
static bool hop(size_t from, size_t to, int far)
{
    if ((flags[from] | flags[to]) & STEEP_AT || room[from] != room[to] || !(flags[from] & OPEN))
        return false;
    ptrdiff_t way = ((ptrdiff_t)to - (ptrdiff_t)from) / far;
    for (int i = 1; i <= far; i++)
        if (!(flags[from + way * i] & OPEN) || height[from + way * i] > height[from] + HOP)
            return false;
    return true;
}

static size_t beside(int x, int z, uint8_t mark, int reach)
{
    for (int r = 0; r <= reach; r++)
        for (int b = z * 2 - r; b <= z * 2 + 1 + r; b++)
            for (int a = x * 2 - r; a <= x * 2 + 1 + r; a++)
                if (a >= 0 && b >= 0 && a < width && b < depth && (flags[index_of(a, b)] & mark) == mark)
                    return index_of(a, b);
    return 0;
}

static void flood(size_t start, uint8_t mark)
{
    bool back = mark == BACK;
    size_t head = 0, tail = 0;
    bool *passed = calloc(gate_count, sizeof(bool));
    queue[tail++] = start;
    flags[start] |= mark;
    for (bool more = true; more;)
    {
        while (head < tail)
        {
            size_t at = queue[head++];
            int x = at % width, z = at / width;
            for (int k = 0; k < 9 * HOP_FAR; k++)
            {
                int far = k / 9 + 1, dx = k % 9 % 3 - 1, dz = k % 9 / 3 - 1, a = x + dx * far, b = z + dz * far;
                if ((!dx && !dz) || a < 0 || b < 0 || a >= width || b >= depth)
                    continue;
                size_t to = index_of(a, b);
                if (flags[to] & mark)
                    continue;
                if (back && far > 1) // Kifelé ugrás nélkül is kell út: a peremen egy ugrást könnyű elvéteni
                    continue;
                if (far == 1 ? !(back ? step(to, at) : step(at, to)) : !hop(at, to, far))
                    continue;
                flags[to] |= mark;
                queue[tail++] = to;
            }
        }
        more = false;
        for (int i = 0; i < gate_count; i++)
        {
            const Passage *g = &gates[i];
            if (passed[i] || !(back ? beside(g->tx, g->tz, mark, 3) : beside(g->x, g->z, mark, 3)))
                continue;
            passed[i] = true;
            size_t to = back ? beside(g->x, g->z, OPEN, 3) : beside(g->tx, g->tz, OPEN, 3);
            if (!to || flags[to] & mark)
                continue;
            flags[to] |= mark;
            queue[tail++] = to;
            more = true;
        }
    }
    free(passed);
}

static void *shared(size_t size)
{
    void *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    if (p != MAP_FAILED)
        return p;
    fprintf(stderr, "Nincs elég memória a bejáráshoz\n");
    exit(1);
}

static void dig(const Pit *p)
{
    for (int z = p->z * 2; z < (p->z + p->h) * 2; z++)
        for (int x = p->x * 2; x < (p->x + p->w) * 2; x++)
            flags[index_of(x, z)] |= IN_PIT;
}

// Összefüggő foltok, ahova be lehet jutni, de ki nem. Pár pontnyi repedés nem számít:
// a kobold teste át sem fér oda.
static int find_pits(Pit *pits, int total)
{
    enum { CRACK = 4 };
    int from = total;
    for (size_t i = 0; i < (size_t)width * depth; i++)
    {
        if ((flags[i] & (THERE | BACK | SEEN)) != THERE)
            continue;
        size_t head = 0, tail = 0;
        int low_x = width, low_z = depth, high_x = 0, high_z = 0;
        queue[tail++] = i;
        flags[i] |= SEEN;
        while (head < tail)
        {
            int x = queue[head] % width, z = queue[head] / width;
            head++;
            low_x = x < low_x ? x : low_x;
            low_z = z < low_z ? z : low_z;
            high_x = x > high_x ? x : high_x;
            high_z = z > high_z ? z : high_z;
            for (int k = 0; k < 9; k++)
            {
                int a = x + k % 3 - 1, b = z + k / 3 - 1;
                if (a < 0 || b < 0 || a >= width || b >= depth || (flags[index_of(a, b)] & (THERE | BACK | SEEN)) != THERE)
                    continue;
                flags[index_of(a, b)] |= SEEN;
                queue[tail++] = index_of(a, b);
            }
        }
        if (tail < CRACK)
            continue;
        Pit p = { low_x / 2, low_z / 2, high_x / 2 - low_x / 2 + 1, high_z / 2 - low_z / 2 + 1 };
        if (total == PIT_MAX || high_x / 2 - low_x / 2 >= 255 || high_z / 2 - low_z / 2 >= 255)
        {
            fprintf(stderr, "Nem fér el a gödör: %d %d, %d. darab\n", p.x, p.z, total);
            exit(1);
        }
        if (getenv("GODROK"))
            printf("gödör %d %d %dx%d, %zu pont\n", p.x, p.z, p.w, p.h, tail);
        pits[total++] = p;
    }
    for (int i = from; i < total; i++)
        dig(&pits[i]);
    return total - from;
}

static bool visited(int x, int z)
{
    // Minden csapdát fal vagy tárgy határol: elég az ilyenek mellől indulni.
    bool there = false, edge = false;
    if (indoor(z) || x < 2 || z < 2 || x * 2 + 4 > width)
        return false;
    for (int k = 0; k < 36; k++)
    {
        int a = k % 6 - 2, b = k / 6 - 2;
        uint8_t f = flags[index_of(x * 2 + a, z * 2 + b)];
        edge |= !(f & OPEN) || f & STEEP_AT;
        there |= (a | b) >> 1 == 0 && f & THERE;
    }
    return there && edge;
}

// A két mező fél mezős pontjai mind szabadok és laposak: ott az igazi mozgás sem akadhat el.
static bool easy(int x, int z, int from_x, int from_z)
{
    int low_x = x < from_x ? x : from_x, low_z = z < from_z ? z : from_z, high_x = x + from_x - low_x, high_z = z + from_z - low_z;
    for (int b = low_z * 2; b < high_z * 2 + 2; b++)
        for (int a = low_x * 2; a < high_x * 2 + 2; a++)
            if ((flags[index_of(a, b)] & (OPEN | STEEP_AT)) != OPEN || abs(height[index_of(a, b)] - height[index_of(low_x * 2, low_z * 2)]) > FX(0.6))
                return false;
    return true;
}

int walk_init(Pit *pits, bool real)
{
    baked_pits_use(pits); // A bejárás közben talált gödör már számít
    width = world_width() * 2;
    depth = world_depth() * 2;
    size_t count = (size_t)width * depth;
    height = shared(count * sizeof(*height));
    room = shared(count * sizeof(*room));
    flags = shared(count);
    queue = shared(count * sizeof(*queue));
    fflush(NULL);
    for (int w = 0; w < WORKERS; w++)
    {
        pid_t child = fork();
        if (child < 0)
            exit(1);
        if (child)
            continue;
        for (int z = 0, row = 0; z < depth / 2; z += WINDOW, row++)
            for (int x = 0; x < width / 2 && row % WORKERS == w; x += WINDOW)
                survey(x, z);
        _exit(0);
    }
    for (int w = 0, status; w < WORKERS; w++)
        if (wait(&status) < 0 || status)
        {
            fprintf(stderr, "A bejárás egyik fele elakadt\n");
            exit(1);
        }
    int32_t x, z;
    world_start(&x, &z);
    size_t start = beside(x >> 12, z >> 12, OPEN, 3);
    int total = 0, found = 0;
    bool checked = !real;
    for (; total < PIT_MAX && pits[total].w; total++)
        dig(&pits[total]);
    for (int fresh = 1; fresh; found += fresh)
    {
        for (size_t i = 0; i < count; i++)
            flags[i] &= ~(THERE | BACK | SEEN);
        flood(start, THERE);
        flood(start, BACK);
        fresh = find_pits(pits, total + found);
        if (!fresh && !checked) // A rács szerint mindenhonnan van kiút. Az igazi mozgással is?
        {
            checked = true;
            fresh = escape_find(pits, total + found, visited, easy);
            for (int i = total + found; i < total + found + fresh; i++)
                dig(&pits[i]);
        }
    }
    return found;
}

bool walk_reach(int x, int z)
{
    return beside(x, z, THERE | BACK, 1);
}

// --- A nagytérkép --------------------------------------------------------------


static bool firm(size_t i) { return (flags[i] & (OPEN | THERE | BACK | RAIL)) == (OPEN | THERE | BACK) && !(flags[i] & STEEP_AT); }

// --- Egy hely környéke ---------------------------------------------------------

enum { NEAR = 160, NEAR_SIDE = 2 * NEAR + 1 }; // Fél mezőben
static int16_t steps[NEAR_SIDE][NEAR_SIDE];
static int near_x, near_z;

static size_t footing(int x, int z)
{
    for (int r = 0; r <= 3; r++)
        for (int b = z * 2 - r; b <= z * 2 + 1 + r; b++)
            for (int a = x * 2 - r; a <= x * 2 + 1 + r; a++)
                if (a >= 0 && b >= 0 && a < width && b < depth && firm(index_of(a, b)))
                    return index_of(a, b);
    return 0;
}

void walk_around(int x, int z)
{
    static int line[NEAR_SIDE * NEAR_SIDE];
    int head = 0, tail = 0;
    size_t start = footing(x, z);
    memset(steps, -1, sizeof(steps));
    near_x = start % width - NEAR;
    near_z = start / width - NEAR;
    if (!start)
        return;
    steps[NEAR][NEAR] = 0;
    line[tail++] = NEAR * NEAR_SIDE + NEAR;
    while (head < tail)
    {
        int at = line[head++], i = at % NEAR_SIDE, j = at / NEAR_SIDE, gx = near_x + i, gz = near_z + j;
        for (int k = 0; k < 9; k++)
        {
            int a = i + k % 3 - 1, b = j + k / 3 - 1, wx = near_x + a, wz = near_z + b;
            if (a < 0 || b < 0 || a >= NEAR_SIDE || b >= NEAR_SIDE || wx < 0 || wz < 0 || wx >= width || wz >= depth || steps[b][a] >= 0)
                continue;
            size_t from = index_of(gx, gz), to = index_of(wx, wz);
            if (!firm(to) || room[from] != room[to] || abs(height[from] - height[to]) > FX(0.6))
                continue;
            if (wx != gx && wz != gz && (!firm(index_of(wx, gz)) || !firm(index_of(gx, wz))))
                continue;
            steps[b][a] = steps[j][i] + 1;
            line[tail++] = b * NEAR_SIDE + a;
        }
    }
}

int walk_steps(int x, int z)
{
    size_t at = footing(x, z);
    int a = (int)(at % width) - near_x, b = (int)(at / width) - near_z;
    return !at || a < 0 || b < 0 || a >= NEAR_SIDE || b >= NEAR_SIDE ? -1 : steps[b][a];
}

bool walk_ledge(int x, int z, int reach)
{
    for (int b = (z - reach) * 2; b <= (z + reach) * 2; b++)
        for (int a = (x - reach) * 2; a <= (x + reach) * 2; a++)
            if (a >= 0 && b >= 0 && a < width && b < depth && flags[index_of(a, b)] & STEEP_AT)
                return true;
    return false;
}

// A mező közepéhez legközelebbi pont, ahol az út megy, vagy ha nincs út, ahol állni lehet.
static size_t heart(int g, int f, bool road)
{
    int x0 = globe_from(f), z0 = globe_from(g), x1 = globe_from(f + 1), z1 = globe_from(g + 1), best = 1 << 30;
    size_t found = 0;
    for (int b = z0; b < z1; b++)
        for (int a = x0; a < x1; a++)
        {
            size_t i = index_of(a, b);
            int dx = 2 * a + 1 - x0 - x1, dz = 2 * b + 1 - z0 - z1, far = dx * dx + dz * dz;
            if (far < best && firm(i) && (!road || flags[i] & ROADWAY))
            {
                best = far;
                found = i;
            }
        }
    return found;
}

// Két szomszédos mező szíve közt oda-vissza járható-e, a környékükön maradva.
static bool joined(size_t from, size_t to)
{
    enum { AROUND = 12, SIDE = 48 };
    int ax = from % width, az = from / width, bx = to % width, bz = to / width;
    int x0 = (ax < bx ? ax : bx) - AROUND, z0 = (az < bz ? az : bz) - AROUND;
    int x1 = (ax > bx ? ax : bx) + AROUND, z1 = (az > bz ? az : bz) + AROUND;
    static uint16_t line[SIDE * SIDE];
    static uint32_t marks[SIDE * SIDE], turn;
    turn++;
    int head = 0, tail = 0;
    line[tail++] = (az - z0) * SIDE + ax - x0;
    marks[line[0]] = turn;
    while (head < tail)
    {
        int at = line[head++], x = x0 + at % SIDE, z = z0 + at / SIDE;
        size_t i = index_of(x, z);
        if (i == to)
            return true;
        for (int k = 0; k < 9; k++)
        {
            int a = x + k % 3 - 1, b = z + k / 3 - 1, next = (b - z0) * SIDE + a - x0;
            if (a < x0 || b < z0 || a > x1 || b > z1 || a < 0 || b < 0 || a >= width || b >= depth || marks[next] == turn)
                continue;
            size_t j = index_of(a, b);
            if (a != x && b != z && (!firm(index_of(a, z)) || !firm(index_of(x, b))))
                continue; // Két tárgy sarka közt nem fér át
            // Meredeket nem érint, ezért a két irány ugyanaz.
            if (!firm(j) || room[i] != room[j] || abs(height[i] - height[j]) > FX(0.6))
                continue;
            marks[next] = turn;
            line[tail++] = next;
        }
    }
    return false;
}

enum { ROAD = 4, CELLS = GLOBE_D * GLOBE_W };
static size_t hearts[CELLS];
static bool roads[CELLS];

void walk_globe(uint8_t globe[GLOBE_D][GLOBE_W], uint32_t tears[TEAR_MAX])
{
    enum { RIGHT = 1, DOWN = 2 };
    uint8_t *links = shared(CELLS);
    for (int i = 0; i < CELLS; i++)
    {
        hearts[i] = heart(i / GLOBE_W, i % GLOBE_W, true);
        if (hearts[i])
            links[i] = ROAD;
        else
            hearts[i] = heart(i / GLOBE_W, i % GLOBE_W, false);
    }
    fflush(NULL);
    for (int w = 0; w < WORKERS; w++)
        if (!fork())
        {
            for (int i = w; i < CELLS; i += WORKERS)
            {
                if (hearts[i] && i % GLOBE_W + 1 < GLOBE_W && hearts[i + 1] && joined(hearts[i], hearts[i + 1]))
                    links[i] |= RIGHT;
                if (hearts[i] && i + GLOBE_W < CELLS && hearts[i + GLOBE_W] && joined(hearts[i], hearts[i + GLOBE_W]))
                    links[i] |= DOWN;
            }
            _exit(0);
        }
    for (int w = 0, status; w < WORKERS; w++)
        if (wait(&status) < 0 || status)
            exit(1);
    // Kezdetben minden mező él, aminek van szíve. Akinek nincs meg az átjárása egy élő
    // szomszédhoz, az kiesik, ha nélküle is összeérnek a szomszédai. Ami kell, az marad, és
    // a szakadás a listába kerül.
    static bool alive[CELLS];
    for (int i = 0; i < CELLS; i++)
        alive[i] = hearts[i] != 0;
    int shut = 0, torn = 0;
    #define JOINED(i, d) (links[(d) == 1 ? (i) - 1 : (d) == 3 ? (i) - GLOBE_W : (i)] & ((d) & 1 ? (d) == 1 ? RIGHT : DOWN : (d) ? DOWN : RIGHT))
    static const int steps[4] = { 1, -1, GLOBE_W, -GLOBE_W };
    for (int round = 0; round < 3; round++)
        for (int i = GLOBE_W + 1; i < CELLS - GLOBE_W - 1; i++)
        {
            int f = i % GLOBE_W, bad = 0;
            if (!alive[i] || links[i] & ROAD || !f || f == GLOBE_W - 1)
                continue;
            int kin[4], count = 0;
            for (int d = 0; d < 4; d++)
            {
                if (alive[i + steps[d]] && !JOINED(i, d))
                    bad++;
                else if (alive[i + steps[d]])
                    kin[count++] = i + steps[d];
            }
            if (!bad)
                continue;
            // A nyolc szomszédon belül körbejárja, hogy nélküle is egyben maradnak-e.
            int seen = count ? 1 << ((kin[0] - i + GLOBE_W + 1) / GLOBE_W * 3 + (kin[0] - i + GLOBE_W + 1) % GLOBE_W) : 0;
            for (int turn = 0; turn < 8; turn++)
                for (int k = 0; k < 9; k++)
                    for (int d = 0; d < 4 && seen >> k & 1; d++)
                    {
                        int a = k % 3 + (d == 0) - (d == 1), b = k / 3 + (d == 2) - (d == 3);
                        int from = i + (k / 3 - 1) * GLOBE_W + k % 3 - 1, to = i + (b - 1) * GLOBE_W + a - 1;
                        if (a >= 0 && b >= 0 && a < 3 && b < 3 && to != i && alive[to] && JOINED(from, d))
                            seen |= 1 << (b * 3 + a);
                    }
            bool needed = false;
            for (int k = 1; k < count; k++)
                needed |= !(seen >> ((kin[k] - i + GLOBE_W + 1) / GLOBE_W * 3 + (kin[k] - i + GLOBE_W + 1) % GLOBE_W) & 1);
            if (needed)
                continue;
            alive[i] = false;
            shut++;
        }
    #undef JOINED
    for (int i = 0; i < CELLS; i++)
    {
        if (alive[i] && i % GLOBE_W + 1 < GLOBE_W && alive[i + 1] && !(links[i] & RIGHT))
            tears[torn++] = i * 2;
        if (alive[i] && i + GLOBE_W < CELLS && alive[i + GLOBE_W] && !(links[i] & DOWN))
            tears[torn++] = i * 2 + 1;
        if (torn > TEAR_MAX - 3)
        {
            fprintf(stderr, "Betelt a szakadások tömbje\n");
            exit(1);
        }
    }
    for (int i = 0; i < CELLS; i++)
    {
        uint8_t *v = &globe[i / GLOBE_W][i % GLOBE_W];
        *v = (*v & ~GLOBE_BLOCKED) | (alive[i] ? 0 : GLOBE_BLOCKED);
        roads[i] = links[i] & ROAD;
        // Az út mezője, akkor is, ha a minta a szélét sem érte
        if (links[i] & ROAD && (*v & GLOBE_GROUND) != GROUND_BRIDGE)
            *v = (*v & ~GLOBE_GROUND) | GROUND_PATH;
    }
    if (getenv("GODROK"))
        for (int i = 0; i < CELLS; i++)
            if (links[i] & ROAD && ((links[i + 1] & ROAD && !(links[i] & RIGHT)) || (links[i + GLOBE_W] & ROAD && !(links[i] & DOWN))))
                printf("szakadt út %d %d\n", globe_middle(i % GLOBE_W), globe_middle(i / GLOBE_W));
    printf("Nagytérkép: %d mező kiesett, %d szakadás marad (%d mező)\n", shut, torn, CELLS);
    munmap(links, CELLS);
}

bool walk_goal(uint8_t globe[GLOBE_D][GLOBE_W], int x, int z)
{
    enum { AROUND = 22, SIDE = 2 * AROUND + 1 };
    static uint32_t marks[SIDE * SIDE], line[SIDE * SIDE], turn;
    int x0 = 2 * x - AROUND, z0 = 2 * z - AROUND, head = 0, tail = 0, far = 1 << 30;
    if (x0 < 0 || z0 < 0 || x0 + SIDE > width || z0 + SIDE > depth)
        return true;
    turn++;
    // A cél melletti legközelebbi hely, ahol állni lehet.
    for (int b = -6; b <= 7; b++)
        for (int a = -6; a <= 7; a++)
            if (a * a + b * b < far && firm(index_of(2 * x + a, 2 * z + b)))
            {
                far = a * a + b * b;
                line[0] = (AROUND + b) * SIDE + AROUND + a;
                tail = 1;
            }
    if (!tail)
        return false;
    marks[line[0]] = turn;
    while (head < tail)
    {
        int at = line[head++], a = at % SIDE, b = at / SIDE;
        size_t i = index_of(x0 + a, z0 + b);
        for (int k = 0; k < 9; k++)
        {
            int c = a + k % 3 - 1, d = b + k / 3 - 1;
            if ((unsigned)c >= SIDE || (unsigned)d >= SIDE || marks[d * SIDE + c] == turn)
                continue;
            size_t j = index_of(x0 + c, z0 + d);
            if (!firm(j) || room[i] != room[j] || abs(height[i] - height[j]) > FX(0.6))
                continue;
            if (a != c && b != d && (!firm(index_of(x0 + c, z0 + b)) || !firm(index_of(x0 + a, z0 + d))))
                continue;
            marks[d * SIDE + c] = turn;
            line[tail++] = d * SIDE + c;
        }
    }
    // A route.c egyre nagyobb négyzetből indul: az első jóig minden rossz kiesik.
    int f = globe_of(x), g = globe_of(z), found = 0;
    static int bad[121];
    int count = 0;
    for (int reach = 1; reach <= 5 && !found; reach += 2)
    {
        count = 0;
        for (int i = 0; i < (2 * reach + 1) * (2 * reach + 1); i++)
        {
            int a = f + i % (2 * reach + 1) - reach, b = g + i / (2 * reach + 1) - reach;
            if ((unsigned)a >= GLOBE_W || (unsigned)b >= GLOBE_D || globe[b][a] & GLOBE_BLOCKED)
                continue;
            size_t heart = hearts[b * GLOBE_W + a];
            int c = (int)(heart % width) - x0, d = (int)(heart / width) - z0;
            if ((unsigned)c < SIDE && (unsigned)d < SIDE && marks[d * SIDE + c] == turn)
                found = 1;
            else if (!roads[b * GLOBE_W + a])
                bad[count++] = b * GLOBE_W + a;
        }
    }
    for (int i = 0; i < count && found; i++)
        globe[bad[i] / GLOBE_W][bad[i] % GLOBE_W] |= GLOBE_BLOCKED;
    return found;
}

static uint8_t seen[CELLS], cut[CELLS];

// A nagytérképen at-ból elérhető mezők, a vége a line-ban lévők száma.
static int gather(uint8_t globe[GLOBE_D][GLOBE_W], int at, uint32_t *line, int mark)
{
    int head = 0, tail = 0;
    #define PUSH(i) do { int n_ = (i); if (!seen[n_] && !(globe[0][n_] & GLOBE_BLOCKED)) { seen[n_] = mark; line[tail++] = n_; } } while (0)
    PUSH(at);
    while (head < tail)
    {
        at = line[head++];
        int f = at % GLOBE_W;
        if (f && !(cut[at - 1] & 1)) PUSH(at - 1);
        if (f + 1 < GLOBE_W && !(cut[at] & 1)) PUSH(at + 1);
        if (at >= GLOBE_W && !(cut[at - GLOBE_W] & 2)) PUSH(at - GLOBE_W);
        if (at + GLOBE_W < CELLS && !(cut[at] & 2)) PUSH(at + GLOBE_W);
        for (int i = 0; i < gate_count; i++)
            if (!indoor(gates[i].z) && !indoor(gates[i].tz) && globe_of(gates[i].z) * GLOBE_W + globe_of(gates[i].x) == at)
                PUSH(globe_of(gates[i].tz) * GLOBE_W + globe_of(gates[i].tx));
    }
    #undef PUSH
    return tail;
}

static bool sideways; // Végső esetben a meredeken oldalazva is

// Lefelé a meredeken is át lehet menni, felfelé nem.
static bool descends(size_t i, size_t j)
{
    if (flags[i] & IN_PIT && flags[j] & OPEN && !(flags[j] & RAIL) && room[i] == room[j])
        return true;
    if ((flags[j] & (OPEN | RAIL)) != OPEN || room[i] != room[j])
        return false;
    if (flags[i] & STEEP_AT && !sideways)
    {
        // A lejtő húzza: legfeljebb 60 fokkal térhet el tőle, mint a trail.c-ben (seek).
        int dx = (int)(j % width) - (int)(i % width), dz = (int)(j / width) - (int)(i / width);
        int64_t down_x = height[i - 1] - height[i + 1], down_z = height[i - width] - height[i + width], along = dx * down_x + dz * down_z;
        if (along < 0 || 4 * along * along < (dx * dx + dz * dz) * (down_x * down_x + down_z * down_z))
            return false;
    }
    if ((flags[i] | flags[j]) & STEEP_AT)
        return height[j] <= height[i];
    return true; // Ami nem meredek, az járható. A partra a legmagasabb peremen is ki lehet mászni.
}

void walk_drops(uint8_t globe[GLOBE_D][GLOBE_W], const uint32_t *tears, uint32_t drops[DROP_MAX][2], int x, int z)
{
    enum { AROUND = 36, SIDE = 2 * AROUND + 1 };
    static uint32_t line[CELLS], cells[CELLS];
    static uint16_t queue[SIDE * SIDE];
    static bool pocket[CELLS];
    int found = 0, lost = 0;
    memset(seen, 0, sizeof(seen));
    memset(cut, 0, sizeof(cut));
    for (const uint32_t *t = tears; *t; t++)
        cut[*t / 2] |= 1 << (*t & 1);
    gather(globe, globe_of(z) * GLOBE_W + globe_of(x), line, 1);
    // Több körben: egy fennsíkról a másikra is le lehet jutni. Az utolsóban már ugrani is szabad.
    for (int round = 0; round < 4; round++)
    {
        lost = 0;
        sideways = round == 3;
        memset(pocket, 0, sizeof(pocket));
        for (int i = 0; i < CELLS; i++)
        {
            if (seen[i] || pocket[i] || globe[0][i] & GLOBE_BLOCKED || !hearts[i])
                continue;
            int n = gather(globe, i, line, 2), best = 1 << 30, from = 0, to = 0;
            memcpy(cells, line, n * sizeof(*line));
            for (int k = 0; k < n; k++)
            {
                seen[cells[k]] = 0;
                pocket[cells[k]] = true;
            }
            for (int k = 0; k < n; k++)
            {
                if (!hearts[cells[k]])
                    continue;
                int cx = hearts[cells[k]] % width - AROUND, cz = hearts[cells[k]] / width - AROUND, head = 0, tail = 0;
                static uint16_t steps[SIDE * SIDE];
                memset(steps, 0, sizeof(steps));
                queue[tail++] = AROUND * SIDE + AROUND;
                steps[queue[0]] = 1;
                while (head < tail && steps[queue[head]] < best)
                {
                    int at = queue[head++], a = cx + at % SIDE, b = cz + at / SIDE;
                    int g = (unsigned)a < (unsigned)width && (unsigned)b < 2 * OUTDOOR_DEPTH ? globe_of(b / 2) * GLOBE_W + globe_of(a / 2) : -1;
                    if (g < 0)
                        continue;
                    if (seen[g] && hearts[g] == index_of(a, b))
                    {
                        best = steps[at];
                        from = cells[k];
                        to = g;
                        break;
                    }
                    for (int w = 0; w < 24 && round == 3; w++)
                    {
                        int far = 2 + w / 8, k8 = w % 8 + (w % 8 > 3), c = a + (k8 % 3 - 1) * far, d = b + (k8 / 3 - 1) * far;
                        int next = (d - cz) * SIDE + c - cx;
                        if (c < cx || d < cz || c >= cx + SIDE || d >= cz + SIDE || c < 0 || d < 0 || c >= width || d >= depth || steps[next]
                            || !hop(index_of(a, b), index_of(c, d), far))
                            continue;
                        steps[next] = steps[at] + 1;
                        queue[tail++] = next;
                    }
                    for (int w = 0; w < 9; w++)
                    {
                        int c = a + w % 3 - 1, d = b + w / 3 - 1, next = (d - cz) * SIDE + c - cx;
                        if (c < cx || d < cz || c >= cx + SIDE || d >= cz + SIDE || c < 0 || d < 0 || c >= width || d >= depth || steps[next])
                            continue;
                        if (c != a && d != b && (!(flags[index_of(c, b)] & OPEN) || !(flags[index_of(a, d)] & OPEN)))
                            continue;
                        if (!descends(index_of(a, b), index_of(c, d)))
                            continue;
                        steps[next] = steps[at] + 1;
                        queue[tail++] = next;
                    }
                }
            }
            if (!to)
            {
                lost += n;
                if (getenv("GODROK") && n > 8)
                    printf("Nincs kijárat: %d mező, %d %d\n", n, globe_middle(i % GLOBE_W), globe_middle(i / GLOBE_W));
                continue;
            }
            if (found == DROP_MAX - 1)
            {
                fprintf(stderr, "Betelt a lecsúszók tömbje\n");
                exit(1);
            }
            drops[found][0] = from;
            drops[found++][1] = to;
            gather(globe, i, line, 1);
        }
    }
    printf("Lecsúszó kijárat: %d, kijárat nélkül %d mező\n", found, lost);
}

enum { TOUR = 45 }; // Ennyi nagytérképi lépésnél (kb. 200 mező) hosszabb kerülőt már érdemes levágni

// A környékbeli rácson hány lépés innen az összes célpont. A near-be a 9x9-es környék olyan
// mezőit gyűjti, amik ennyiből nem érhetők el. A drops is járható, egy irányba.
static int unreached(uint8_t globe[GLOBE_D][GLOBE_W], int at, const uint32_t drops[DROP_MAX][2], int found, int near[81])
{
    enum { R = TOUR, BOX = 2 * R + 1 };
    static uint8_t steps[BOX * BOX];
    static int line[BOX * BOX];
    int f0 = at % GLOBE_W - R, g0 = at / GLOBE_W - R, head = 0, tail = 0, want = 0;
    if (f0 < 0 || g0 < 0 || f0 + BOX > GLOBE_W || g0 + BOX > GLOBE_D)
        return 0;
    for (int k = 0; k < 81; k++)
    {
        int i = at + (k / 9 - 4) * GLOBE_W + k % 9 - 4;
        want += !(globe[0][i] & GLOBE_BLOCKED) && hearts[i];
    }
    memset(steps, 0, sizeof(steps));
    #define TRY(i) do { int i_ = (i), a_ = i_ % GLOBE_W - f0, b_ = i_ / GLOBE_W - g0; \
        if ((unsigned)a_ < BOX && (unsigned)b_ < BOX && !steps[b_ * BOX + a_] && !(globe[0][i_] & GLOBE_BLOCKED)) { \
            steps[b_ * BOX + a_] = deep + 1; line[tail++] = i_; \
            want -= abs(a_ - R) <= 4 && abs(b_ - R) <= 4 && hearts[i_]; } } while (0)
    int deep = 0;
    TRY(at);
    while (head < tail && want > 0)
    {
        int i = line[head++];
        deep = steps[(i / GLOBE_W - g0) * BOX + i % GLOBE_W - f0];
        if (deep > TOUR)
            break;
        if (!(cut[i - 1] & 1)) TRY(i - 1);
        if (!(cut[i] & 1)) TRY(i + 1);
        if (i >= GLOBE_W && !(cut[i - GLOBE_W] & 2)) TRY(i - GLOBE_W);
        if (i + GLOBE_W < CELLS && !(cut[i] & 2)) TRY(i + GLOBE_W);
        for (int k = 0; k < found; k++)
            if (drops[k][0] == (uint32_t)i)
                TRY(drops[k][1]);
    }
    #undef TRY
    int n = 0;
    for (int k = 0; k < 81 && want > 0; k++)
    {
        int i = at + (k / 9 - 4) * GLOBE_W + k % 9 - 4;
        if (!(globe[0][i] & GLOBE_BLOCKED) && hearts[i] && !steps[(i / GLOBE_W - g0) * BOX + i % GLOBE_W - f0])
            near[n++] = i;
    }
    return n;
}

// Az igazi mozgással, csúszva is, innen melyik elérhetetlennek hitt mező a legközelebbi.
static int slide_to(int at, const int *near, int count)
{
    enum { AROUND = 22, SIDE = 2 * AROUND + 1 }; // Ekkora darabot a nyom (trail.c, descend) is végig tud rajzolni
    static uint16_t queue[SIDE * SIDE];
    static uint8_t known[SIDE * SIDE]; // Hány lépés + 1
    int cx = hearts[at] % width - AROUND, cz = hearts[at] / width - AROUND, head = 0, tail = 0;
    memset(known, 0, sizeof(known));
    queue[tail++] = AROUND * SIDE + AROUND;
    known[queue[0]] = 1;
    while (head < tail)
    {
        int p = queue[head++], a = cx + p % SIDE, b = cz + p / SIDE;
        size_t here = index_of(a, b);
        for (int k = 0; k < count; k++)
            if (hearts[near[k]] == here)
                return near[k];
        if (known[p] > AROUND)
            continue;
        for (int w = 0; w < 9; w++)
        {
            int c = a + w % 3 - 1, d = b + w / 3 - 1, next = (d - cz) * SIDE + c - cx;
            if (c < cx || d < cz || c >= cx + SIDE || d >= cz + SIDE || c < 0 || d < 0 || c >= width || d >= depth || known[next])
                continue;
            if (c != a && d != b && (!(flags[index_of(c, b)] & OPEN) || !(flags[index_of(a, d)] & OPEN)))
                continue;
            // Két meredek sarok közt nem fér át (lásd trail.c, seek)
            if (c != a && d != b && !((flags[here] | flags[index_of(c, d)]) & STEEP_AT) && (flags[index_of(c, b)] | flags[index_of(a, d)]) & STEEP_AT)
                continue;
            if (!descends(here, index_of(c, d)))
                continue;
            known[next] = known[p] + 1;
            queue[tail++] = next;
        }
    }
    return 0;
}

// Ahonnan van közeli kiút, csak nem oda-vissza járható: a tengerből egy meredek parton át, vagy
// egy sziklapárkányról lefelé. Enélkül a nyom több száz mezőt kerülne.
int walk_shortcuts(uint8_t globe[GLOBE_D][GLOBE_W], uint32_t drops[DROP_MAX][2])
{
    sideways = false;
    int found = 0, before, *hits = shared(CELLS * sizeof(int));
    while (drops[found][1])
        found++;
    before = found;
    fflush(NULL);
    for (int w = 0; w < WORKERS; w++)
        if (!fork())
        {
            int near[81];
            for (int i = w; i < CELLS; i += WORKERS)
                if (hearts[i] && !(globe[0][i] & GLOBE_BLOCKED) && !indoor(globe_middle(i / GLOBE_W)))
                {
                    int n = unreached(globe, i, (const uint32_t (*)[2])drops, found, near);
                    hits[i] = n ? slide_to(i, near, n) : 0;
                }
            _exit(0);
        }
    for (int w = 0, status; w < WORKERS; w++)
        if (wait(&status) < 0 || status)
            exit(1);
    int all = 0;
    for (int i = 0; i < CELLS; i++)
    {
        int near[81], n;
        if (!hits[i])
            continue;
        all++;
        if (!(n = unreached(globe, i, (const uint32_t (*)[2])drops, found, near)) || !(n = slide_to(i, near, n)))
            continue;
        if (found == DROP_MAX - 1)
        {
            fprintf(stderr, "Betelt a lecsúszók tömbje\n");
            exit(1);
        }
        drops[found][0] = i;
        drops[found++][1] = n;
    }
    printf("Levágott kerülő: %d (%d mezőről)\n", found - before, all);
    munmap(hits, CELLS * sizeof(int));
    return found;
}

int walk_linked(uint8_t globe[GLOBE_D][GLOBE_W], const uint32_t *tears, int x, int z, int tx, int tz)
{
    // Az x, z-ből elérhető mezők száma egyszer, utána csak a célt nézi.
    static uint32_t line[CELLS];
    static int known;
    if (!known)
    {
        for (const uint32_t *t = tears; *t; t++)
            cut[*t / 2] |= 1 << (*t & 1);
        known = gather(globe, globe_of(z) * GLOBE_W + globe_of(x), line, 1);
    }
    // Ugyanaz a kör, amiből a route.c indul.
    int f = globe_of(tx), g = globe_of(tz);
    for (int reach = 1; reach <= 5; reach += 2)
    {
        int any = 0, good = 0;
        for (int i = 0; i < (2 * reach + 1) * (2 * reach + 1); i++)
        {
            int a = f + i % (2 * reach + 1) - reach, b = g + i / (2 * reach + 1) - reach;
            if ((unsigned)a >= GLOBE_W || (unsigned)b >= GLOBE_D || globe[b][a] & GLOBE_BLOCKED)
                continue;
            any = 1;
            good |= seen[b * GLOBE_W + a];
        }
        if (any)
            return good ? known : 0;
    }
    return 0;
}
