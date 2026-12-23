// Pihenőhelyek: mindenhonnan van hova feléledni, a járat és a tűz a gazdánál számít.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "camps.h"
#include "content.h"
#include "fx.h"
#include "land.h"
#include "net_party.h"
#include "nodes.h"
#include "regions.h"
#include "rests.h"
#include "world.h"

static NetParty party;
static PlayerPacket in[NET_MAX_PLAYERS];

static bool dry(int x, int z)
{
    GroundId g = world_ground(x, z);
    return g != GROUND_WATER && g != GROUND_LAVA;
}

static void act(int action, int arg, int arg2)
{
    in[0].action = action;
    in[0].arg = arg;
    in[0].arg2 = arg2;
    in[0].attack++;
    party_tick(&party, in);
}

static void test_places(void)
{
    int towns = 0, inns = 0;
    for (int i = 0; i < rest_count(); i++)
    {
        const Rest *r = rest_at(i);
        towns += r->town >= 0;
        inns += r->town < 0;
        assert(dry(r->x, r->z) && dry(r->x, r->z + 2) && !indoor(r->z));
        assert(rest_near(r->x, r->z, REST_REACH) == i && rest_for(r->x, r->z) == i);
        if (r->town >= 0)
            assert(settlement_at(r->x, r->z) == &settlements[r->town]);
        // Aki itt tér magához, azt nem várja rögtön ellenség.
        for (int c = 0; c < camp_count(); c++)
        {
            int dx = camp_at(c)->x - r->x, dz = camp_at(c)->z - r->z;
            assert(dx * dx + dz * dz > 8 * 8);
        }
    }
    assert(towns == settlement_count && towns <= 32 && inns >= 40);
    // A saját világában mindenki talál tüzet.
    int most = 0;
    for (int c = 0; c < camp_count(); c++)
    {
        const Camp *a = camp_at(c);
        if (indoor(a->z))
            continue;
        const Rest *r = rest_for(a->x, a->z) < 0 ? NULL : rest_at(rest_for(a->x, a->z));
        if (!r)
        {
            assert(realm(a->x, a->z) == REALM_ABYSS); // Ott nincs település
            continue;
        }
        int dx = (r->x - a->x) / 4, dz = (r->z - a->z) / 4;
        assert(realm(r->x, r->z) == realm(a->x, a->z));
        int length = fx_length(dx * 16, dz * 16) / 4; // Vissza mezőbe
        most = length > most ? length : most;
    }
    printf("%d település, %d fogadó, a legmesszebbi tűz %d mező\n", towns, inns, most);
}

static void test_host(void)
{
    int from = 0, to = -1, inn = -1;
    for (int i = 0; i < rest_count(); i++)
    {
        if (rest_at(i)->town == 0)
            from = i;
        if (rest_at(i)->town < 0)
            inn = i;
    }
    for (int i = 0; i < rest_count() && to < 0; i++)
        to = rest_linked(from, i) ? i : -1;
    assert(to >= 0 && !rest_linked(from, from) && !rest_linked(from, inn) && !rest_linked(from, 9999) && !rest_linked(-1, to));
    // A fővárosból mindhárom földrészre megy madár.
    int lands = 0;
    for (int i = 0; i < rest_count(); i++)
        if (rest_linked(from, i))
            lands |= 1 << continent(rest_at(i)->x, rest_at(i)->z);
    assert((lands & 14) == 14);
    int fare = rest_fare(from, to);
    assert(fare >= 10 && fare == rest_fare(to, from));

    party_init(&party, 5);
    in[0] = (PlayerPacket){ .id = 1, .class_id = CLASS_WARRIOR, .zone = 1, .weapon = ITEM_SWORD,
                            .x = rest_at(from)->x * 16, .y = rest_at(from)->z * 16 + 24 };
    party_welcome(&party, 0, &(Carry){ .level = 9 });
    party_tick(&party, in);
    NetReward *r = &party.view.rewards[0];
    r->garas = fare + 3;
    party.heroes[0].hp = 5;
    act(REST, REST_FIRE, 0);
    assert(party.heroes[0].hp == party.heroes[0].stats.value[STAT_HP] && r->garas == fare + 3);
    act(REST, REST_FLY, inn);
    assert(r->garas == fare + 3);
    act(REST, REST_FLY, to);
    assert(r->garas == 3);
    act(REST, REST_FLY, to); // Nincs rá elég
    assert(r->garas == 3);
    // Messze a tűztől nem gyógyul.
    in[0].y += 20 * 16;
    party.heroes[0].hp = 5;
    act(REST, REST_FIRE, 0);
    assert(party.heroes[0].hp < 60);
}

static void test_found(void)
{
    rest_found = 1;
    const Settlement *s = &settlements[3];
    assert(rest_discover(s->x + 3, s->z + 3) && !rest_discover(s->x + 4, s->z + 3) && rest_found == 9);
    assert(!rest_discover(5, 5));
}

int main(void)
{
    world_init();
    nodes_init();
    test_places();
    test_host();
    test_found();
    puts("A pihenőhelyek próbája sikerült.");
}
