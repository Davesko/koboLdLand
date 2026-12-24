#include "herds.h"

#include <nds.h>
#include <stdlib.h>
#include <string.h>

#include "baked.h"
#include "creature.h"
#include "gfx.h"
#include "packs.h"
#include "prowl.h"
#include "regions.h"
#include "world.h"

#define STANDS 160
#define FALLEN 32
#define FORGET 900 // Ennyi képkocka után feledjük, hogy egy tábor üres: a gazda addig ismétli
#define EVERY  16  // Ennyi képkockánként nézi át a környéket
#define STEP   100 // Hazafelé ennyit lép egy képkockában

typedef struct
{
    int16_t camp;
    uint8_t member, kind;
    bool elite, near; // near: a helye már a betöltött világ szerint van
    int16_t yaw;
    int32_t x, z, home_x, home_z;
} Stand;

static Stand lists[2][STANDS], *stands = lists[0];
static int count, clock_now;
static bool shown_now;
static struct { int16_t camp; uint8_t mask; uint16_t left; } fallen[FALLEN];
static struct { int16_t camp; uint8_t member; bool alive; } was[CAMP_SLOTS];

static void remember(int camp, int mask)
{
    int slot = 0, all = (1 << camp_at(camp)->count) - 1;
    for (int i = 0; i < FALLEN; i++)
    {
        if (fallen[i].left && fallen[i].camp == camp)
        {
            fallen[i].mask |= mask;
            fallen[i].left = FORGET;
            if ((fallen[i].mask & all) == all)
                prowl_cleared(camp);
            return;
        }
        if (fallen[i].left < fallen[slot].left)
            slot = i;
    }
    fallen[slot].camp = camp;
    fallen[slot].mask = mask;
    fallen[slot].left = FORGET;
    if ((mask & all) == all)
        prowl_cleared(camp);
}

static int missing(int camp)
{
    for (int i = 0; i < FALLEN; i++)
        if (fallen[i].left && fallen[i].camp == camp)
            return fallen[i].mask;
    return 0;
}

static bool awake(const HostPacket *v, int camp)
{
    for (int m = 0; m < CAMP_SLOTS; m++)
        if (v->camps.camp[m] == camp + 1)
            return true;
    return false;
}

static Stand *find(int camp, int member)
{
    for (int i = 0; i < count; i++)
        if (stands[i].camp == camp && stands[i].member == member)
            return &stands[i];
    return NULL;
}

// Kik állnak a látható környéken. A régiek megtartják a helyüket.
static void gather(int32_t x, int32_t z)
{
    Stand *old = stands, *next = stands == lists[0] ? lists[1] : lists[0];
    int n = 0, before = count, at = 0;
    int reach = (GFX_FAR >> 12) + 4;
    BAKED_NEAR(c, baked()->camp_first, x >> 12, z >> 12, reach)
    {
        const Camp *camp = camp_at(c);
        if (abs(camp->x - (x >> 12)) > reach || abs(camp->z - (z >> 12)) > reach)
            continue;
        int gone = missing(c);
        for (int k = 0; k < camp->count && n < STANDS; k++)
        {
            if (gone >> k & 1)
                continue;
            // Ugyanabban a sorrendben jönnek, ezért többnyire rögtön megvan.
            int looked = 0;
            while (looked < before && (old[at].camp != c || old[at].member != k))
            {
                at = at + 1 < before ? at + 1 : 0;
                looked++;
            }
            Stand *s = &next[n++];
            if (looked < before)
            {
                *s = old[at];
                at = at + 1 < before ? at + 1 : 0;
                continue;
            }
            *s = (Stand){ .camp = c, .member = k, .kind = camp->kind, .yaw = (c * 7919 + k * 11003) & 32767 };
            int px, py;
            camp_member(c, k, &px, &py, &s->elite);
            s->x = s->home_x = px * 256;
            s->z = s->home_z = py * 256;
        }
    }
    stands = next;
    count = n;
}

void herds_update(const HostPacket *view, int32_t x, int32_t z, bool shown)
{
    shown_now = shown && !indoor(z >> 12);
    if (!shown_now)
    {
        count = 0;
        memset(was, 0, sizeof(was));
        return;
    }
    clock_now++;
    for (int i = 0; i < FALLEN; i++)
        if (fallen[i].left)
            fallen[i].left--;
    if (view->camps.fallen)
        remember(view->camps.fallen - 1, view->camps.mask);

    // Az alvó alak végig követi az ébrent: ha elaltatják, onnan sétál haza, ahol látszott.
    // Aki elesett, az nem áll ki újra.
    for (int m = 0; m < CAMP_SLOTS; m++)
    {
        const ArenaMob *a = &view->mobs[m];
        int camp = view->camps.camp[m] - 1, member = view->camps.member[m / 2] >> m % 2 * 4 & 15;
        if (was[m].alive && camp == was[m].camp && a->hp)
        {
            Stand *s = find(camp, member);
            if (s)
                creature_spot(m, &s->x, &s->z, &s->yaw);
        }
        else if (was[m].alive && was[m].member < PACK_MAX && !a->hp && a->kind)
        {
            Stand *s = find(was[m].camp, was[m].member);
            remember(was[m].camp, 1 << was[m].member);
            if (s)
                s->camp = -1;
        }
        bool fresh = camp >= 0 && a->hp && !(was[m].alive && was[m].camp == camp);
        was[m].alive = camp >= 0 && a->hp;
        was[m].camp = camp;
        was[m].member = member;
        if (!fresh)
            continue;
        const Stand *s = find(camp, member);
        if (s && s->kind == a->kind) // Ott ébred, ahol eddig állt
            creature_wake(m, s->kind, s->x, s->z, s->yaw);
    }

    static int32_t last_x, last_z;
    if (clock_now % EVERY == 0 || fx_beyond(x - last_x, z - last_z, FX(3)))
    {
        gather(x, z);
        last_x = x;
        last_z = z;
    }
    // Ahol még nem volt betöltve a világ, ott közeledve újra megnézi, hova fér.
    if (count)
    {
        Stand *s = &stands[clock_now % count];
        if (!s->near && !fx_beyond(s->x - x, s->z - z, FX(40)))
        {
            // Drága, ezért képkockánként egy. A pár tenyérnyi eltérést a ködben lépi meg.
            world_push_out(&s->home_x, &s->home_z, FX(0.25));
            s->near = true;
        }
    }
    for (int i = 0; i < count; i++)
    {
        Stand *s = &stands[i];
        int32_t dx = s->home_x - s->x, dz = s->home_z - s->z;
        if (!fx_beyond(dx, dz, STEP))
            continue;
        int32_t far = fx_length(dx, dz);
        s->x += dx * STEP / far;
        s->z += dz * STEP / far;
        s->yaw += fx_turn(s->yaw, fx_heading(dx, dz)) / 8;
    }
}

// A gazda a képkocka közepén ébreszt. A csere csak a következő herds_update után látszik,
// különben egy képre egyikük sem lenne kint.
static bool risen(int camp)
{
    for (int m = 0; m < CAMP_SLOTS; m++)
        if (was[m].alive && was[m].camp == camp)
            return awake(net_party(), camp);
    return false;
}

bool herds_waking(const HostPacket *view, int mob)
{
    if (mob >= CAMP_SLOTS || !shown_now || !view->camps.camp[mob])
        return false;
    return !was[mob].alive || was[mob].camp != view->camps.camp[mob] - 1;
}

void herds_draw(int frame)
{
    for (int i = 0; i < count; i++)
    {
        const Stand *s = &stands[i];
        if (s->camp < 0 || fx_beyond(s->x - gfx_origin[0], s->z - gfx_origin[2], gfx_sight + FX(2)) || !gfx_visible(s->x, s->z, FX(3))
            || risen(s->camp))
            continue;
        int sway = sinLerp((frame * 40 + i * 5003) & 32767) / 3; // Nézelődik
        creature_still(s->kind, s->elite, s->x, s->z, s->yaw + sway, frame + i * 19);
    }
}
