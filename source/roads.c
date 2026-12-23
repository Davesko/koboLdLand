#include "roads.h"

#include <stdbool.h>
#include <string.h>

#define CELLS (ROADS_W * ROADS_D)
#define EDGE_MAX 400
#define DROP 26 // Minden századik ennyi szakasz elmaradhat, ha nélküle is összefügg

static const int step[4] = { -ROADS_W, 1, ROADS_W, -1 };
typedef struct { int16_t a, b, from, to; uint8_t out, in; bool gone; } Edge; // a, b: csomópont. from, to: az út két vége
static Edge edges[EDGE_MAX];
static int edge_count;

static int degree(int bits) { return (bits & 1) + (bits >> 1 & 1) + (bits >> 2 & 1) + (bits >> 3 & 1); }

static bool connected(int a, int b)
{
    static uint8_t seen[CELLS];
    memset(seen, 0, sizeof(seen));
    seen[a] = 1;
    for (bool more = true; more && !seen[b];)
    {
        more = false;
        for (int i = 0; i < edge_count; i++)
            if (!edges[i].gone && seen[edges[i].a] != seen[edges[i].b])
                seen[edges[i].a] = seen[edges[i].b] = more = true;
    }
    return seen[b];
}

// Legolcsóbb út két darab között. A már meglévő útba szívesen beletorkollik.
static void lay(uint8_t *link, const uint8_t *cost, int from, int to, int salt)
{
    static uint16_t best[CELLS];
    static uint8_t came[CELLS];
    static uint16_t queue[CELLS * 4];
    memset(best, 255, sizeof(best));
    best[from] = 0;
    int head = 0, tail = 0;
    queue[tail++] = from;
    // Kevés darab van: egyszerű sor, ami a javuló darabokat újra beveszi.
    while (head < tail)
    {
        int at = queue[head++];
        for (int k = 0; k < 4; k++)
        {
            int next = at + step[k], x = at % ROADS_W;
            if (next < 0 || next >= CELLS || (k == 1 && x == ROADS_W - 1) || (k == 3 && x == 0) || cost[next] == ROAD_FRAME)
                continue;
            if ((cost[next] | cost[at]) & ROAD_RIVER && !(k & 1))
                continue;
            int price = (cost[next] & 127) * 3 + plan_hash(next, salt) % 13;
            if (link[next])
                price = 2;
            else
                for (int j = 0; j < 4; j++) // Két út ne fusson egymás mellett
                    if (next + step[j] >= 0 && next + step[j] < CELLS && link[next + step[j]])
                        price += 5;
            if (best[at] + price >= best[next] || tail == CELLS * 4)
                continue;
            best[next] = best[at] + price;
            came[next] = k;
            queue[tail++] = next;
        }
    }
    if (best[to] == 65535)
        return;
    for (int at = to; at != from;)
    {
        int k = came[at], last = at - step[k];
        link[at] |= 1 << ((k + 2) & 3);
        link[last] |= 1 << k;
        at = last;
    }
}

void roads_build(uint8_t grid[ROADS_D][ROADS_W], const uint8_t prices[ROADS_D][ROADS_W])
{
    static uint8_t old[CELLS];
    static int16_t moved[CELLS];
    uint8_t *link = &grid[0][0];
    const uint8_t *cost = &prices[0][0];
    memcpy(old, link, sizeof(old));
    memset(link, 0, CELLS);
    edge_count = 0;
    #define NODE(c) (old[c] && (cost[c] == ROAD_FRAME || degree(old[c]) != 2))
    for (int c = 0; c < CELLS; c++)
    {
        moved[c] = c;
        if (!NODE(c) || cost[c] == ROAD_FRAME)
            continue;
        // A kereszteződés arrébb csúszik, hacsak nem egy rajz kapujában áll.
        bool free = true;
        for (int k = 0; k < 4; k++)
            free &= !(old[c] >> k & 1) || cost[c + step[k]] != ROAD_FRAME;
        for (int turn = 0; turn < 6 && free; turn++)
        {
            uint32_t h = plan_hash(c, 50 + turn);
            int x = c % ROADS_W + (int)(h % 5) - 2, z = c / ROADS_W + (int)(h / 5 % 5) - 2, to = z * ROADS_W + x;
            if (x < 1 || z < 1 || x >= ROADS_W - 1 || z >= ROADS_D - 1 || cost[to] > 9)
                continue;
            moved[c] = to;
            break;
        }
    }
    for (int c = 0; c < CELLS; c++)
        for (int k = 0; k < 4; k++)
        {
            if (!NODE(c) || !(old[c] >> k & 1))
                continue;
            int at = c + step[k], way = k, before = c;
            while (!NODE(at))
            {
                int next = way;
                for (int j = 0; j < 4; j++)
                    if (old[at] >> j & 1 && j != ((way + 2) & 3))
                        next = j;
                before = at;
                way = next;
                at += step[way];
            }
            // Mindkét végéről megtaláljuk, egyszer kell.
            if (at < c || (at == c && way < k) || edge_count == EDGE_MAX)
                continue;
            bool first = cost[c] == ROAD_FRAME, last = cost[at] == ROAD_FRAME;
            if (first && before == c)
            {
                // Szomszédos: vagy két rajz, vagy a rajz kapujában álló kereszteződés.
                link[c] |= 1 << k;
                link[at] |= 1 << ((k + 2) & 3);
                edges[edge_count++] = (Edge){ c, at, -1, -1, 0, 0, false };
                continue;
            }
            if (last && before == c)
            {
                link[c] |= 1 << k;
                link[at] |= 1 << ((k + 2) & 3);
                edges[edge_count++] = (Edge){ c, at, -1, -1, 0, 0, false };
                continue;
            }
            edges[edge_count++] = (Edge){ c, at, first ? c + step[k] : moved[c], last ? before : moved[at],
                                          first ? 1 << k : 0, last ? 1 << ((way + 2) & 3) : 0, false };
        }
    for (int i = 0; i < edge_count; i++)
    {
        Edge *e = &edges[i];
        if (e->from < 0 || plan_hash(e->a, e->b) % 100 >= DROP)
            continue;
        e->gone = true;
        if (!connected(e->a, e->b))
            e->gone = false;
    }
    for (int i = 0; i < edge_count; i++)
    {
        const Edge *e = &edges[i];
        if (e->gone || e->from < 0)
            continue;
        for (int k = 0; k < 4; k++)
        {
            if (e->out >> k & 1)
            {
                link[e->a] |= 1 << k;
                link[e->from] |= 1 << ((k + 2) & 3);
            }
            if (e->in >> k & 1)
            {
                link[e->b] |= 1 << k;
                link[e->to] |= 1 << ((k + 2) & 3);
            }
        }
        lay(link, cost, e->from, e->to, 900 + i);
    }
}
