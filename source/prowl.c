#include "prowl.h"

#include <string.h>

#include "baked.h"
#include "camps.h"

#define CLEARED 24
#define EMPTY_FOR (CAMP_RESPAWN * 60)

enum { HOME = -1, NONE = -2 };
static struct { int16_t camp; uint16_t left; } cleared[CLEARED];
static struct { const Quest *q; int16_t camp; } known[LOG_ROOM]; // camp: HOME, ha a megszokott hely jó

void prowl_reset(void)
{
    memset(cleared, 0, sizeof(cleared));
    memset(known, 0, sizeof(known));
}

static bool empty(int camp)
{
    for (int i = 0; i < CLEARED; i++)
        if (cleared[i].left && cleared[i].camp == camp)
            return true;
    return false;
}

void prowl_tick(void)
{
    for (int i = 0; i < CLEARED; i++)
        if (cleared[i].left && !--cleared[i].left)
            memset(known, 0, sizeof(known));
}

void prowl_cleared(int camp)
{
    int slot = 0;
    for (int i = 0; i < CLEARED; i++)
    {
        if (cleared[i].left && cleared[i].camp == camp)
        {
            cleared[i].left = EMPTY_FOR;
            return;
        }
        if (cleared[i].left < cleared[slot].left)
            slot = i;
    }
    cleared[slot].camp = camp;
    cleared[slot].left = EMPTY_FOR;
    memset(known, 0, sizeof(known));
}

// A megadott helyhez legközelebbi tábor, ahol még van kire vadászni.
static int seek(const Quest *q, int reach)
{
    int x, z, best = reach * reach, found = NONE;
    quest_spot(q, 0, &x, &z);
    BAKED_NEAR(c, baked()->camp_first, x, z, reach)
    {
        const Camp *camp = &baked_camps()[c];
        int dx = camp->x - x, dz = camp->z - z, far = dx * dx + dz * dz;
        if (camp->kind != q->mob || far >= best || empty(c) || (reach > PROWL_NEAR && camp->level > q->level + PROWL_OVER))
            continue;
        best = far;
        found = c;
    }
    return best ? found : HOME;
}

bool prowl_spot(const Quest *q, int *x, int *z)
{
    quest_spot(q, 0, x, z);
    if (q->hall || (q->kind != Q_KILL && q->kind != Q_DROP && q->kind != Q_SKIN))
        return false;
    int slot = 0;
    while (slot < LOG_ROOM && known[slot].q != q)
        slot++;
    if (slot == LOG_ROOM)
    {
        for (slot = 0; slot < LOG_ROOM - 1 && known[slot].q; slot++) { }
        known[slot].q = q;
        known[slot].camp = seek(q, PROWL_NEAR);
        if (known[slot].camp == NONE)
            known[slot].camp = seek(q, PROWL_FAR);
    }
    if (known[slot].camp < 0)
        return false;
    *x = baked_camps()[known[slot].camp].x;
    *z = baked_camps()[known[slot].camp].z;
    return true;
}
