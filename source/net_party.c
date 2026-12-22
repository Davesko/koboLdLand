#include "net_party.h"
#include <string.h>

bool party_newer(uint16_t next, uint16_t old)
{
    uint16_t delta = next - old;
    return delta && delta < 32768;
}

int party_smooth(int current, int target)
{
    int delta = target - current;
    if (delta > 32 || delta < -32)
        return target;
    return current + (delta + (delta > 0 ? 1 : -1)) / 2;
}

static void spawn(NetParty *party)
{
    Stats stats;
    stats_for_mob(content_mob(MOB_SLIME), 1, &stats);
    fighter_init(&party->enemy, &stats, 1);
    party->view.hp = party->enemy.hp;
    party->view.respawn = 0;
}

void party_init(NetParty *party, uint32_t seed)
{
    memset(party, 0, sizeof(*party));
    rng_init(&party->rng, seed);
    party->view.zone = 1;
    spawn(party);
}

static void reward_party(NetParty *party)
{
    HostPacket *v = &party->view;
    const MobDef *mob = content_mob(MOB_SLIME);
    for (int i = 0; i < NET_MAX_PLAYERS; ++i)
    {
        if (!v->players[i].id || v->players[i].zone != v->zone)
            continue;
        NetReward *r = &v->rewards[i];
        Progress *p = &r->progress;
        Item item;
        if (loot_roll(&party->rng, mob, 1, p->class_id, &item))
        {
            r->last_drop = item;
            ++r->drops;
        }
        progress_add_xp(p, xp_for_kill(mob, 1, p->level));
        if (r->kills < 3)
            ++r->kills;
    }
}

// A gazda teljes állapotot ismétel. Egy támadás sorszámát csak egyszer fogyasztja el.
void party_tick(NetParty *party, const PlayerPacket inputs[NET_MAX_PLAYERS])
{
    HostPacket *v = &party->view;
    ++v->sequence;
    if (inputs[0].zone && inputs[0].zone != v->zone)
    {
        v->zone = inputs[0].zone;
        spawn(party);
    }
    if (v->respawn && --v->respawn == 0)
        spawn(party);

    bool attack[NET_MAX_PLAYERS] = {false};
    for (int i = 0; i < NET_MAX_PLAYERS; ++i)
    {
        PlayerPacket *old = &v->players[i];
        PlayerPacket in = inputs[i];
        if (!in.id || !content_class(in.class_id))
        {
            *old = (PlayerPacket){0};
            v->rewards[i] = (NetReward){0};
            continue;
        }
        if (old->id != in.id)
        {
            v->rewards[i] = (NetReward){0};
            progress_init(&v->rewards[i].progress, in.class_id);
            party->cooldown[i] = 0;
        }
        else
        {
            in.class_id = old->class_id;
            attack[i] = party_newer(in.attack, old->attack) && in.zone == v->zone;
        }
        if (party->cooldown[i])
            --party->cooldown[i];
        *old = in;
    }

    for (int i = 0; i < NET_MAX_PLAYERS && v->hp; ++i)
    {
        if (!attack[i] || party->cooldown[i])
            continue;
        Progress *p = &v->rewards[i].progress;
        Stats stats;
        Fighter attacker;
        stats_for_player(p, NULL, &stats);
        fighter_init(&attacker, &stats, p->level);
        fighter_hit(&party->rng, &attacker, &party->enemy, 100);
        party->cooldown[i] = 20;
        v->hp = party->enemy.hp;
        if (!v->hp)
        {
            reward_party(party);
            v->respawn = COMBAT_FPS;
        }
    }
}
