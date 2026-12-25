#include "baked.h"

#ifdef __NDS__
#include "world_bin.h"

const Baked *baked(void) { return (const Baked *)world_bin; }

#else
// A saját gépen futó tesztek és eszközök fájlból olvassák.
#include <stdio.h>
#include <stdlib.h>

const Baked *baked(void)
{
    static Baked *all;
    if (all)
        return all;
    enum { MOST = 4 << 20 };
    all = calloc(1, MOST);
    FILE *f = fopen("data/world.bin", "rb");
    if (!f || fread(all, 1, MOST, f) < sizeof(Baked) || all->magic != BAKED_MAGIC)
        fprintf(stderr, "A data/world.bin hiányzik vagy régi: make bake\n");
    if (f)
        fclose(f);
    return all;
}
#endif

const Node *baked_nodes(void) { return (const Node *)(baked() + 1); }
const Camp *baked_camps(void) { return (const Camp *)(baked_nodes() + ((baked()->node_count + 1) & ~1)); }
const Rest *baked_rests(void) { return (const Rest *)(baked_camps() + baked()->camp_count); }

static const Pit *pits;
void baked_pits_use(const Pit *all) { pits = all; }

bool baked_pit_in(int x, int z, int side)
{
    const Pit *p = pits ? pits : baked()->pits;
    for (int i = 0; i < PIT_MAX && p[i].w; i++)
        if (p[i].x < x + side && p[i].x + p[i].w > x && p[i].z < z + side && p[i].z + p[i].h > z)
            return true;
    return false;
}

bool baked_pit(int x, int z)
{
    const Pit *p = pits ? pits : baked()->pits;
    for (int i = 0; i < PIT_MAX && p[i].w; i++)
        if (x >= p[i].x && x < p[i].x + p[i].w && z >= p[i].z && z < p[i].z + p[i].h)
            return true;
    return false;
}
