#include "prowl.h"

#include <stdint.h>
#include <string.h>

#include "baked.h"
#include "camps.h"

#define CLEARED 24
#define ECHO (15 * 60) // A gazda ennél sűrűbben ismétli, hogy a közeli tábor még üres

enum { HOME = -1, NONE = -2 };
static struct { int16_t camp; uint16_t left; } cleared[CLEARED];
static struct { const Quest *q; int16_t camp; bool wait; } known[LOG_ROOM]; // camp: HOME, ha a megszokott hely jó
static int empty_for = CAMP_RESPAWN * 60;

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

void prowl_tick(int players)
{
    empty_for = camps_respawn(players) * 60;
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
            if (cleared[i].left < ECHO) // Csak ismétlés: az óra nem indul elölről
                cleared[i].left = ECHO;
            return;
        }
        if (cleared[i].left < cleared[slot].left)
            slot = i;
    }
    cleared[slot].camp = camp;
    cleared[slot].left = empty_for;
    memset(known, 0, sizeof(known));
}

// A megadott helyhez legközelebbi tábor, ahol még van kire vadászni.
static int seek(const Quest *q, int reach)
{
    int x, z, best = INT32_MAX, found = NONE;
    quest_spot(q, 0, &x, &z);
    BAKED_NEAR(c, baked()->camp_first, x, z, reach)
    {
        const Camp *camp = &baked_camps()[c];
        int dx = camp->x - x, dz = camp->z - z, far = dx * dx + dz * dz, over = camp->level - q->level - 1;
        if (camp->kind != q->mob || far >= reach * reach)
            continue;
        if (over > 0) // Az erősebbhez csak akkor küld, ha a hasonló szintű jóval messzebb van
            far += over * over * PROWL_STRONG * PROWL_STRONG;
        if (far >= best || empty(c) || (reach > PROWL_NEAR && camp->level > q->level + PROWL_OVER))
            continue;
        best = far;
        found = c;
    }
    return best ? found : HOME;
}

// Mind üres: a körzetből az, amelyik a leghamarabb megtelik.
static int soonest(const Quest *q)
{
    int x, z, best = NONE;
    quest_spot(q, 0, &x, &z);
    for (int i = 0; i < CLEARED; i++)
    {
        const Camp *camp = &baked_camps()[cleared[i].camp];
        int dx = camp->x - x, dz = camp->z - z;
        if (cleared[i].left && camp->kind == q->mob && dx * dx + dz * dz < PROWL_NEAR * PROWL_NEAR
            && (best < 0 || cleared[i].left < cleared[best].left))
            best = i;
    }
    return best < 0 ? NONE : cleared[best].camp;
}

int prowl_wait(const Quest *q)
{
    for (int slot = 0; slot < LOG_ROOM; slot++)
        for (int i = 0; i < CLEARED && known[slot].q == q && known[slot].wait; i++)
            if (cleared[i].left && cleared[i].camp == known[slot].camp)
                return cleared[i].left / 60 + 1;
    return 0;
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
        // Üres hely, vagy egy olyané, ami már nincs a naplóban: a tizenhat élő így mindig elfér.
        for (slot = 0; slot < LOG_ROOM - 1 && known[slot].q && journal_slot(&journal_mine, known[slot].q->id) >= 0; slot++) { }
        known[slot].q = q;
        known[slot].camp = seek(q, PROWL_NEAR);
        if (known[slot].camp == NONE)
            known[slot].camp = seek(q, PROWL_FAR);
        known[slot].wait = known[slot].camp == NONE;
        if (known[slot].wait)
            known[slot].camp = soonest(q);
    }
    if (known[slot].camp < 0)
        return false;
    *x = baked_camps()[known[slot].camp].x;
    *z = baked_camps()[known[slot].camp].z;
    return true;
}
