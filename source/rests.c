#include "rests.h"

#include "baked.h"
#include "camps.h"
#include "fx.h"
#include "net_party.h"

uint32_t rest_found;

int rest_count(void) { return baked()->rest_count; }
const Rest *rest_at(int index) { return &baked_rests()[index]; }

static int away(int x, int z, const Rest *r) { return fx_length((r->x - x) * 16, (r->z - z) * 16) / 16; }

int rest_near(int x, int z, int reach)
{
    int found = -1;
    for (int i = 0; i < rest_count(); i++)
    {
        const Rest *r = rest_at(i);
        int dx = r->x - x, dz = r->z - z;
        if (dx > reach || dx < -reach || dz > reach || dz < -reach || away(x, z, r) > reach)
            continue;
        reach = away(x, z, r);
        found = i;
    }
    return found;
}

int rest_for(int x, int z)
{
    int found = -1, best = 1 << 30, here = continent(x, z), far = realm(x, z);
    for (int i = 0; i < rest_count(); i++)
    {
        const Rest *r = rest_at(i);
        if (realm(r->x, r->z) != far)
            continue;
        // Tengeren túlra csak akkor, ha közelebb tényleg nincs semmi.
        int d = away(x, z, r) + (continent(r->x, r->z) != here ? 400 : 0);
        if (d >= best)
            continue;
        best = d;
        found = i;
    }
    return found;
}

bool rest_linked(int from, int to)
{
    if (from == to || (unsigned)from >= (unsigned)rest_count() || (unsigned)to >= (unsigned)rest_count())
        return false;
    const Rest *a = rest_at(from), *b = rest_at(to);
    return a->town >= 0 && b->town >= 0 && realm(a->x, a->z) == realm(b->x, b->z);
}

int rest_fare(int from, int to)
{
    const Rest *a = rest_at(from);
    return 10 + away(a->x, a->z, rest_at(to)) / 40 * 2;
}

void rest_act(NetParty *p, int player, int what, int to)
{
    const PlayerPacket *a = &p->view.players[player];
    NetReward *r = &p->view.rewards[player];
    Fighter *hero = &p->heroes[player];
    // A hálózaton kicsit késve látjuk: a gazda egy mezővel engedékenyebb.
    int here = rest_near(a->x / 16, a->y / 16, REST_REACH + 1);
    if (here < 0 || !fighter_alive(hero) || party_in_fight(p, player))
        return;
    if (what == REST_FIRE)
    {
        hero->hp = hero->stats.value[STAT_HP];
        hero->mana = hero->stats.value[STAT_MANA];
    }
    else if (what == REST_FLY && rest_linked(here, to) && r->garas >= rest_fare(here, to))
        r->garas -= rest_fare(here, to);
}

bool rest_discover(int x, int z)
{
    const Settlement *s = settlement_at(x, z);
    uint32_t bit = s ? 1u << (s - settlements) : 0;
    if (!bit || rest_found & bit)
        return false;
    rest_found |= bit;
    return true;
}
