#include "breath.h"

#include "camps.h"
#include "net_party.h"

void breath_tick(NetParty *p)
{
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        Fighter *hero = &p->heroes[i];
        // Aki üldözött, támadott vagy sebződött, annak elölről kell kezdenie.
        if (!p->view.players[i].id || !fighter_alive(hero) || party_in_fight(p, i)
            || hero->hp < p->breath_hp[i] || p->since[i] < 60)
            p->breath[i] = 0;
        else if (p->breath[i] < BREATH_WAIT)
            p->breath[i]++;
        else if (p->view.sequence % COMBAT_FPS == 0)
            fighter_heal(hero, hero->stats.value[STAT_HP] * BREATH_PCT / 100 + 1);
        p->breath_hp[i] = hero->hp;
    }
}
