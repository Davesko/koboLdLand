#include "roads.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define CELLS (ROADS_W * ROADS_D)
static const int step[4] = { -ROADS_W, 1, ROADS_W, -1 };

// Legolcsóbb út két darab között. to < 0: a legközelebbi tengerig. Hamis, ha nincs.
static bool lay(uint8_t *link, const uint8_t *cost, int from, int to, int salt)
{
    static uint16_t best[CELLS];
    static uint8_t came[CELLS];
    static uint16_t queue[CELLS * 4];
    bool river = to < 0;
    memset(best, 255, sizeof(best));
    best[from] = 0;
    int head = 0, tail = 0, end = to, end_cost = 65535;
    queue[tail++] = from;
    // Kevés darab van: egyszerű sor, ami a javuló darabokat újra beveszi.
    while (head < tail)
    {
        int at = queue[head++], x = at % ROADS_W, z = at / ROADS_W;
        if (best[at] >= end_cost)
            continue;
        for (int k = 0; k < 4; k++)
        {
            int next = at + step[k];
            if ((k == 0 && z < 2) || (k == 2 && z > ROADS_D - 3) || (k == 1 && x > ROADS_W - 3) || (k == 3 && x < 2) || cost[next] == ROAD_FRAME)
                continue;
            if (cost[next] == ROAD_SEA && !river)
                continue;
            // Az út nem fut végig a folyón, csak átszeli.
            if (cost[next] & cost[at] & ROAD_RIVER && !river)
                continue;
            int price = river ? 10 + plan_hash(next, salt) % 17 : (cost[next] & 63) * 3 + 4 + plan_hash(next, salt) % 15;
            if (link[next])
                price = 3;
            else
                for (int j = 0; j < 4; j++) // Két út ne fusson egymás mellett
                    if (next + step[j] != at && link[next + step[j]])
                        price += 6;
            int sum = best[at] + price;
            if (sum >= best[next] || sum >= end_cost || tail == CELLS * 4)
                continue;
            best[next] = sum;
            came[next] = k;
            if (river ? cost[next] == ROAD_SEA : next == to)
            {
                end = next;
                end_cost = sum;
            }
            else
                queue[tail++] = next;
        }
    }
    if (end < 0 || (end != from && best[end] == 65535))
        return false;
    for (int at = end; at != from;)
    {
        int k = came[at], last = at - step[k];
        link[at] |= 1 << ((k + 2) & 3);
        link[last] |= 1 << k;
        at = last;
    }
    return true;
}

void roads_river(uint8_t link[ROADS_D][ROADS_W], const uint8_t cost[ROADS_D][ROADS_W], int from, int salt)
{
    lay(&link[0][0], &cost[0][0], from, -1, salt);
}

// A két hely egymáshoz legközelebbi kapui. A távolság darabban.
static int nearest(const RoadNode *a, const RoadNode *b, int *i, int *j)
{
    int best = 1 << 20;
    for (int m = 0; m < a->exits; m++)
        for (int n = 0; n < b->exits; n++)
        {
            int p = a->cell[m] + step[a->way[m]], q = b->cell[n] + step[b->way[n]];
            int d = abs(p % ROADS_W - q % ROADS_W) + abs(p / ROADS_W - q / ROADS_W);
            if (d < best)
            {
                best = d;
                *i = m;
                *j = n;
            }
        }
    return best;
}

static bool join(uint8_t *link, const uint8_t *cost, const RoadNode *a, const RoadNode *b, int salt)
{
    int i = 0, j = 0;
    nearest(a, b, &i, &j);
    int from = a->cell[i] + step[a->way[i]], to = b->cell[j] + step[b->way[j]];
    if (from != to && !lay(link, cost, from, to, salt))
        return false;
    link[a->cell[i]] |= 1 << a->way[i];
    link[from] |= 1 << ((a->way[i] + 2) & 3);
    link[b->cell[j]] |= 1 << b->way[j];
    link[to] |= 1 << ((b->way[j] + 2) & 3);
    return true;
}

void roads_build(uint8_t grid[ROADS_D][ROADS_W], const uint8_t prices[ROADS_D][ROADS_W], const RoadNode *nodes, int count)
{
    static uint16_t far[ROAD_NODES][ROAD_NODES];
    uint8_t group[ROAD_NODES];
    uint8_t *link = &grid[0][0];
    const uint8_t *cost = &prices[0][0];
    int i, j;
    for (int a = 0; a < count; a++)
    {
        group[a] = a;
        for (int b = 0; b < count; b++)
        {
            int d = nearest(&nodes[a], &nodes[b], &i, &j);
            far[a][b] = a == b || d > 60 ? 9999 : d;
        }
    }
    // Előbb minden hely a legközelebbi szomszédjához, amíg egy hálózat nem lesz belőlük.
    for (;;)
    {
        int best = 9999, p = 0, q = 0;
        for (int a = 0; a < count; a++)
            for (int b = 0; b < a; b++)
                if (group[a] != group[b] && far[a][b] < best)
                {
                    best = far[a][b];
                    p = a;
                    q = b;
                }
        if (best == 9999)
            break;
        far[p][q] = far[q][p] = 9999;
        if (!join(link, cost, &nodes[p], &nodes[q], p * 64 + q))
            continue;
        for (int a = 0, from = group[p], to = group[q]; a < count; a++)
            if (group[a] == from)
                group[a] = to;
    }
    // Aztán néhány kerülő, hogy körbe is lehessen járni.
    for (int a = 0; a < count; a++)
    {
        int near = -1;
        for (int b = 0; b < count; b++)
            if (group[b] == group[a] && far[a][b] < 16 && (near < 0 || far[a][b] < far[a][near]))
                near = b;
        if (near >= 0 && plan_hash(a, near) % 100 < 45)
        {
            far[a][near] = far[near][a] = 9999;
            join(link, cost, &nodes[a], &nodes[near], a * 64 + near);
        }
    }
}
