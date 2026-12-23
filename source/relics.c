#include "relics.h"

#include <stdio.h>
#include <stdlib.h>

#include "chart.h"
#include "craft_work.h"
#include "effects.h"
#include "net_party.h"
#include "nodes.h"
#include "panel.h"
#include "regions.h"
#include "sfx.h"
#include "world.h"

#define HOP 5       // Mező
#define BODY FX(0.3)

// Előre addig, amíg szabad az út: falon nem visz át.
static bool hop(Hero *h)
{
    if (h->mount || h->dash)
        return false;
    int32_t x = h->x, z = h->z;
    for (int i = 0; i < HOP * 2; i++)
    {
        int32_t nx = x + sinLerp(h->yaw) / 2, nz = z + cosLerp(h->yaw) / 2;
        world_keep_in(&nx, &nz);
        if (!world_free(nx, nz, BODY) || abs(world_height(nx, nz) - world_height(x, z)) > FX(0.6))
            break;
        x = nx;
        z = nz;
    }
    if (abs(x - h->x) + abs(z - h->z) < FX(1))
        return false;
    effects_burst(h->x, h->y + FX(0.6), h->z, RGB15(12, 28, 31));
    hero_dash(h, x, z, 10, true);
    return true;
}

// A legközelebbi teli láda ugyanabban a világban vagy teremben.
static bool dowse(const Hero *h)
{
    static char text[48];
    int x = h->x >> 12, z = h->z >> 12, best = -1, far = 1 << 30;
    Area here = area_at(x, z);
    for (int i = 0; i < node_count(); i++)
    {
        const Node *n = node_at(i);
        if (n->group != GROUP_CHEST || n->x < here.x || n->z < here.z || n->x >= here.x + here.w || n->z >= here.z + here.h
            || craft_node_taken(&net_party()->craft, i))
            continue;
        int d = (n->x - x) * (n->x - x) + (n->z - z) * (n->z - z);
        if (d < far)
        {
            far = d;
            best = i;
        }
    }
    if (best < 0)
        return false;
    const Node *n = node_at(best);
    if (z < ROOM_TOP) // A szobákban nincs térképjel, ott a távolság segít
        chart_mark(n->x, n->z);
    int steps = 0;
    while (steps * steps < far)
        steps++;
    snprintf(text, sizeof(text), "Láda %d lépésre!", steps);
    panel_notice(text);
    return true;
}

void relics_update(Hero *h)
{
    int good = craft_magic;
    if (!good)
        return;
    craft_magic = 0;
    if ((good == G_HOPSTONE && !hop(h)) || (good == G_DOWSER && !dowse(h)))
    {
        craft_magic_ready(good);
        panel_notice(good == G_DOWSER ? "Itt nincs teli láda" : h->mount ? "Hátason nem ugrik" : "Itt nincs hova ugrani");
        return;
    }
    if (good == G_CLOAK)
        effects_cloud(h->x, h->y + FX(0.5), h->z, FX(0.8), 10, RGB15(14, 12, 20));
    else if (good == G_FROSTCLOCK)
        effects_cloud(h->x, h->y + FX(0.4), h->z, FX(5), 24, RGB15(20, 28, 31));
    else if (good == G_MAGNET)
        effects_cloud(h->x, h->y + FX(0.4), h->z, FX(2.5), 16, RGB15(31, 12, 8));
    else if (good == G_MIRROR)
        effects_rise(h->x, h->y, h->z, FX(0.8), 12, RGB15(28, 30, 31));
    sfx_play(SFX_BLESS, 0);
}
