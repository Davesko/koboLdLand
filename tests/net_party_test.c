#include "net_party.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    assert(party_newer(0, 65535) && !party_newer(65535, 0));
    assert(!party_newer(7, 7) && party_newer(10, 7));
    assert(party_smooth(10, 11) == 11 && party_smooth(10, 9) == 9);
    assert(party_smooth(0, 8) == 4 && party_smooth(0, 100) == 100);
    NetParty party;
    party_init(&party, 42);
    PlayerPacket in[3] = {0};
    for (int i = 0; i < 3; ++i)
    {
        in[i].id = i + 1;
        in[i].class_id = CLASS_WARRIOR;
        in[i].zone = 1;
    }
    HostPacket *v = &party.view;
    party_tick(&party, in);
    int hp = v->hp;
    in[1].attack = 3;
    in[1].pet = 1;
    party_tick(&party, in);
    assert(v->hp < hp && v->players[1].pet);
    int hit_hp = v->hp;
    for (int i = 0; i < 30; ++i)
        party_tick(&party, in);
    assert(v->hp == hit_hp);
    in[0].zone = 2;
    ++in[1].attack;
    party_tick(&party, in);
    assert(v->zone == 2 && v->hp == hp);
    in[1].zone = 2;
    for (int kill = 1; kill <= 30; ++kill)
    {
        for (int i = 0; i < 1000 && v->hp; ++i)
        {
            if (i % 20 == 0)
                ++in[0].attack;
            party_tick(&party, in);
        }
        assert(!v->hp && v->respawn == 60);
        assert(v->rewards[1].kills == (kill < 3 ? kill : 3));
        assert(v->rewards[2].kills == 0 && !v->rewards[2].progress.xp);
        assert(v->rewards[0].progress.xp == v->rewards[1].progress.xp);
        if (kill == 1)
            assert(v->rewards[1].progress.xp > 0);
        for (int i = 0; i < 60; ++i)
            party_tick(&party, in);
        assert(v->hp == hp);
    }
    for (int i = 0; i < 2; ++i)
        assert(v->rewards[i].drops && item_valid(&v->rewards[i].last_drop));
    in[1].id = 4;
    party_tick(&party, in);
    assert(!v->rewards[1].kills && !v->rewards[1].drops);
    in[1].class_id = 255;
    party_tick(&party, in);
    assert(!v->players[1].id);
    puts("A három játékos hálózati szabálypróbája sikerült.");
}
