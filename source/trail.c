#include "trail.h"

#include <stdlib.h>
#include <string.h>

#include "baked.h"
#include "footing.h"
#include "fx.h"
#include "route.h"
#include "slope.h"
#include "world.h"

#define REACHED FX(4)   // Ennyire a kanyartól jön a következő
#define WIDTH   FX(1.6) // Az egyenes úttól ennyire térhet el, amit még egyenesnek látunk
#define STRAY   FX(6)   // Ennyire a nyomtól új utat keres
#define AHEAD   FX(20)  // Eddig készül el a nyom: messzebb úgysem látni
#define LONG    64      // A teljes hosszt ennyi képkockánként olvassa ki
#define ROUGH   16      // Ennyi mezőt olvas ki egyszerre a nagytérképről

// A nagytérkép útja sorban, ebből készülnek a pontok, ahogy közelebb érnek. A kész rész már
// nem változik, így a nyom nem ugrál, akkor sem, ha a kobold levágja a kanyart.
static RoutePoint rough[ROUGH];
static int rough_count, rough_done;
static bool ended;        // A nyom már a célig vagy a kapuig ér
static TrailPoint before; // Az utolsó kész pont simítás előtt

static TrailPoint points[TRAIL_POINTS], passed; // passed: ahonnan az első szakasz indul
static int count, clock_now, asked_x = -1, asked_z, goal_x, goal_z, whole;
static const Passage *first_gate, *next_gate; // Az egész úton, és a kiolvasott darabon
static int32_t me_x, me_z, walked; // Mennyi nyom maradt már el mögöttünk
static TrailPoint bend;
static bool standing; // Van-e kitűzött kanyar

static void restart(void)
{
    count = rough_count = rough_done = 0;
    ended = standing = false;
}

static bool paved(int x, int z)
{
    GroundId g = world_ground(x, z);
    return g == GROUND_PATH || g == GROUND_BRIDGE;
}

// A két kereső közös munkaterülete. A DS mód memóriája szűk, ezért csak kérésre foglalja le.
#define SIDE 48
typedef struct
{
    int16_t from[SIDE * SIDE], line[SIDE * SIDE];
    uint8_t marks[(SIDE + 2) * (SIDE + 2)];
} Search;
static Search *search;

static bool clear(TrailPoint a, TrailPoint b) { return footing_clear(a.x, a.z, b.x, b.z); }

// Ház, kerítés vagy szikla áll a két pont közt: fél mezőnként keres kerülőt. A végpontok
// nincsenek az eredményben. A legutóbbiakra emlékszik.
#define DETOUR 12
#define WAIT   -1 // A környék még nincs felmérve: a következő képkockán újra
#define KEPT   6
static struct { TrailPoint a, b, by[DETOUR]; int count; } kept[KEPT];

static int detour(TrailPoint a, TrailPoint b, TrailPoint out[DETOUR])
{
    static int next;
    for (int i = 0; i < KEPT; i++)
        if (kept[i].b.x == b.x && kept[i].b.z == b.z && !fx_beyond(kept[i].a.x - a.x, kept[i].a.z - a.z, 64))
        {
            for (int k = 0; k < kept[i].count; k++)
                out[k] = kept[i].by[k];
            return kept[i].count;
        }
    int16_t *from = search->from, *line = search->line;
    uint8_t *room = search->marks; // Zárt szegéllyel. 1: elfér, 2: fél mező hely is van körülötte
    if (fx_beyond(a.x - b.x, a.z - b.z, FX(SIDE / 2 - 4)))
        return 0;
    int x0 = ((a.x + b.x) >> 12) - SIDE / 2, z0 = ((a.z + b.z) >> 12) - SIDE / 2, n = 0;
    if (!footing_gather(x0, z0, SIDE))
        return WAIT;
    int start = ((a.z >> 11) - z0) * SIDE + (a.x >> 11) - x0, end = ((b.z >> 11) - z0) * SIDE + (b.x >> 11) - x0;
    #define PLACE(at) ((TrailPoint){ (x0 + (at) % SIDE) * FX(0.5) + FX(0.25), (z0 + (at) / SIDE) * FX(0.5) + FX(0.25) })
    #define FREE(at) (room + ((at) / SIDE + 1) * (SIDE + 2) + (at) % SIDE + 1)
    memset(room, 0, sizeof(search->marks));
    for (int z = 0; z < SIDE; z++)
        for (int x = 0; x < SIDE; x++)
            room[(z + 1) * (SIDE + 2) + x + 1] = footing_open(x0 + x, z0 + z);
    for (int z = 1; z <= SIDE; z++)
        for (int x = 1; x <= SIDE; x++)
        {
            uint8_t *f = room + z * (SIDE + 2) + x;
            if (*f && f[-1] && f[1] && f[-SIDE - 2] && f[SIDE + 2])
                *f = 2;
        }
    bool steep = slope_steep(a.x, a.z);
    int32_t high = world_height(a.x, a.z);
    // Elsőre fél mezővel elkerüli a tárgyakat, másodszorra a szűk helyen is átbújik.
    for (int need = 2; need > 0; need--)
    {
        int head = 0, tail = 0;
        memset(from, -1, sizeof(search->from));
        // A céltól visszafelé, így az eredmény sorrendben olvasható ki.
        from[end] = end;
        line[tail++] = end;
        while (head < tail && from[start] < 0)
        {
            static const int8_t ways[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };
            int at = line[head++];
            const uint8_t *f = FREE(at);
            for (int k = 0; k < 8; k++)
            {
                int side = ways[k][0], down = ways[k][1] * (SIDE + 2), to = at + ways[k][1] * SIDE + side;
                bool home = to == start && at % SIDE + side >= 0 && at % SIDE + side < SIDE;
                if (!home && f[side + down] < need)
                    continue;
                if (from[to] != -1)
                    continue;
                // Két tárgy sarka közt nem fér át, a meredekből pedig csak lefelé indulhat.
                if (k > 3 && (!f[side] || !f[down]))
                    continue;
                if (home && steep && world_height(PLACE(at).x, PLACE(at).z) > high)
                    continue;
                from[to] = at;
                line[tail++] = to;
            }
        }
        if (from[start] >= 0)
            break;
    }
    #undef FREE
    bool whole_way = false;
    if (from[start] >= 0)
    {
        // Csak a szükséges sarkok maradnak: addig megy egyenesen, amíg szabad.
        TrailPoint last = a;
        for (int at = from[start]; at != end && n < DETOUR;)
        {
            int good = at;
            for (int k = from[at], tries = 0; tries < 24; k = from[k], tries++)
            {
                if (!clear(last, PLACE(k)))
                    break;
                good = k;
                if (k == end)
                    break;
            }
            whole_way = good == end;
            if (whole_way)
                break;
            last = PLACE(good);
            out[n++] = last;
            at = from[good];
            whole_way = at == end;
        }
        // A rács végpontja látszik, de a fél mezővel odébb lévő igazi nem: előbb a rácsponthoz megy.
        if (whole_way && n < DETOUR && !clear(last, b) && clear(PLACE(end), b))
            out[n++] = PLACE(end);
    }
    #undef PLACE
    if (!whole_way)
        n = 0;
    kept[next].a = a;
    kept[next].b = b;
    kept[next].count = n;
    for (int k = 0; k < n; k++)
        kept[next].by[k] = out[k];
    next = (next + 1) % KEPT;
    return n;
}

// A nagytérkép mezőjéből igazi hely. Ugyanazt a pontot választja, mint a sütés (heart a
// tools/walk.c-ben), mert csak arról tudni, hogy át lehet jutni a következőbe.
static TrailPoint settle(int x, int z)
{
    TrailPoint p = { x * FX_ONE + FX_ONE / 2, z * FX_ONE + FX_ONE / 2 };
    if (indoor(z) || !footing_ready(p.x, p.z))
        return p;
    int f = globe_of(x), g = globe_of(z), x0 = globe_from(f), z0 = globe_from(g), x1 = globe_from(f + 1), z1 = globe_from(g + 1);
    int best = INT32_MAX;
    for (int b = z0; b < z1; b++)
        for (int a = x0; a < x1; a++)
        {
            int dx = 2 * a + 1 - x0 - x1, dz = 2 * b + 1 - z0 - z1, far = dx * dx + dz * dz;
            if (far >= best || !footing_open(a, b))
                continue;
            if (!paved(a >> 1, b >> 1))
                far += 1 << 20; // Csak ha nincs út
            if (far < best)
            {
                best = far;
                p = (TrailPoint){ a * FX(0.5) + FX(0.25), b * FX(0.5) + FX(0.25) };
            }
        }
    if (best >= 1 << 20)
        return p;
    // Az út közepére húzza, ha onnan is látni.
    int cx = p.x >> 12, cz = p.z >> 12, sum_x = 0, sum_z = 0, n = 0;
    for (int k = 0; k < 25; k++)
        if (paved(cx + k % 5 - 2, cz + k / 5 - 2))
        {
            sum_x += k % 5 - 2;
            sum_z += k / 5 - 2;
            n++;
        }
    TrailPoint middle = { (cx * n + sum_x) * FX_ONE / n + FX_ONE / 2, (cz * n + sum_z) * FX_ONE / n + FX_ONE / 2 };
    return paved(middle.x >> 12, middle.z >> 12) && clear(p, middle) ? middle : p;
}

// Az a-tól b-ig tartó szakasztól milyen messze van a p.
static int32_t off_line(TrailPoint p, TrailPoint a, TrailPoint b)
{
    int32_t dx = b.x - a.x, dz = b.z - a.z, far = fx_length(dx, dz);
    if (far < 64)
        return fx_length(p.x - a.x, p.z - a.z);
    return abs((int32_t)(((int64_t)(p.x - a.x) * dz - (int64_t)(p.z - a.z) * dx) / far));
}

// Meddig látszik egyenesnek az út innen.
static int straight(TrailPoint from)
{
    int last = 0;
    for (int i = 1; i < count; i++)
    {
        for (int k = 0; k < i; k++)
            if (off_line(points[k], from, points[i]) > WIDTH)
                return last;
        last = i;
    }
    return last;
}

static TrailPoint middle(int x, int z) { return (TrailPoint){ x * FX_ONE + FX_ONE / 2, z * FX_ONE + FX_ONE / 2 }; }

// Hozzáfűz egy pontot, és ami útban áll, azt megkerüli.
// Melyik mezőről induljon: a legolcsóbb szomszéd, aminek a pontjához oda is lehet jutni. A saját
// mezőnk közepe egy fal túloldalán is lehet.
// Csúszva a meredeken lefelé is átmegy, tárgyon nem.
static bool slides(TrailPoint a, TrailPoint b)
{
    int32_t dx = b.x - a.x, dz = b.z - a.z, high = world_height(a.x, a.z);
    int far = fx_length(dx, dz), steps = far / FX(0.25) + 1;
    bool was = footing_steep(a.x >> 11, a.z >> 11);
    for (int i = 1; i <= steps; i++)
    {
        int32_t x = a.x + dx * i / steps, z = a.z + dz * i / steps;
        bool steep = footing_steep(x >> 11, z >> 11);
        if (!steep && !footing_open(x >> 11, z >> 11))
            return false;
        if (steep || was)
        {
            int32_t y = world_height(x, z);
            int32_t down_x, down_z;
            if (y > high)
                return false;
            // Szintben oldalazni nem lehet: a lejtő közben lehúzza. Legfeljebb 35 fokkal térhet el tőle.
            if (steep && far > FX(1) && world_downhill(x, z, &down_x, &down_z) > STEEP
                && ((int64_t)dx * down_x + (int64_t)dz * down_z) * 5 < (int64_t)far * FX_ONE * 4)
                return false;
            high = y;
        }
        else
            high = world_height(x, z);
        was = steep;
    }
    return true;
}

// Mint a detour, de a meredeken lefelé is átvág. Ha nincs to, a nagytérkép elérhető mezői
// közül azt keresi, ahonnan a legrövidebb az út, és ez kerül a found-ba. -2: nincs semerre.
#define NOWHERE -2
// Ha a lazy igaz, a meredeken oldalazhat is, de feljebb nem jut: egy fa mögül csak így lehet kikerülni.
static int seek(TrailPoint a, const TrailPoint *to, TrailPoint out[DETOUR], RoutePoint *found, bool lazy)
{
    int16_t *from = search->from, *line = search->line;
    uint8_t *steps = search->marks;
    TrailPoint mid = to ? (TrailPoint){ (a.x + to->x) / 2, (a.z + to->z) / 2 } : a;
    if (to && fx_beyond(a.x - to->x, a.z - to->z, FX(SIDE / 2 - 4)))
        return NOWHERE;
    int x0 = (mid.x >> 11) - SIDE / 2, z0 = (mid.z >> 11) - SIDE / 2, head = 0, tail = 0;
    if (!footing_gather(x0, z0, SIDE))
        return WAIT;
    #define PLACE(at) ((TrailPoint){ (x0 + (at) % SIDE) * FX(0.5) + FX(0.25), (z0 + (at) / SIDE) * FX(0.5) + FX(0.25) })
    int start = ((a.z >> 11) - z0) * SIDE + (a.x >> 11) - x0, end = to ? ((to->z >> 11) - z0) * SIDE + (to->x >> 11) - x0 : -1;
    memset(from, -1, sizeof(search->from));
    from[start] = start;
    steps[start] = 0;
    line[tail++] = start;
    while (head < tail && (end < 0 || from[end] < 0))
    {
        static const int8_t ways[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };
        int at = line[head++], x = at % SIDE, z = at / SIDE;
        bool steep = footing_steep(x0 + x, z0 + z);
        int32_t down_x = 0, down_z = 0;
        if (steep)
            world_downhill(PLACE(at).x, PLACE(at).z, &down_x, &down_z);
        // A lazy fa és szikla közé szorulva indul: a közvetlen közelében a szűk rés is jó.
        #define FREE(c, d) (footing_open(x0 + (c), z0 + (d)) || footing_steep(x0 + (c), z0 + (d)) \
            || (lazy && abs((c) - start % SIDE) <= 2 && abs((d) - start / SIDE) <= 2))
        for (int k = 0; k < 8; k++)
        {
            int c = x + ways[k][0], d = z + ways[k][1], next = d * SIDE + c;
            if ((unsigned)c >= SIDE || (unsigned)d >= SIDE || from[next] != -1 || !FREE(c, d))
                continue;
            bool first = at == start; // Fa tövéből is kibújhat, csak felfelé nem
            if (k > 3 && !first && (!FREE(c, z) || !FREE(x, d)))
                continue;
            TrailPoint p = first ? a : PLACE(at), q = PLACE(next);
            // Két meredek sarok közt a rés csak a rácson van meg, a valóságban nem fér át.
            if (k > 3 && !steep && !footing_steep(x0 + c, z0 + d) && (footing_steep(x0 + c, z0 + z) || footing_steep(x0 + x, z0 + d)))
                continue;
            // A meredeken oldalazni sem lehet: legalább félig lefelé visz, mert a lejtő húzza.
            if (steep && !lazy && 2 * (ways[k][0] * down_x + ways[k][1] * down_z) < (k > 3 ? FX(1.41) : FX_ONE))
                continue;
            if (steep && lazy)
            {
                if (3 * (ways[k][0] * down_x + ways[k][1] * down_z) < -(k > 3 ? FX(1.41) : FX_ONE) || world_height(q.x, q.z) > world_height(a.x, a.z) + FX(0.2))
                    continue;
            }
            else if (steep || first ? world_height(q.x, q.z) > world_height(p.x, p.z) - (first ? 0 : STEEP / (k > 3 ? 3 : 4)) && (steep || footing_steep(x0 + c, z0 + d))
                      : footing_steep(x0 + c, z0 + d) && world_height(q.x, q.z) > world_height(p.x, p.z))
                continue;
            from[next] = at;
            steps[next] = steps[at] < 250 ? steps[at] + 1 : 250;
            line[tail++] = next;
        }
        #undef FREE
    }
    if (!to)
    {
        int least = INT32_MAX, f = globe_of(a.x >> 12), g = globe_of(a.z >> 12);
        for (int k = 0; k < 49; k++)
        {
            RoutePoint r = { globe_middle(f + k % 7 - 3), globe_middle(g + k / 7 - 3), false };
            int cost = route_cost(r.x, r.z);
            if (cost < 0 || cost >= least)
                continue;
            TrailPoint p = settle(r.x, r.z);
            int c = (p.x >> 11) - x0, d = (p.z >> 11) - z0;
            if ((unsigned)c >= SIDE || (unsigned)d >= SIDE || from[d * SIDE + c] < 0 || (cost += steps[d * SIDE + c]) >= least)
                continue;
            least = cost;
            end = d * SIDE + c;
            *found = r;
        }
    }
    if (end < 0 || from[end] < 0)
        return NOWHERE;
    // Megfordítja, aztán csak a szükséges sarkokat tartja meg.
    int size = 0, n = 0;
    for (int at = end; at != start && size < SIDE * SIDE; at = from[at])
        line[size++] = at;
    TrailPoint last = a;
    for (int i = size - 1; i > 0;)
    {
        int good = i;
        while (good > 0 && i - good < 24 && slides(last, PLACE(line[good - 1])))
            good--;
        if (!good)
        {
            if (to && n < DETOUR && !slides(last, *to) && slides(PLACE(end), *to))
                out[n++] = PLACE(end);
            break;
        }
        if (n == DETOUR)
            break; // Az eleje is elég: onnan újra keres
        last = PLACE(line[good]);
        out[n++] = last;
        i = good == i ? i - 1 : good;
    }
    #undef PLACE
    return n;
}

static int descend(TrailPoint a, const TrailPoint *to, TrailPoint out[DETOUR], RoutePoint *found)
{
    int n = seek(a, to, out, found, false);
    return n == NOWHERE && (to || !footing_open(a.x >> 11, a.z >> 11)) ? seek(a, to, out, found, true) : n;
}

static bool append(TrailPoint p)
{
    TrailPoint last = count ? points[count - 1] : passed, by[DETOUR];
    int more = clear(last, p) ? 0 : detour(last, p, by);
    if (!more && !clear(last, p)) // Csak lefelé csúszva
        more = descend(last, &p, by, NULL);
    if (more == NOWHERE)
        more = 0;
    if (more == WAIT || count + more >= TRAIL_POINTS)
        return false;
    for (int k = 0; k < more; k++)
        points[count++] = by[k];
    points[count++] = p;
    return true;
}

// Egy pontot készít el. Hamis, ha most nincs mit.
static bool extend(int32_t x, int32_t z)
{
    if (ended || count > TRAIL_POINTS - DETOUR - 2)
        return false;
    TrailPoint last = count ? points[count - 1] : passed;
    if (fx_beyond(last.x - x, last.z - z, AHEAD))
        return false;
    if (rough_done + 1 >= rough_count)
    {
        // Az utolsó kiolvasott mezőtől folytatja, az elején a sajátunktól.
        TrailPoint by[DETOUR];
        RoutePoint from = { x >> 12, z >> 12, false };
        int had = rough_count, more = 0;
        static int patience;
        if (!had && patience && --patience)
            return false;
        if (had)
            from = rough[rough_count - 1];
        else if (!indoor(z >> 12) && (more = descend(passed, NULL, by, &from)) == WAIT)
            return false;
        if (more == NOWHERE && route_widen())
        {
            patience = 24; // Sziklafal alól csak nagy kerülővel van kiút: megvárja, míg az út idáig ér
            return false;
        }
        rough_count = route_trace(from.x, from.z, rough, ROUGH);
        rough_done = 0;
        next_gate = route_gate();
        if (!rough_count)
        {
            rough_count = had ? 1 : 0;
            rough[0] = from;
            return false;
        }
        if (!had)
        {
            // Ha innen a második mező még nem látszik, előbb a sajátunk közepére megy.
            TrailPoint to = rough_count > 1 && !rough[1].jump ? settle(rough[1].x, rough[1].z) : passed;
            before = passed;
            if (!clear(passed, to))
            {
                for (int k = 0; k < more; k++)
                    points[count++] = by[k];
                points[count++] = settle(from.x, from.z);
            }
        }
    }
    const Passage *gate = next_gate;
    if (rough_count == 1 || rough[rough_done + 1].jump)
    {
        // Az utolsó pár lépés pontosan a kapuig vagy a célig visz.
        bool jump = rough_count > 1;
        ended = append(jump && gate ? middle(gate->x, gate->z) : middle(goal_x, goal_z));
        return ended;
    }
    RoutePoint r = rough[rough_done + 1];
    if (!indoor(r.z) && !footing_ready(r.x * FX_ONE, r.z * FX_ONE))
        return false; // Még nincs betöltve: majd ha közelebb ér
    TrailPoint p = settle(r.x, r.z), was = p;
    if (rough_done + 2 < rough_count && !rough[rough_done + 2].jump && paved(p.x >> 12, p.z >> 12))
    {
        // A lépcsős minta kisimul.
        TrailPoint next = settle(rough[rough_done + 2].x, rough[rough_done + 2].z);
        TrailPoint soft = { (before.x + 2 * p.x + next.x) / 4, (before.z + 2 * p.z + next.z) / 4 };
        if (paved(before.x >> 12, before.z >> 12) && paved(next.x >> 12, next.z >> 12) && paved(soft.x >> 12, soft.z >> 12)
            && clear(p, soft) && clear(soft, next))
            p = soft;
    }
    if (!append(p))
        return false;
    before = was;
    rough_done++;
    return true;
}

static int32_t off_piece(TrailPoint p, TrailPoint a, TrailPoint b)
{
    int32_t dx = b.x - a.x, dz = b.z - a.z, far = fx_length(dx, dz);
    if (far < 64)
        return fx_length(p.x - a.x, p.z - a.z);
    int32_t along = ((int64_t)(p.x - a.x) * dx + (int64_t)(p.z - a.z) * dz) / far;
    along = fx_clamp(along, 0, far);
    return fx_length(p.x - a.x - (int64_t)dx * along / far, p.z - a.z - (int64_t)dz * along / far);
}

// Hányszor hosszabb a kerülő, mint amennyi légvonalban hátravan. Ha sokszor, akkor a régi nyomhoz
// visszatérni butaság: egy patakpartról lecsúszva körbe vinne, vissza ugyanoda.
static bool roundabout(TrailPoint me, const TrailPoint *by, int more)
{
    int32_t whole_way = 0, direct = fx_length(points[0].x - me.x, points[0].z - me.z);
    for (int k = 0; k <= more; k++)
    {
        TrailPoint a = k ? by[k - 1] : me, b = k < more ? by[k] : points[0];
        whole_way += fx_length(b.x - a.x, b.z - a.z);
    }
    return whole_way > direct * 2 + FX(8);
}

// Félresodródott, és áll valami közte és a nyom közt: kerülőt told elé.
static void repair(TrailPoint me)
{
    static int blind, fresh; // A fresh: ennyi próbáig nem kér megint új nyomot
    TrailPoint by[DETOUR];
    fresh -= fresh > 0;
    if (!count || clear(me, points[0]))
    {
        blind = 0;
        return;
    }
    if (++blind < 2)
        return;
    int more = detour(me, points[0], by);
    if (!more)
    {
        if (blind < 10 && slides(me, points[0]))
            return; // Már csúszik lefelé
        more = descend(me, &points[0], by, NULL);
    }
    if (more == WAIT)
        return;
    blind = 0;
    bool around = !fresh && more > 0 && roundabout(me, by, more);
    if (around)
        fresh = 12;
    if (more == NOWHERE || more == 0 || around) // Innen nincs oda út: a saját helyéről újat keres
    {
        restart();
        return;
    }
    if (!more || count + more > TRAIL_POINTS)
        return;
    for (int k = count - 1; k >= 0; k--)
        points[k + more] = points[k];
    for (int k = 0; k < more; k++)
        points[k] = by[k];
    count += more;
    passed = me;
}

static void drop(int n)
{
    for (int i = 0; i < n; i++)
    {
        walked += fx_length(points[i].x - passed.x, points[i].z - passed.z);
        passed = points[i];
    }
    for (int i = n; i < count; i++)
        points[i - n] = points[i];
    count -= n;
}

// Amit elértünk vagy levágtunk, az lekerül a nyom elejéről.
static void advance(TrailPoint me)
{
    for (int k = fx_clamp(count - 2, -1, 3); k >= 0; k--)
        if (!fx_beyond(points[k].x - me.x, points[k].z - me.z, k ? FX(2.5) : FX(4)) && clear(me, points[k + 1]))
        {
            drop(k + 1);
            return;
        }
    static int here; // Egy tárgy mellett nem mindig ér pontosan a közepére
    if (count > 1 && !fx_beyond(points[0].x - me.x, points[0].z - me.z, FX(0.3)) && (slides(me, points[1]) || ++here > 8))
    {
        here = 0;
        drop(1);
    }
}

void trail_reset(void)
{
    restart();
    for (int i = 0; i < KEPT; i++)
        kept[i].b.x = -1;
    whole = clock_now = 0;
}

void trail_update(int32_t x, int32_t z, int tx, int tz)
{
    TrailPoint me = { x, z };
    me_x = x;
    me_z = z;
    if (!search && !(search = malloc(sizeof(*search))))
        return; // Kevés a memória: az oszlop toronyiránt mutat
    if (tx != asked_x || tz != asked_z)
    {
        trail_reset();
        goal_x = asked_x = tx;
        goal_z = asked_z = tz;
        if (indoor(tz)) // Csak a bejáratáig vezet
        {
            goal_x = gates[inner_gate(tx, tz)].x;
            goal_z = gates[inner_gate(tx, tz)].z;
        }
    }
    if (clock_now % LONG == 0 || (!whole && clock_now % 8 == 0))
    {
        whole = route_far(x >> 12, z >> 12);
        first_gate = route_gate();
    }
    clock_now++;
    if (!whole)
        return; // Még árad az út
    if (count)
    {
        int32_t off = INT32_MAX;
        for (int i = 0; i < count && i < 4; i++)
        {
            int32_t d = off_piece(me, i ? points[i - 1] : passed, points[i]);
            off = d < off ? d : off;
        }
        if (off > STRAY)
            restart();
    }
    if (!count && !rough_count)
        passed = me;
    if (clock_now % 4 == 0 || count < 4)
        extend(x, z);
    footing_update(x, z);
    if (clock_now % 4 == 2)
        advance(me);
    if (clock_now % 16 == 1)
        repair(me);
    if (!count)
        return;
    // Az oszlop mindig előrefelé lép, a következő kanyarig.
    int to = straight(me), now = -1;
    while (to + 1 < count && !fx_beyond(points[to].x - x, points[to].z - z, REACHED))
        to++;
    for (int i = 0; i < count && standing; i++)
        if (points[i].x == bend.x && points[i].z == bend.z)
            now = i;
    if (now < to || !fx_beyond(bend.x - x, bend.z - z, REACHED))
        bend = points[to];
    standing = true;
}

bool trail_bend(int32_t *x, int32_t *z)
{
    *x = bend.x;
    *z = bend.z;
    return standing;
}

int trail_points(const TrailPoint **out)
{
    *out = points;
    return count;
}

int trail_far(void) { return whole; }
const Passage *trail_gate(void) { return first_gate; }
bool trail_leads(int tx, int tz) { return whole && count && tx == asked_x && tz == asked_z; }
bool trail_ends(void) { return standing && ended && bend.x == points[count - 1].x && bend.z == points[count - 1].z; }

int trail_marks(TrailMark *out, int max, int32_t gap, int32_t shift)
{
    int n = 0;
    int32_t behind = walked, next = 0, mine = 0;
    TrailPoint from = passed;
    for (int i = 0; i < count && n < max; i++)
    {
        int32_t dx = points[i].x - from.x, dz = points[i].z - from.z, far = fx_length(dx, dz);
        if (far >= 64)
        {
            dx = (int64_t)dx * FX_ONE / far;
            dz = (int64_t)dz * FX_ONE / far;
            if (!i) // Az első szakaszon hol tartunk
            {
                mine = walked + fx_clamp(fx_mul(me_x - from.x, dx) + fx_mul(me_z - from.z, dz), 0, far);
                next = ((mine - shift) / gap + 1) * gap + shift;
            }
            for (; next < behind + far && n < max; next += gap)
                out[n++] = (TrailMark){ from.x + fx_mul(next - behind, dx), from.z + fx_mul(next - behind, dz), dx, dz, next - mine };
        }
        behind += far;
        from = points[i];
    }
    return n;
}
