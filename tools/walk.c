#include "walk.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "fx.h"
#include "regions.h"
#include "world.h"

// Fél mezős rács. OPEN: elfér rajta a kobold. STEEP_AT: innen csak lefelé visz út.
enum { OPEN = 1, STEEP_AT = 2, THERE = 4, BACK = 8 };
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
            bool flat = indoor(z) || shore(x, z);
            for (int k = 0; k < 4; k++)
            {
                int32_t wx = x * FX_ONE + FX(0.25) + (k & 1) * FX(0.5), wz = z * FX_ONE + FX(0.25) + (k >> 1) * FX(0.5), dx, dz;
                size_t i = index_of(x * 2 + (k & 1), z * 2 + (k >> 1));
                height[i] = world_height(wx, wz);
                room[i] = a.x / 8 + a.z / 8 * 37;
                flags[i] = (world_free(wx, wz, FX(0.22)) ? OPEN : 0) | (!flat && world_downhill(wx, wz, &dx, &dz) > STEEP ? STEEP_AT : 0);
            }
        }
}

static bool step(size_t from, size_t to)
{
    if (!(flags[from] & OPEN) || !(flags[to] & OPEN) || room[from] != room[to])
        return false;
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
                if (far == 1 ? !(back ? step(to, at) : step(at, to)) : !(back ? hop(to, at, far) : hop(at, to, far)))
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

void walk_init(void)
{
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
    flood(start, THERE);
    flood(start, BACK);
}

bool walk_reach(int x, int z)
{
    return beside(x, z, THERE | BACK, 1);
}
