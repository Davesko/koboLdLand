// Követi az aranyszínű nyomot minden küldetéshelyig, a játék mozgásával, ugrás nélkül.
// Oda kell érnie, és közben szinte végig úton kell járnia.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "baked.h"
#include "bridges.h"
#include "footing.h"
#include "journal.h"
#include "route.h"
#include "slope.h"
#include "trail.h"
#include "world.h"

#define RUN     340
#define WORKERS 8

typedef struct { int32_t x, z, y; bool swim; } Walker;

static void load(const Walker *w)
{
    while (world_stream(w->x, w->z, WORLD_ALL)) { }
}

static void go(Walker *w, int32_t dx, int32_t dz)
{
    int32_t from_x = w->x, from_z = w->z, far = fx_length(dx, dz), speed = w->swim ? 200 : RUN;
    if (far < 64)
        return;
    w->x += (int64_t)dx * speed / far;
    w->z += (int64_t)dz * speed / far;
    world_walk(&w->x, &w->z, from_x, from_z, FX(0.25));
    if (!w->swim)
    {
        bridges_hold(&w->x, &w->z, from_x, from_z, w->y);
        slope_hold(&w->x, &w->z, from_x, from_z, w->y);
    }
    int32_t ground = world_floor(w->x, w->z, w->y);
    w->swim = ground < SWIM_Y;
    w->y = w->swim ? SWIM_Y : ground;
}

typedef struct { int frames, off, swum; bool gate; } Trip;

static bool follow(int from_x, int from_z, int tx, int tz, Trip *trip, Walker *w)
{
    *w = (Walker){ from_x * FX_ONE + FX_ONE / 2, from_z * FX_ONE + FX_ONE / 2, 0, false };
    memset(trip, 0, sizeof(*trip));
    load(w);
    world_push_out(&w->x, &w->z, FX(0.25));
    w->y = world_height(w->x, w->z);
    trail_reset();
    footing_reset();
    // Az első hívás még az előző célét dobja el.
    route_update(w->x >> 12, w->z >> 12, tx, tz);
    for (int i = 0; i < 4000 && !route_far(w->x >> 12, w->z >> 12); i++)
        route_update(w->x >> 12, w->z >> 12, tx, tz);
    int stuck = 0, limit = route_far(from_x, from_z) * 40 + 3000;
    int32_t best = INT32_MAX, last_x = 0, last_z = 0;
    for (int f = 0; f < limit; f++)
    {
        if (f % 20 == 0)
            load(w);
        route_update(w->x >> 12, w->z >> 12, tx, tz);
        trail_update(w->x, w->z, tx, tz);
        if (!fx_beyond(tx * FX_ONE + FX_ONE / 2 - w->x, tz * FX_ONE + FX_ONE / 2 - w->z, FX(3)))
            return true;
        const Passage *gate = route_gate();
        if (gate && !fx_beyond(gate->x * FX_ONE + FX_ONE / 2 - w->x, gate->z * FX_ONE + FX_ONE / 2 - w->z, FX(3)))
            return trip->gate = true;
        const TrailPoint *p;
        int count = trail_points(&p);
        if (!count)
            continue;
        if (p->x != last_x || p->z != last_z)
        {
            last_x = p->x;
            last_z = p->z;
            best = INT32_MAX;
        }
        int32_t dx = p->x - w->x, dz = p->z - w->z, far = fx_length(dx, dz);
        stuck = far < best - 40 ? 0 : stuck + 1;
        best = far < best ? far : best;
        // Aki megakad egy fában, az oldalt megkerüli.
        int side = stuck < 20 ? 0 : stuck / 45 % 2 ? 1 : -1;
        go(w, dx - side * dz, dz + side * dx);
        GroundId g = world_ground(w->x >> 12, w->z >> 12);
        trip->frames++;
        trip->off += g != GROUND_PATH && g != GROUND_BRIDGE;
        trip->swum += w->swim;
        if (stuck > 500)
            return false;
    }
    return false;
}

static int by_far(const void *a, const void *b) { return ((const int *)a)[0] - ((const int *)b)[0]; }

int main(int count, char **args)
{
    int number = 0, only = count > 1 ? atoi(args[1]) : -1;
    regions_init();
    world_init();
    nodes_init();
    // Ami nem fér be, azt a nyom némán kihagyná, és körbe vinne.
    int open = 0;
    for (int i = 0; i < gate_count; i++)
        open += !indoor(gates[i].z) && !indoor(gates[i].tz);
    printf("%d szabadtéri átjáró, hely: %d\n", open, ROUTE_LINKS);
    if (open > ROUTE_LINKS)
        return 1;
    fflush(NULL);
    int *sum = NULL, pipes[2];
    (void)sum;
    if (pipe(pipes))
        return 1;
    for (int k = 0; k < WORKERS; k++)
    {
        if (fork())
            continue;
        route_init();
        int bad = 0, total[4] = { 0 };
        for (int i = 0; i < quest_count; i++)
        {
            const Quest *q = quest_at(i);
            if (q->kind == Q_TALK || q->kind == Q_RUSH || q->kind >= Q_EVENT || q->hall)
                continue;
            int x, z;
            quest_spot(q, 0, &x, &z);
            // A legközelebbi, de legalább ötven mezőre lévő fogadóktól indul.
            int (*from)[2] = malloc(baked()->rest_count * sizeof(*from)), rests = 0;
            for (int r = 0; r < baked()->rest_count; r++)
            {
                int far = fx_length(baked_rests()[r].x - x, baked_rests()[r].z - z);
                if (far >= 50 && continent(baked_rests()[r].x, baked_rests()[r].z) == continent(x, z))
                {
                    from[rests][0] = far;
                    from[rests++][1] = r;
                }
            }
            qsort(from, rests, sizeof(*from), by_far);
            for (int r = 0; r < 2 && r < rests; r++, number++)
            {
                if (number % WORKERS != k || (only >= 0 && q->id != only))
                    continue;
                const Rest *start = &baked_rests()[from[r][1]];
                Trip trip;
                Walker w;
                bool there = follow(start->x, start->z, x, z, &trip, &w);
                total[0]++;
                total[1] += trip.frames;
                total[2] += trip.off;
                total[3] += trip.swum;
                if (there)
                    continue;
                bad++;
                printf("Elakadt: %d %s, %d %d -> %d %d, itt: %.1f %.1f, hátra %d\n", q->id, q->title, start->x, start->z, x, z,
                       w.x / 4096.0, w.z / 4096.0, route_far(w.x >> 12, w.z >> 12));
                if (only >= 0) // Egyetlen küldetésnél a hátralévő nyomot is kiírja
                {
                    const TrailPoint *p;
                    for (int n = trail_points(&p); n--; p++)
                        printf(" %.1f,%.1f", p->x / 4096.0, p->z / 4096.0);
                    printf("\n");
                }
            }
            free(from);
        }
        fflush(NULL);
        if (write(pipes[1], total, sizeof(total)) != sizeof(total))
            bad = 1;
        _exit(bad != 0);
    }
    int failed = 0, all[4] = { 0 };
    for (int k = 0, status; k < WORKERS; k++)
        failed += wait(&status) < 0 || status;
    close(pipes[1]);
    for (int part[4]; read(pipes[0], part, sizeof(part)) == sizeof(part);)
        for (int i = 0; i < 4; i++)
            all[i] += part[i];
    printf("Küldetésút: %d, úton kívül %d%%, úszva %d%%\n", all[0], all[2] * 100 / (all[1] + 1), all[3] * 100 / (all[1] + 1));
    return failed != 0;
}
