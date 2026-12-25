#include "air.h"

#include "fx.h"
#include "net_party.h"
#include "packs.h"
#include "regions.h"

static uint8_t now = 1;

void air_set(int phase, bool foul) { now = (phase & 3) | (foul ? AIR_FOUL : 0); }
uint8_t air_now(void) { return now; }

bool air_night(const NetParty *p, int y) { return (p->view.live.air & 3) == 3 && !indoor(y >> 4); }

bool air_rain(uint8_t air, int x, int y)
{
    if (!(air & AIR_FOUL) || indoor(y >> 4))
        return false;
    int m = mood(x >> 4, y >> 4);
    return m == MOOD_CLEAR || m == MOOD_NIGHT || m == MOOD_JUNGLE; // Ahol a weather.c esőt rajzol
}

int air_notice(const NetParty *p, int j, int who, int range)
{
    const ArenaMob *m = &p->view.mobs[j];
    const PlayerPacket *a = &p->view.players[who];
    const MobBrain *mind = &p->minds[j];
    if (range <= 0 || mob_peaceful(m->kind) || indoor(m->y >> 4))
        return range;
    if (air_night(p, m->y))
        range = range * NIGHT_SIGHT / 100;
    if (air_rain(p->view.live.air, m->x, m->y))
        range = range * RAIN_SIGHT / 100;
    int gx = mind->goal_x - m->x, gy = mind->goal_y - m->y;
    if (gx * (a->x - m->x) + gy * (a->y - m->y) < 0)
        range = range * BEHIND_SIGHT / 100;
    return range < 22 ? 22 : range; // Akibe belebotlasz, az mindig felfigyel
}

bool air_ambush(const NetParty *p, int i, int j)
{
    const ArenaMob *m = &p->view.mobs[j];
    const PlayerPacket *a = &p->view.players[i];
    return j < CAMP_SLOTS && p->camps.camp[j] >= 0 && p->minds[j].state == MOB_PATROL && !mob_peaceful(m->kind)
           && fx_span2(a->x, a->y, m->x, m->y) <= AMBUSH_RANGE * AMBUSH_RANGE;
}
