#include "powers.h"
#include "vows.h"
#include "fx.h"

#include <stddef.h>

#include "net_party.h"
#include "regions.h"

static const struct
{
    uint16_t item;
    uint8_t power;
    const char *text;
} powers[] = {
#define POWER(item, power, text) { ITEM_##item, POWER_##power, text },
#include "powers.def"
#undef POWER
};

#define SPARK 24 // Ennyi képkockáig látszik egy villanás

PowerId item_power(const Item *item)
{
    if (item->rarity == RARITY_LEGENDARY && !item_crafted(item)) // A készítettnek fogása van helyette
        for (unsigned k = 0; k < sizeof(powers) / sizeof(powers[0]); k++)
            if (powers[k].item == item->base_id)
                return powers[k].power;
    return POWER_NONE;
}

const char *item_power_text(const Item *item)
{
    PowerId power = item_power(item);
    for (unsigned k = 0; k < sizeof(powers) / sizeof(powers[0]); k++)
        if (power && powers[k].power == power)
            return powers[k].text;
    return NULL;
}

static bool has(const NetParty *p, int i, PowerId power)
{
    return item_power(&p->weapons[i]) == power;
}

static int distance2(int x, int y, int a, int b) { return fx_span2(x, y, a, b); }

void zone_add(NetParty *p, ZoneId kind, int x, int y, int radius, int frames, int owner)
{
    // Ha nincs üres hely, a leghamarabb kihunyót váltja.
    Zone *best = &p->view.live.zones[0];
    for (int k = 0; k < ZONES; k++)
    {
        Zone *z = &p->view.live.zones[k];
        if (!z->kind)
        {
            best = z;
            break;
        }
        if (z->left < best->left)
            best = z;
    }
    *best = (Zone){ x, y, kind, radius, frames / ZONE_TICKS, owner };
}

void powers_evade(NetParty *p, int i)
{
    p->powers.stabbed[i] = 0;
    if (has(p, i, POWER_TRAIL))
        p->powers.trail[i] = 19;
}

// A legközelebbi ellenfelek a j. körül, közel sorrendben.
static int neighbours(const NetParty *p, int j, int range, bool self, int out[], int max)
{
    const ArenaMob *at = &p->view.mobs[j];
    int n = 0, best[4];
    for (int k = 0; k < MOB_COUNT; k++)
    {
        const ArenaMob *m = &p->view.mobs[k];
        if ((k == j && !self) || !fighter_alive(&p->enemy[k]) || mafia_peace(&p->view.live.mafia, k))
            continue;
        int d = distance2(at->x, at->y, m->x, m->y), at_n = n;
        if (d > range * range)
            continue;
        while (at_n && best[at_n - 1] > d)
            at_n--;
        if (at_n >= max)
            continue;
        if (n < max)
            n++;
        for (int t = n - 1; t > at_n; t--)
        {
            best[t] = best[t - 1];
            out[t] = out[t - 1];
        }
        best[at_n] = d;
        out[at_n] = k;
    }
    return n;
}

static void hit_each(NetParty *p, int i, int j, int range, bool self, int count, int power, ZoneId zone)
{
    int who[3];
    int n = neighbours(p, j, range, self, who, count);
    for (int k = 0; k < n; k++)
    {
        const ArenaMob *m = &p->view.mobs[who[k]];
        zone_add(p, zone, m->x, m->y, 12, SPARK, i);
        party_blast(p, i, m->x, m->y, 2, power, STATUS_NONE, 0, 0);
    }
}

void powers_perfect(NetParty *p, int i, int j)
{
    const ArenaMob *m = &p->view.mobs[j];
    if (has(p, i, POWER_BOLTS))
        hit_each(p, i, j, 96, true, 3, 110, ZONE_BOLT);
    else if (has(p, i, POWER_SHAKE))
    {
        zone_add(p, ZONE_SHOCK, m->x, m->y, 56, SPARK, i);
        party_blast(p, i, m->x, m->y, 56, 60, STATUS_STUN, 0, 50);
    }
}

void powers_shot(NetParty *p, int i, int j)
{
    if (has(p, i, POWER_SPLIT))
        hit_each(p, i, j, 88, false, 2, 45, ZONE_BOOM);
}

bool powers_twice(const NetParty *p, int i) { return has(p, i, POWER_TWICE); }

void powers_area(NetParty *p, int i, int x, int y)
{
    if (has(p, i, POWER_FIELD))
        zone_add(p, ZONE_ICE, x, y, 48, 5 * COMBAT_FPS, i);
}

void powers_drink(NetParty *p, int i)
{
    if (!has(p, i, POWER_SHARE))
        return;
    const PlayerPacket *a = &p->view.players[i];
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
    {
        const PlayerPacket *b = &p->view.players[k];
        if (k != i && b->id && b->zone == p->view.zone && fighter_alive(&p->heroes[k]) && !vow_dry(p, k)
            && distance2(a->x, a->y, b->x, b->y) <= MATE_RANGE * MATE_RANGE)
        {
            fighter_heal(&p->heroes[k], p->heroes[k].stats.value[STAT_HP] * 2 / 5);
            zone_add(p, ZONE_SOUL, b->x, b->y, 16, SPARK, i);
        }
    }
}

void powers_kill(NetParty *p, int j)
{
    int i = p->hitter[j];
    const ArenaMob *m = &p->view.mobs[j];
    if (!p->view.players[i].id)
        return;
    if (has(p, i, POWER_BURST))
    {
        zone_add(p, ZONE_BOOM, m->x, m->y, 48, SPARK, i);
        party_blast(p, i, m->x, m->y, 48, 130, STATUS_NONE, 0, 0);
    }
    else if (has(p, i, POWER_PLAGUE) && p->venom[j])
    {
        zone_add(p, ZONE_VENOM, m->x, m->y, 72, SPARK, i);
        party_blast(p, i, m->x, m->y, 72, 30, STATUS_POISON,
                    p->venom[j], 5 * COMBAT_FPS);
    }
}

#define FUSE_POWER 130 // A robbanás a szörnyeknek, a tulajdonosa támadásának %-a
static void explode(NetParty *p, Zone *z)
{
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &p->view.players[i];
        if (a->id && a->zone == p->view.zone && distance2(a->x, a->y, z->x, z->y) <= z->radius * z->radius)
            party_scald(p, i, 24);
    }
    int x = z->x, y = z->y, radius = z->radius, owner = z->owner;
    z->kind = ZONE_BOOM;
    z->left = SPARK / ZONE_TICKS;
    // A vadonban a szörnyeket is éri: bele lehet csalni őket.
    if (indoor(y >> 4) || !p->view.players[owner].id)
        return;
    party_blast(p, owner, x, y, radius, FUSE_POWER, STATUS_NONE, 0, 0);
    element_area(p, owner, x, y, radius, EL_FIRE);
}

static void zones_tick(NetParty *p)
{
    for (int k = 0; k < ZONES; k++)
    {
        Zone *z = &p->view.live.zones[k];
        if (!z->kind)
            continue;
        if (p->powers.clock % ZONE_TICKS == 0 && !--z->left)
        {
            if (z->kind == ZONE_FUSE)
                explode(p, z);
            else
                *z = (Zone){ 0 };
            continue;
        }
        if ((p->powers.clock + k * 7) % 30 || !p->view.players[z->owner].id)
            continue;
        if (z->kind == ZONE_FIRE)
        {
            party_blast(p, z->owner, z->x, z->y, z->radius, 35, STATUS_NONE, 0, 0);
            element_area(p, z->owner, z->x, z->y, z->radius, EL_FIRE);
        }
        else if (z->kind == ZONE_ICE)
        {
            party_blast(p, z->owner, z->x, z->y, z->radius, 15, STATUS_SLOW, 55, 45);
            element_area(p, z->owner, z->x, z->y, z->radius, EL_ICE);
        }
    }
}

static bool angry(const NetParty *p, int j)
{
    return j == BOSS ? boss_fighting(&p->view.boss) : p->view.mobs[j].state & MOB_ANGRY;
}

void powers_tick(NetParty *p)
{
    PowerBrain *b = &p->powers;
    if (++b->clock >= 120)
        b->clock = 0;
    zones_tick(p);
    for (int j = 0; j < MOB_COUNT; j++)
    {
        const StatusEffect *poison = &p->enemy[j].statuses[STATUS_POISON];
        p->venom[j] = poison->frames_left ? poison->value : 0;
    }
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &p->view.players[i];
        Fighter *hero = &p->heroes[i];
        if (!a->id)
        {
            b->refuse[i] = b->trail[i] = 0;
            continue;
        }
        if (b->refuse[i])
            b->refuse[i]--;
        if (a->zone != p->view.zone)
            continue;
        if (!fighter_alive(hero))
        {
            if (p->down[i] < 3 && !b->refuse[i] && has(p, i, POWER_REFUSE))
            {
                b->refuse[i] = 60 * COMBAT_FPS;
                hero->hp = hero->stats.value[STAT_HP] * 3 / 10;
                fighter_add_status(hero, STATUS_GUARD, 60, 90);
                zone_add(p, ZONE_SOUL, a->x, a->y, 40, 2 * SPARK, i);
            }
            continue;
        }
        if (b->trail[i] && --b->trail[i] % 6 == 0)
            zone_add(p, ZONE_FIRE, a->x, a->y, 16, 3 * COMBAT_FPS, i);
        bool blade = has(p, i, POWER_BLADE) && b->clock % 40 == 0;
        bool stab = has(p, i, POWER_STAB) && p->view.rewards[i].evade;
        for (int j = 0; (blade || stab) && j < MOB_COUNT; j++)
        {
            const ArenaMob *m = &p->view.mobs[j];
            int reach = blade ? 40 : 20;
            if (!fighter_alive(&p->enemy[j]) || distance2(a->x, a->y, m->x, m->y) > reach * reach
                || (blade && !angry(p, j)) || (stab && b->stabbed[i] & 1 << j))
                continue;
            b->stabbed[i] |= 1 << j;
            party_harm(p, i, j, blade ? 30 : 120);
        }
    }
}
