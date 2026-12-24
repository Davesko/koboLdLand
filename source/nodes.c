#include "nodes.h"

#include <stddef.h>

#include "baked.h"
#include "fx.h"
#include "land.h"
#include "regions.h"
#include "world.h"

Station stations[] = {
    // Alsókorty mesterei a déli utcán, lásd town.c
    { 70, 58, PROF_SMITH }, { 74, 58, PROF_TINKER }, { 78, 58, PROF_JEWELER }, { 83, 58, PROF_TAILOR },
    { 70, 55, PROF_ALCHEMIST }, { 79, 55, PROF_RUNECARVER }, { 63, 54, PROF_COOK },
    // Vándorműhelyek a távoli településeken: Üstváros, Dértorony, Lidércfalva,
    // Vulkánszáj, Utolsó Slukk, Csikkperem
    { 158, 47, PROF_NONE }, { 235, 47, PROF_NONE }, { 57, 238, PROF_NONE },
    { 170, 239, PROF_NONE }, { 354, 80, PROF_NONE }, { 354, 239, PROF_NONE },
};
const int station_count = sizeof(stations) / sizeof(stations[0]);

void nodes_init(void)
{
    static bool ready;
    for (int i = 0; i < station_count && !ready; i++)
        LAND_FIX(stations[i]);
    ready = true;
}

int node_count(void) { return baked()->node_count; }

const Node *node_at(int index)
{
    return index >= 0 && index < node_count() ? &baked_nodes()[index] : NULL;
}

static bool within(int x, int y, int cell_x, int cell_z, int range)
{
    int dx = x - cell_x * 16 - 8, dy = y - cell_z * 16 - 8;
    return dx <= range && dx >= -range && dy <= range && dy >= -range && dx * dx + dy * dy <= range * range;
}

int node_near(int x, int y)
{
    const Node *nodes = baked_nodes();
    BAKED_NEAR(i, baked()->node_first, x >> 4, y >> 4, 2)
        if (within(x, y, nodes[i].x, nodes[i].z, 26))
            return i;
    return -1;
}

int station_near(int x, int y, int prof)
{
    for (int i = 0; i < station_count; i++)
        if ((stations[i].prof == PROF_NONE || stations[i].prof == prof)
            && within(x, y, stations[i].x, stations[i].z, 44))
            return i;
    return -1;
}

void station_push(int32_t *x, int32_t *z)
{
    for (int i = 0; i < station_count; i++)
    {
        int32_t dx = *x - stations[i].x * FX_ONE - FX_ONE / 2, dz = *z - stations[i].z * FX_ONE - FX_ONE / 2;
        if (dx > FX(1) || dx < -FX(1) || dz > FX(1) || dz < -FX(1))
            continue;
        int32_t distance = fx_length(dx, dz), limit = FX(0.7);
        if (distance >= limit)
            continue;
        if (distance == 0)
            dz = distance = 1;
        *x += dx * (limit - distance) / distance;
        *z += dz * (limit - distance) / distance;
    }
}

bool fire_near(int x, int y)
{
    if (station_near(x, y, PROF_COOK) >= 0)
        return true;
    for (int dz = -2; dz <= 2; dz++)
        for (int dx = -2; dx <= 2; dx++)
            if (world_prop((x >> 4) + dx, (y >> 4) + dz) == PROP_CAMPFIRE)
                return true;
    return false;
}
