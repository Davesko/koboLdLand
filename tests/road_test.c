// Végigfut minden úton és ösvényen, mindkét irányba, ugrás nélkül. Sehol sem akadhat el,
// és a hidak végén sem ugorhat meg a magasság.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#include "bridges.h"
#include "land.h"
#include "lay.h"
#include "slope.h"
#include "world.h"

#define RUN     340
#define WORKERS 6

typedef struct { int32_t x, z, y; } Walker;

static void load(const Walker *w)
{
    while (world_stream(w->x, w->z, WORLD_ALL)) { }
}

static void go(Walker *w, double tx, double tz)
{
    int32_t from_x = w->x, from_z = w->z;
    double dx = tx * FX_ONE - w->x, dz = tz * FX_ONE - w->z, far = fmax(hypot(dx, dz), 1);
    w->x += lround(dx / far * RUN);
    w->z += lround(dz / far * RUN);
    world_walk(&w->x, &w->z, from_x, from_z, FX(0.25));
    bridges_hold(&w->x, &w->z, from_x, from_z, w->y);
    slope_hold(&w->x, &w->z, from_x, from_z, w->y);
    w->y = world_floor(w->x, w->z, w->y);
}

static double left(const Walker *w, double tx, double tz) { return hypot(w->x / 4096.0 - tx, w->z / 4096.0 - tz); }

// Oda kell érnie. Ha egy lámpás vagy fa áll útban, oldalt megkerüli.
static bool follow(double from[2], double to[2], int *jolts)
{
    Walker w = { from[0] * FX_ONE, from[1] * FX_ONE, 0 };
    load(&w);
    // A rajz széléről egy lépéssel kijjebb indul: a szélén szobor is állhat.
    world_push_out(&w.x, &w.z, FX(0.25));
    w.y = world_height(w.x, w.z);
    // A helyszín szobra, háza a bejáratához közel is állhat: ott elég odáig jutni.
    int u, v;
    double near = land_sheet(lround(to[0] * 2), lround(to[1] * 2), &u, &v) ? 4 : 1;
    double best = left(&w, to[0], to[1]);
    int stuck = 0, limit = best * FX_ONE / RUN * 3 + 200;
    for (int f = 0; f < limit; f++)
    {
        int32_t last = w.y;
        if (f % 60 == 0)
            load(&w);
        double dx = to[0] - w.x / 4096.0, dz = to[1] - w.z / 4096.0, side = stuck < 12 ? 0 : stuck / 40 % 2 ? 3 : -3, far = fmax(hypot(dx, dz), 0.1);
        go(&w, to[0] - dz / far * side, to[1] + dx / far * side);
        if (abs(w.y - last) > FX(0.2) && !(*jolts)++)
            printf("%.1f -> %.1f itt: %.2f %.2f  ", last / 4096.0, w.y / 4096.0, w.x / 4096.0, w.z / 4096.0);
        double now = left(&w, to[0], to[1]);
        if (now < near)
            return true;
        stuck = now < best - 0.02 ? 0 : stuck + 1;
        best = now < best ? now : best;
    }
    return false;
}

int main(void)
{
    world_init();
    int total = lay_gather();
    fflush(NULL);
    for (int k = 0; k < WORKERS; k++)
    {
        if (fork())
            continue;
        int bad = 0;
        for (int i = k; i < total; i += WORKERS)
        {
            double a[2], b[2];
            if (!lay_piece(i, a, b))
                continue;
            for (int back = 0; back < 2; back++)
            {
                int jolts = 0;
                bool there = follow(back ? b : a, back ? a : b, &jolts);
                if (there && !jolts)
                    continue;
                bad++;
                printf("%s: %.0f %.0f -> %.0f %.0f\n", there ? "Zökken" : "Nem járható", back ? b[0] : a[0], back ? b[1] : a[1], back ? a[0] : b[0], back ? a[1] : b[1]);
            }
        }
        // A hidak korlátja megtart, a két vége szabad.
        for (int i = 0; i < bridges_count() && !k; i++)
        {
            const BridgeSpan *s = bridges_span(i);
            for (int way = 0; way < 2; way++)
            {
                double mid = s->length / 8192.0, a[2] = { (s->x + s->ux * mid) / 4096.0, (s->z + s->uz * mid) / 4096.0 };
                Walker w = { a[0] * FX_ONE, a[1] * FX_ONE, 0 };
                load(&w);
                w.y = world_height(w.x, w.z);
                for (int f = 0; f < 90; f++)
                    go(&w, a[0] - s->uz / 4096.0 * (way ? 9 : -9), a[1] + s->ux / 4096.0 * (way ? 9 : -9));
                int32_t along, side;
                if (!bridges_at(w.x, w.z, 0, 0, &along, &side))
                {
                    printf("Leesett a hídról: %.0f %.0f\n", a[0], a[1]);
                    bad++;
                }
            }
        }
        fflush(NULL);
        _exit(bad != 0);
    }
    int failed = 0;
    for (int k = 0, status; k < WORKERS; k++)
        failed += wait(&status) < 0 || status;
    if (!failed)
        printf("Minden út járható: %d szakasz, %d híd\n", total, bridges_count());
    return failed != 0;
}
