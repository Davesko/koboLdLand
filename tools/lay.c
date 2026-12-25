#include "lay.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "land.h"
#include "regions.h"
#include "ways.h"

// A gyökvonás minden gépen bitre ugyanazt adja, a hypot nem: a world.bin a GitHubon is ugyanaz legyen.
static double distance(double x, double z) { return sqrt(x * x + z * z); }

#define GRADE  0.30 // Emelkedés mezőnként
#define LOWEST 0.45 // Ennyivel mindig a víz fölött
#define CLOSE  10.0 // Ilyen közeli utak egymáshoz is igazodnak
#define SHORTEST 2.5 // Ennél keskenyebb vízen töltés visz át, nem híd

typedef struct { double x, z, natural, low, high; int u, v; bool fixed, wet; int from[4]; int ends; } Knot;
typedef struct { int a, b; double far, grade; } Tie;

static Knot *knots;
static Tie *ties;
static int knot_count, tie_count, ways_total;
static int (*tips)[2]; // Szakaszonként a két vége

static int border(int v, int most) { return v < 0 ? 0 : v > most ? most : v; }

static void sheet(double x, double z, double *u, double *v)
{
    double a = floor(x * 2), b = floor(z * 2), fx = x * 2 - a, fz = z * 2 - b;
    *u = *v = 0;
    for (int k = 0; k < 4; k++)
    {
        int su, sv;
        double w = (k & 1 ? fx : 1 - fx) * (k >> 1 ? fz : 1 - fz);
        land_sheet(border(a + (k & 1), REGION_WIDTH * 2 - 1), border(b + (k >> 1), OUTDOOR_DEPTH * 2 - 1), &su, &sv);
        *u += su * w;
        *v += sv * w;
    }
}

// A gyűrött sík pontja a világban.
static void unfold(int u, int v, double *x, double *z)
{
    *x = u * 4.5 / 256;
    *z = v * 4.5 / 256;
    for (int i = 0; i < 60; i++)
    {
        double a, b;
        sheet(*x, *z, &a, &b);
        if (fabs(u - a) < 1 && fabs(v - b) < 1)
            break;
        *x = fmin(fmax(*x + (u - a) * 4.5 / 256 * 0.7, 0), REGION_WIDTH - 1);
        *z = fmin(fmax(*z + (v - b) * 4.5 / 256 * 0.7, 0), OUTDOOR_DEPTH - 1);
    }
}

// A magasság úgy, ahogy a világ rácsa mutatja: csak a páros sarkok szabadok.
static double ground_at(double x, double z)
{
    double a = floor(x / 2), b = floor(z / 2), fx = x / 2 - a, fz = z / 2 - b, h = 0;
    for (int k = 0; k < 4; k++)
        h += land_height((a + (k & 1)) * 2, (b + (k >> 1)) * 2) / 4096.0 * (k & 1 ? fx : 1 - fx) * (k >> 1 ? fz : 1 - fz);
    return h;
}

static int knot_at(int u, int v, int way)
{
    int i = 0;
    while (i < knot_count && (abs(knots[i].u - u) > 24 || abs(knots[i].v - v) > 24)) // A szakaszok vége kerekítve van
        i++;
    Knot *k = &knots[i];
    if (i == knot_count)
    {
        *k = (Knot){ .u = u, .v = v };
        unfold(u, v, &k->x, &k->z);
        knot_count++;
    }
    if (k->ends < 4)
        k->from[k->ends++] = way;
    return i;
}

static double apart(const Knot *a, const Knot *b) { return distance(a->x - b->x, a->z - b->z); }

int lay_gather(void)
{
    ways_total = ways_count();
    knots = calloc(ways_total * 2, sizeof(*knots));
    ties = calloc(ways_total * 60, sizeof(*ties));
    tips = calloc(ways_total, sizeof(*tips));
    knot_count = tie_count = 0;
    for (int i = 0; i < ways_total; i++)
    {
        WayPiece w = ways_piece(i);
        tips[i][0] = tips[i][1] = -1;
        if (w.kind == WAY_RIVER)
            continue;
        tips[i][0] = knot_at(w.u0, w.v0, i);
        tips[i][1] = knot_at(w.u1, w.v1, i);
        ties[tie_count++] = (Tie){ tips[i][0], tips[i][1], apart(&knots[tips[i][0]], &knots[tips[i][1]]), GRADE };
    }
    return ways_total;
}

bool lay_piece(int i, double from[2], double to[2])
{
    if (tips[i][0] < 0)
        return false;
    const Knot *a = &knots[tips[i][0]], *b = &knots[tips[i][1]];
    from[0] = a->x;
    from[1] = a->z;
    to[0] = b->x;
    to[1] = b->z;
    return true;
}

// Amelyik végpont egy kézi rajz szélén van, annak a magassága adott.
static void pin(Knot *k)
{
    double best = 2.5;
    for (int b = -3; b <= 3; b++)
        for (int a = -3; a <= 3; a++)
        {
            int x = lround(k->x) + a, z = lround(k->z) + b, u, v;
            double far = distance(x - k->x, z - k->z);
            if (x < 0 || z < 0 || x >= REGION_WIDTH || z >= OUTDOOR_DEPTH || far >= best || !land_sheet(x * 2, z * 2, &u, &v))
                continue;
            best = far;
            k->fixed = true;
            k->natural = fmax(land_height(x, z) / 4096.0, 0);
        }
}

// low és high: a lehető legmagasabb alsó és legalacsonyabb felső korlát, amit a többi megenged.
static void spread(void)
{
    for (bool more = true; more;)
    {
        more = false;
        for (int i = 0; i < tie_count; i++)
            for (int turn = 0; turn < 2 && !(knots[ties[i].a].fixed && knots[ties[i].b].fixed); turn++)
            {
                Knot *a = &knots[turn ? ties[i].b : ties[i].a], *b = &knots[turn ? ties[i].a : ties[i].b];
                double step = ties[i].far * ties[i].grade;
                if (a->high + step < b->high - 1e-6)
                {
                    b->high = a->high + step;
                    more = true;
                }
                if (a->low - step > b->low + 1e-6)
                {
                    b->low = a->low - step;
                    more = true;
                }
            }
    }
}

int lay_levels(unsigned char (*levels)[2], int max)
{
    lay_gather();
    if (ways_total > max)
        return 0;
    for (int i = 0; i < knot_count; i++)
    {
        Knot *k = &knots[i];
        k->natural = fmax(ground_at(k->x, k->z), LOWEST);
        k->wet = land_wet(k->x, k->z);
        pin(k);
    }
    for (int i = 0; i < knot_count; i++)
        for (int j = 0; j < i; j++)
        {
            double far = apart(&knots[i], &knots[j]);
            if (far < CLOSE && tie_count < ways_total * 60)
                ties[tie_count++] = (Tie){ i, j, far, GRADE };
        }
    // Előbb a rögzített végpontok. Ha két szomszédos helyszín túl messze van magasságban, ott meredekebb lesz.
    int steep = 0, left = 0;
    for (int turn = 0, clash = 1; clash && turn < 30; turn++)
    {
        for (int i = 0; i < knot_count; i++)
        {
            knots[i].low = knots[i].fixed ? knots[i].natural : -1e6;
            knots[i].high = knots[i].fixed ? knots[i].natural : 1e6;
        }
        spread();
        clash = 0;
        for (int i = 0; i < tie_count; i++)
            if (knots[ties[i].a].low > knots[ties[i].a].high + 1e-3 || knots[ties[i].b].low > knots[ties[i].b].high + 1e-3)
            {
                ties[i].grade *= 1.15;
                clash++;
            }
        left = clash;
    }
    if (left)
        printf("%d kötés túl meredek maradt\n", left);
    for (int i = 0; i < tie_count; i++)
        steep += ties[i].grade > 0.55 && ties[i].far > 0.5;
    for (int i = 0; i < knot_count; i++)
    {
        Knot *k = &knots[i];
        k->natural = fmin(fmax(k->natural, k->low), k->high);
        k->low = k->wet && !k->fixed ? -1e6 : k->natural;
        k->high = k->wet && !k->fixed ? 1e6 : k->natural;
    }
    spread();
    double most = 0;
    for (int i = 0; i < ways_total; i++)
        for (int e = 0; e < 2; e++)
        {
            double h = tips[i][e] < 0 ? 0 : (knots[tips[i][e]].low + knots[tips[i][e]].high) / 2;
            most = h > most ? h : most;
            levels[i][e] = border(lround(h * 8), 255);
        }
    printf("%d útszakasz, %d csomópont, legmagasabb %.1f, meredekebb kötés %d\n", ways_total, knot_count, most, steep);
    return ways_total;
}

// --- Hidak -------------------------------------------------------------------

typedef struct { int way; double t; bool back; } Step; // Merre jár épp a vonalon

static void place_of(Step s, double *x, double *z, double *h)
{
    const Knot *a = &knots[tips[s.way][0]], *b = &knots[tips[s.way][1]];
    *x = a->x + (b->x - a->x) * s.t;
    *z = a->z + (b->z - a->z) * s.t;
    int32_t level = 0;
    int u, v;
    land_sheet(lround(*x * 2), lround(*z * 2), &u, &v);
    ways_level(u, v, &level);
    *h = level / 4096.0;
}

// Előre lép 0,25 mezőt. Hamis: vége az útnak.
static bool advance(Step *s)
{
    const Knot *a = &knots[tips[s->way][0]], *b = &knots[tips[s->way][1]];
    double far = fmax(apart(a, b), 0.05), t = s->t + (s->back ? -0.25 : 0.25) / far;
    if (t >= 0 && t <= 1)
    {
        s->t = t;
        return true;
    }
    int end = tips[s->way][s->back ? 0 : 1], best = -1;
    double dx = (b->x - a->x) * (s->back ? -1 : 1), dz = (b->z - a->z) * (s->back ? -1 : 1), most = -2;
    for (int i = 0; i < knots[end].ends; i++)
    {
        int w = knots[end].from[i];
        const Knot *to = &knots[tips[w][tips[w][0] == end]];
        double far2 = apart(&knots[end], to), along = far2 < 0.05 ? 0.5 : ((to->x - knots[end].x) * dx + (to->z - knots[end].z) * dz) / far2 / far;
        if (w != s->way && along > most)
        {
            most = along;
            best = w;
        }
    }
    if (best < 0 || most < -0.2)
        return false;
    *s = (Step){ best, tips[best][0] == end ? 0 : 1, tips[best][0] != end };
    return true;
}

static bool wet_at(Step s)
{
    double x, z, h;
    const Knot *a = &knots[tips[s.way][0]], *b = &knots[tips[s.way][1]];
    double far = fmax(apart(a, b), 0.05), nx = -(b->z - a->z) / far, nz = (b->x - a->x) / far, half = ways_piece(s.way).width / 256.0 * 0.75;
    place_of(s, &x, &z, &h);
    for (int k = -1; k <= 1; k++)
        if (land_wet(floor(x + nx * half * k), floor(z + nz * half * k)))
            return true;
    return false;
}

static int put(Bridge *out, int count, int max, double x0, double z0, double h0, double x1, double z1, double h1, double half, double arch)
{
    if (count == max)
    {
        fprintf(stderr, "Túl sok a híd\n");
        exit(1);
    }
    out[count] = (Bridge){ lround(x0 * 16), lround(z0 * 16), lround(x1 * 16), lround(z1 * 16), lround(h0 * 256), lround(h1 * 256), lround(half * 16), lround(arch * 16) };
    printf("híd: %.0f %.0f - %.0f %.0f, magasság %.1f - %.1f\n", x0, z0, x1, z1, h0, h1);
    return count + 1;
}

static int over_ways(Bridge *out, int max)
{
    int count = 0;
    for (int i = 0; i < ways_total; i++)
    {
        if (tips[i][0] < 0)
            continue;
        double far = fmax(apart(&knots[tips[i][0]], &knots[tips[i][1]]), 0.05);
        for (double t = 0; t + 0.25 / far <= 1; t += 0.25 / far)
        {
            Step s = { i, t, false }, start = s;
            if (wet_at(s) || !advance(&s) || !wet_at(s))
                continue;
            // Addig megy, amíg egy mezőn át száraz nem marad.
            double wet = 0;
            int dry = 0;
            bool ends = true;
            while (dry < 4 && wet < 60 && (ends = advance(&s)))
            {
                dry = wet_at(s) ? 0 : dry + 1;
                wet += 0.25;
            }
            Step back = { start.way, start.t, true };
            for (int k = 0; k < 4 && advance(&back); k++) { }
            double x0, z0, h0, x1, z1, h1;
            place_of(back, &x0, &z0, &h0);
            place_of(s, &x1, &z1, &h1);
            if (!ends || dry < 4)
            {
                printf("Félbemaradt híd: %.0f %.0f - %.0f %.0f, %.1f mező víz, %s\n", x0, z0, x1, z1, wet, ends ? "túl hosszú" : "vége az útnak");
                continue;
            }
            if (wet - 1 < SHORTEST)
                continue;
            bool known = false; // Visszafelé, vagy a főút mellett az ösvényről is megtalálja
            for (int k = 0; k < count; k++)
            {
                double mx = (out[k].x0 + out[k].x1) / 32.0, mz = (out[k].z0 + out[k].z1) / 32.0;
                known |= distance((x0 + x1) / 2 - mx, (z0 + z1) / 2 - mz) < 5;
            }
            if (!known)
            {
                double length = distance(x1 - x0, z1 - z0);
                count = put(out, count, max, x0, z0, h0, x1, z1, h1, ways_piece(i).kind == WAY_ROAD ? 2.1 : 1.3, fmin(length / 22, 1));
            }
        }
    }
    return count;
}

// A kézi rajzok hídjai és mólói: egyenes téglalapok.
static int over_drawings(Bridge *out, int count, int max)
{
    static uint8_t seen[OUTDOOR_DEPTH][REGION_WIDTH];
    static int queue[4096];
    for (int z = 1; z < OUTDOOR_DEPTH - 1; z++)
        for (int x = 1; x < REGION_WIDTH - 1; x++)
        {
            int u, v, head = 0, tail = 0, x0 = x, x1 = x, z0 = z, z1 = z, side[4] = { 0 };
            if (seen[z][x] || land_ground(x, z) != GROUND_BRIDGE || !land_sheet(2 * x + 1, 2 * z + 1, &u, &v))
                continue;
            queue[tail++] = z * REGION_WIDTH + x;
            seen[z][x] = 1;
            while (head < tail)
            {
                int a = queue[head] % REGION_WIDTH, b = queue[head] / REGION_WIDTH;
                head++;
                x0 = a < x0 ? a : x0;
                x1 = a > x1 ? a : x1;
                z0 = b < z0 ? b : z0;
                z1 = b > z1 ? b : z1;
                for (int k = 0; k < 4; k++)
                {
                    int c = a + (k == 1) - (k == 3), d = b + (k == 2) - (k == 0);
                    side[k] += land_ground(c, d) == GROUND_PATH;
                    if (seen[d][c] || land_ground(c, d) != GROUND_BRIDGE || !land_sheet(2 * c + 1, 2 * d + 1, &u, &v))
                        continue;
                    seen[d][c] = 1;
                    queue[tail++] = d * REGION_WIDTH + c;
                }
            }
            bool across = side[1] + side[3] > side[0] + side[2]; // Kelet-nyugati
            double w = x1 - x0 + 1, h = z1 - z0 + 1, mid = across ? z0 + h / 2 : x0 + w / 2, length = across ? w : h;
            // Ami vízben ér véget, az lejt odáig.
            bool shore0 = across ? side[3] : side[0], shore1 = across ? side[1] : side[2];
            double ends[2] = { across ? x0 : z0, across ? x1 + 1 : z1 + 1 };
            double h0 = across ? ground_at(ends[0], mid) : ground_at(mid, ends[0]), h1 = across ? ground_at(ends[1], mid) : ground_at(mid, ends[1]);
            h0 = fmax(h0, LOWEST);
            h1 = fmax(h1, LOWEST);
            if (!shore0)
                h0 = fmax(h1 - length * GRADE, LOWEST);
            if (!shore1)
                h1 = fmax(h0 - length * GRADE, LOWEST);
            if (tail != w * h)
                printf("Ferde rajzú híd: %d %d, %d mező\n", x0, z0, tail);
            count = put(out, count, max, across ? ends[0] : mid, across ? mid : ends[0], h0, across ? ends[1] : mid, across ? mid : ends[1], h1,
                        (across ? h : w) / 2, shore0 && shore1 ? fmin(length / 22, 1) : 0);
            out[count - 1].arch |= (shore0 ? 0 : 64) | (shore1 ? 0 : 128);
        }
    return count;
}

int lay_bridges(Bridge *out, int max)
{
    return over_drawings(out, over_ways(out, max), max);
}
