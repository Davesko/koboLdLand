#include "walk.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "escape.h"
#include "fx.h"
#include "regions.h"
#include "world.h"

// Fél mezős rács. OPEN: elfér rajta a kobold. STEEP_AT: innen csak lefelé visz út.
enum { OPEN = 1, STEEP_AT = 2, THERE = 4, BACK = 8, IN_PIT = 16, SEEN = 32 };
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
            bool flat = indoor(z) || shore(x, z);
            for (int k = 0; k < 4; k++)
            {
                int32_t wx = x * FX_ONE + FX(0.25) + (k & 1) * FX(0.5), wz = z * FX_ONE + FX(0.25) + (k >> 1) * FX(0.5), dx, dz;
                size_t i = index_of(x * 2 + (k & 1), z * 2 + (k >> 1));
                height[i] = world_height(wx, wz);
                room[i] = a.x / 8 + a.z / 8 * 37;
                flags[i] = (world_free(wx, wz, FX(0.25)) ? OPEN : 0) | (!flat && world_downhill(wx, wz, &dx, &dz) > STEEP ? STEEP_AT : 0);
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
