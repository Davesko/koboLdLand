#include "escape.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "bridges.h"
#include "fx.h"
#include "regions.h"
#include "slope.h"
#include "world.h"

enum
{
    AWAY = 40,              // Aki ennyi mezőre eljut, az nincs csapdában
    SIDE = 2 * (2 * AWAY + 4), // A keresés rácsa, fél mezőnként
    STRIP = 64, MARGIN = AWAY + 4, WORKERS = 8,
    FOUND = 200,            // Csíkonként legfeljebb ennyi csapda
};

typedef struct { int32_t x, z, y; bool swim; int from; } Walker;

static Walker states[SIDE * SIDE];
static int next_in[SIDE * SIDE], heads[AWAY * 2 + 4]; // Távolság szerinti vermek: a messzebbi megy előbb
static uint32_t seen[SIDE][SIDE], epoch;
static uint8_t *known; // Fél mezőnként: 1 innen ki lehet jutni, 2 ez csapda
static int known_z;
static bool (*clear)(int x, int z, int from_x, int from_z);

static void need(int32_t x, int32_t z)
{
    for (int k = 0; k < 4; k++)
        if (!world_chunk((x + (k & 1 ? FX(2) : -FX(2))) >> 15, (z + (k & 2 ? FX(2) : -FX(2))) >> 15))
        {
            while (world_stream(x, z, WORLD_ALL)) { }
            return;
        }
}

static uint8_t *known_at(int32_t x, int32_t z)
{
    static uint8_t outside;
    int a = x >> 11, b = (z >> 11) - known_z;
    if (a < 0 || b < 0 || a >= REGION_WIDTH * 2 || b >= (STRIP + 2 * MARGIN) * 2)
        return outside = 0, &outside;
    return &known[b * REGION_WIDTH * 2 + a];
}

static void run(Walker *w, int way)
{
    // Tizenkét irány, 30 fokonként
    static const int16_t wave[12] = { 0, 2048, 3547, 4096, 3547, 2048, 0, -2048, -3547, -4096, -3547, -2048 };
    int dx = wave[way], dz = wave[(way + 3) % 12];
    for (int f = w->swim ? 11 : 7; f; f--)
    {
        int32_t from_x = w->x, from_z = w->z;
        int speed = w->swim ? 200 : 340;
        w->x += fx_mul(dx, speed);
        w->z += fx_mul(dz, speed);
        world_walk(&w->x, &w->z, from_x, from_z, FX(0.25));
        if (!w->swim)
        {
            bridges_hold(&w->x, &w->z, from_x, from_z, w->y);
            slope_hold(&w->x, &w->z, from_x, from_z, w->y);
        }
        int32_t ground = world_floor(w->x, w->z, w->y);
        w->swim = ground < SWIM_Y;
        w->y = w->swim ? SWIM_Y : ground;
        if (*known_at(w->x, w->z) == 1)
            return;
    }
}

static bool escaped(const Walker *w)
{
    return *known_at(w->x, w->z) == 1 || (world_ground(w->x >> 12, w->z >> 12) == GROUND_PATH && !baked_pit(w->x >> 12, w->z >> 12));
}

// Visszaadja, hány állapotot talált. 0: kijutott.
static int search(int32_t x, int32_t z)
{
    int count = 1, top = 0;
    epoch++;
    memset(heads, -1, sizeof(heads));
    int32_t ground = world_height(x, z);
    states[0] = (Walker){ x, z, ground < SWIM_Y ? SWIM_Y : ground, ground < SWIM_Y, -1 };
    if (escaped(&states[0]))
        return 0;
    next_in[0] = -1;
    heads[0] = 0;
    while (top >= 0)
    {
        int at = heads[top];
        if (at < 0)
        {
            top--;
            continue;
        }
        heads[top] = next_in[at];
        for (int way = 0; way < 12; way++)
        {
            Walker w = states[at];
            need(w.x, w.z);
            run(&w, (way + 7) % 12); // Előbb arra, amerről a már ismert mezők vannak
            w.from = at;
            int32_t dx = abs(w.x - x), dz = abs(w.z - z);
            int far = (dx > dz ? dx : dz) >> 11;
            if (far >= AWAY * 2 || escaped(&w))
            {
                *known_at(w.x, w.z) = 1;
                for (int k = at; k >= 0; k = states[k].from)
                    *known_at(states[k].x, states[k].z) = 1;
                return 0;
            }
            uint32_t *mark = &seen[((w.z - z) >> 11) + SIDE / 2][((w.x - x) >> 11) + SIDE / 2];
            if (*mark == epoch || count == SIDE * SIDE)
                continue;
            *mark = epoch;
            states[count] = w;
            next_in[count] = heads[far];
            heads[far] = count++;
            top = far > top ? far : top;
        }
    }
    return count;
}

static bool in_pit(const Pit *p, int x, int z) { return x >= p->x && x < p->x + p->w && z >= p->z && z < p->z + p->h; }

static int strip(int from_z, Pit *out, bool (*visited)(int x, int z))
{
    int count = 0;
    known_z = (from_z - MARGIN) * 2;
    known = calloc((STRIP + 2 * MARGIN) * 2, REGION_WIDTH * 2);
    for (int z = from_z; z < from_z + STRIP && z < OUTDOOR_DEPTH; z++)
        for (int x = 0; x < REGION_WIDTH; x++)
        {
            if (!visited(x, z))
                continue;
            bool told = false; // Egy már talált csapdában van
            for (int i = 0; i < count && !told; i++)
                told = in_pit(&out[i], x, z);
            if (told)
                continue;
            int32_t px = x * FX_ONE + FX(0.5), pz = z * FX_ONE + FX(0.5);
            if (*known_at(px, pz))
                continue;
            static const int8_t back[4][2] = { { -1, 0 }, { 0, -1 }, { -1, -1 }, { 1, -1 } };
            bool near = false;
            for (int k = 0; k < 4 && !near; k++)
                near = *known_at(px + back[k][0] * FX_ONE, pz + back[k][1] * FX_ONE) == 1 && clear(x, z, x + back[k][0], z + back[k][1]);
            if (near)
            {
                *known_at(px, pz) = 1;
                continue;
            }
            need(px, pz);
            if (world_height(px, pz) < SWIM_Y || !world_free(px, pz, FX(0.25)))
                continue;
            int size = search(px, pz);
            if (!size)
                continue;
            int low_x = x, low_z = z, high_x = x, high_z = z;
            for (int i = 0; i < size; i++)
            {
                int a = states[i].x >> 12, b = states[i].z >> 12;
                *known_at(states[i].x, states[i].z) = 2;
                low_x = a < low_x ? a : low_x;
                low_z = b < low_z ? b : low_z;
                high_x = a > high_x ? a : high_x;
                high_z = b > high_z ? b : high_z;
            }
            if (count == FOUND)
            {
                fprintf(stderr, "Túl sok csapda: %d %d\n", x, z);
                exit(1);
            }
            out[count++] = (Pit){ low_x - 1, low_z - 1, high_x - low_x + 3, high_z - low_z + 3 };
        }
    free(known);
    return count;
}

static const Pit *fresh; // A második körtől csak ezeket nézi újra
static int fresh_count;

static bool in_fresh(int x, int z)
{
    for (int i = 0; i < fresh_count; i++)
        if (in_pit(&fresh[i], x, z))
            return true;
    return false;
}

// Egy kör: minden csík csapdái sorban az all-ba.
static int round_all(Pit *all, bool (*starts)(int x, int z))
{
    typedef struct { int count; Pit pits[FOUND]; } Result;
    int strips = (OUTDOOR_DEPTH + STRIP - 1) / STRIP, total = 0;
    size_t size = strips * sizeof(Result) + sizeof(int);
    Result *results = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    if (getenv("GODROK"))
        printf("kör %ld\n", (long)time(NULL));
    if (results == MAP_FAILED)
        exit(1);
    int *turn = (int *)&results[strips];
    fflush(NULL);
    for (int w = 0; w < WORKERS; w++)
        if (!fork())
        {
            for (int s; (s = __sync_fetch_and_add(turn, 1)) < strips;)
                results[s].count = strip(s * STRIP, results[s].pits, starts);
            _exit(0);
        }
    for (int w = 0, status; w < WORKERS; w++)
        if (wait(&status) < 0 || status)
        {
            fprintf(stderr, "A csapdakeresés elakadt\n");
            exit(1);
        }
    for (int s = 0; s < strips; s++)
        for (int i = 0; i < results[s].count; i++)
        {
            Pit p = results[s].pits[i];
            bool inside = false; // Két csík ugyanazt is megtalálhatja
            for (int k = 0; k < total; k++)
                inside |= in_pit(&all[k], p.x, p.z) && in_pit(&all[k], p.x + p.w - 1, p.z + p.h - 1);
            if (!inside && total < PIT_MAX)
                all[total++] = p;
        }
    munmap(results, size);
    return total;
}

static bool touch(const Pit *a, const Pit *b)
{
    return a->x < b->x + b->w && b->x < a->x + a->w && a->z < b->z + b->h && b->z < a->z + a->h;
}

int escape_find(Pit *pits, int total, bool (*visited)(int x, int z), bool (*easy)(int x, int z, int from_x, int from_z))
{
    clear = easy;
    enum { ROUNDS = 10 };
    static Pit found[PIT_MAX];
    int from = total, count = round_all(found, visited);
    if (total + count > PIT_MAX)
    {
        fprintf(stderr, "Nem fér el %d csapda\n", count);
        exit(1);
    }
    memcpy(&pits[total], found, count * sizeof(Pit));
    total += count;
    // Ahonnan így sincs kiút, ott a gödör széle még a falon van: egyre nagyobb.
    for (int round = 0; count && round < ROUNDS; round++)
    {
        fresh = &pits[from];
        fresh_count = total - from;
        count = round_all(found, in_fresh);
        for (int i = from; i < total; i++)
        {
            Pit *p = &pits[i];
            bool still = false;
            for (int k = 0; k < count; k++)
                still |= touch(&found[k], p);
            if (still && round < ROUNDS - 1 && p->w < 250 && p->h < 250)
                *p = (Pit){ p->x - 1, p->z - 1, p->w + 2, p->h + 2 };
        }
    }
    // Ami így is zárva maradt, azt tárgyak veszik körül: oda bejutni sem lehet, nem gödör.
    int kept = from;
    for (int i = from; i < total; i++)
    {
        bool still = false;
        for (int k = 0; k < count; k++)
            still |= touch(&found[k], &pits[i]);
        if (!still)
            pits[kept++] = pits[i];
    }
    memset(&pits[kept], 0, (total - kept) * sizeof(Pit));
    total = kept;
    for (int i = from; i < total && getenv("GODROK"); i++)
        printf("csapda %d %d %dx%d\n", pits[i].x, pits[i].z, pits[i].w, pits[i].h);
    return total - from;
}
