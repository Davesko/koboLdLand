#include "ink.h"

#include <stdlib.h>
#include <string.h>

#include "regions.h"

#define CELL  4095
#define COLOR 12
#define START (1 << 14)
_Static_assert(REGION_WIDTH <= CELL && WORLD_END <= CELL, "A mező tizenkét biten fér el");

Ink ink_mine;

static bool starts(const Ink *ink, int i) { return ink->list[i].x & START; }

void ink_clean(Ink *ink)
{
    bool good = ink->count <= INK_POINTS;
    for (int i = 0; good && i < ink->count; i++)
        good = (ink->list[i].x & CELL) < REGION_WIDTH && ink->list[i].z < WORLD_END && !(ink->list[i].x & ~(START * 2 - 1))
               && (ink->list[i].x >> COLOR & 3) < INK_COLORS && (i || starts(ink, i));
    if (!good)
        ink->count = 0;
    ink->spare = 0;
    memset(ink->list + ink->count, 0, (INK_POINTS - ink->count) * sizeof(InkPoint));
}

static void add(int bits, int x, int z)
{
    Ink *ink = &ink_mine;
    if (x < 0 || z < 0 || x >= REGION_WIDTH || z >= WORLD_END)
        return;
    if (ink->count == INK_POINTS)
    {
        // Betelt: a legrégebbi vonal megy. Ha csak ez az egy van, az eleje kopik.
        int cut = 1;
        while (cut < ink->count && !starts(ink, cut))
            cut++;
        if (cut == ink->count)
            cut = 8;
        ink->count -= cut;
        memmove(ink->list, ink->list + cut, ink->count * sizeof(InkPoint));
        if (ink->count)
            ink->list[0].x |= START;
    }
    ink->list[ink->count++] = (InkPoint){ x | bits, z };
}

void ink_begin(int color, int x, int z) { add(START | color << COLOR, x, z); }

bool ink_to(int x, int z, int step)
{
    Ink *ink = &ink_mine;
    if (!ink->count)
        return false;
    InkPoint *last = &ink->list[ink->count - 1];
    int bx = last->x & CELL, bz = last->z, color = last->x & 3 << COLOR;
    if (abs(x - bx) < step && abs(z - bz) < step)
        return false;
    // Ha egyenesen megy tovább, az előző pont fölösleges.
    if (!starts(ink, ink->count - 1) && ink->count > 1)
    {
        int ax = last[-1].x & CELL, az = last[-1].z;
        int cross = (bx - ax) * (z - az) - (bz - az) * (x - ax), dot = (bx - ax) * (x - bx) + (bz - az) * (z - bz);
        int length = abs(x - ax) + abs(z - az);
        if (abs(cross) * 2 <= length * step && dot > 0)
            ink->count--;
    }
    add(color, x, z);
    return true;
}

void ink_undo(void)
{
    Ink *ink = &ink_mine;
    while (ink->count && !starts(ink, --ink->count))
        ;
}

void ink_line(int i, int from[2], int to[2], int *color)
{
    const InkPoint *b = &ink_mine.list[i], *a = starts(&ink_mine, i) || !i ? b : b - 1;
    from[0] = a->x & CELL;
    from[1] = a->z;
    to[0] = b->x & CELL;
    to[1] = b->z;
    *color = b->x >> COLOR & 3;
}
