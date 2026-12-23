#include "nodes.h"

#include <stddef.h>

#include "fx.h"
#include "regions.h"
#include "world.h"

#define EACH 5 // Vidékenként és csoportonként ennyi lelőhely

const Station stations[] = {
    // Alsókorty mesterei a déli utcán, lásd town.c
    { 70, 58, PROF_SMITH }, { 74, 58, PROF_TINKER }, { 78, 58, PROF_JEWELER }, { 60, 51, PROF_TAILOR },
    { 70, 55, PROF_ALCHEMIST }, { 79, 55, PROF_RUNECARVER }, { 63, 54, PROF_COOK },
    // Vándorműhelyek a másik két vidék kikötőjénél és városánál
    { 160, 48, PROF_NONE }, { 235, 47, PROF_NONE },
};
const int station_count = sizeof(stations) / sizeof(stations[0]);

static Node nodes[NODE_MAX];
static int count;

static uint32_t scramble(uint32_t v)
{
    v = (v ^ (v >> 15)) * 0x2c1b3c6du;
    v = (v ^ (v >> 12)) * 0x297a2d39u;
    return v ^ (v >> 15);
}

static int tier_of(int x, int z)
{
    switch (habitat(x, z))
    {
        case GREEN: return 0;
        case GROVE: case COAST: case SWAMP: case GRAVES: case GEESE: return 1;
        case FIRE:  return 2;
        case ICE:   return 3;
        default:    return -1;
    }
}

static bool open_cell(int x, int z)
{
    GroundId g = world_ground(x, z);
    return world_prop(x, z) == PROP_NONE && g != GROUND_WATER && g != GROUND_LAVA && g != GROUND_BRIDGE
           && g != GROUND_PATH;
}

static bool good_place(int x, int z, int spacing)
{
    if (x < 4 || x >= REGION_WIDTH - 4 || z < 4 || z >= OUTDOOR_DEPTH - 4 || !open_cell(x, z))
        return false;
    // Legyen honnan odaférni.
    if (open_cell(x - 1, z) + open_cell(x + 1, z) + open_cell(x, z - 1) + open_cell(x, z + 1) < 3)
        return false;
    for (int i = 0; i < gate_count; i++)
    {
        int dx = x - gates[i].x, dz = z - gates[i].z;
        if (dx * dx + dz * dz < 4 * 4)
            return false;
    }
    for (int i = 0; i < station_count; i++)
    {
        int dx = x - stations[i].x, dz = z - stations[i].z;
        if (dx * dx + dz * dz < 6 * 6)
            return false;
    }
    for (int i = 0; i < count; i++)
    {
        int dx = x - nodes[i].x, dz = z - nodes[i].z;
        if (dx * dx + dz * dz < spacing * spacing)
            return false;
    }
    return true;
}

static void place(int group, int tier, int seed)
{
    static const int16_t left[TIERS] = { 0, 0, 128, 224 }, right[TIERS] = { 128, 224, 200, 288 };
    for (int i = 0; i < 1500; i++)
    {
        uint32_t r = scramble(seed * 65537u + i * 7919u + 11);
        int x = left[tier] + r % (right[tier] - left[tier]), z = r / 512 % OUTDOOR_DEPTH;
        if (!good_place(x, z, i < 900 ? 7 : 4) || tier_of(x, z) != tier)
            continue;
        nodes[count++] = (Node){ x, z, group, tier };
        return;
    }
}

int node_count(void)
{
    if (count)
        return count;
    for (int k = 0; k < EACH; k++)
        for (int tier = 0; tier < TIERS; tier++)
            for (int group = 0; group < GATHER_GROUPS; group++)
                place(group, tier, 1 + group + 8 * tier + 64 * k);
    for (int k = 0; k < NODE_CHESTS; k++)
        place(GROUP_NONE, k % TIERS, 900 + k);
    return count;
}

const Node *node_at(int index)
{
    return index >= 0 && index < node_count() ? &nodes[index] : NULL;
}

static bool within(int x, int y, int cell_x, int cell_z, int range)
{
    int dx = x - cell_x * 16 - 8, dy = y - cell_z * 16 - 8;
    return dx * dx + dy * dy <= range * range;
}

int node_near(int x, int y)
{
    for (int i = 0; i < node_count(); i++)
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
