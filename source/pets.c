#include "pets.h"

#include "fx.h"
#include <stddef.h>

#include "net_party.h"

static const MountDef mounts[] = {
    { 0 },
#define MOUNT(id, key, name, level, price, speed, flies, swims, seat, text) \
    { name, level, price, speed, flies, swims, seat, text },
#define COMPANION(...)
#include "pets.def"
#undef MOUNT
#undef COMPANION
};
static const PetDef pets[] = {
    { 0 },
#define MOUNT(...)
#define COMPANION(id, key, name, level, price, rest, value, text) { name, level, price, rest, value, text },
#include "pets.def"
#undef MOUNT
#undef COMPANION
};
_Static_assert(sizeof(mounts) / sizeof(mounts[0]) == MOUNT_COUNT + 1, "MOUNT_COUNT");
_Static_assert(sizeof(pets) / sizeof(pets[0]) == PET_COUNT + 1, "PET_COUNT");

const MountDef *mount_def(int id) { return id > 0 && id <= MOUNT_COUNT ? &mounts[id] : NULL; }
const PetDef *pet_def(int id) { return id > 0 && id <= PET_COUNT ? &pets[id] : NULL; }

int pets_coins(int pet, int garas)
{
    return pet == PET_MAGPIE ? garas * (100 + pets[PET_MAGPIE].value) / 100 : garas;
}

// A legközelebbi, már harcoló ellenfél. Békés táborra a kísérő sem ugrik rá.
static int prey(const NetParty *p, int i, int range)
{
    const PlayerPacket *a = &p->view.players[i];
    int best = range * range, found = -1;
    for (int m = 0; m < MOB_COUNT; m++)
    {
        const ArenaMob *mob = &p->view.mobs[m];
        int d = fx_span2(mob->x, mob->y, a->x, a->y);
        if (mob->hp && !mafia_peace(&p->view.live.mafia, m) && (mob->state & MOB_ANGRY || a->lock == m + 1) && d < best)
        {
            best = d;
            found = m;
        }
    }
    return found;
}

void pets_tick(NetParty *p)
{
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &p->view.players[i];
        int id = a->pet & 15;
        const PetDef *pet = pet_def(id);
        Fighter *hero = &p->heroes[i];
        if (!a->id || !pet || !pet->rest || !fighter_alive(hero) || !pal_up(p, i))
        {
            p->pet_clock[i] = 0;
            continue;
        }
        if (++p->pet_clock[i] < pet->rest * COMBAT_FPS)
            continue;
        p->pet_clock[i] = 0;
        int target = -1;
        if (id == PET_WOLF || id == PET_GHOST)
        {
            target = party_aloft(p, i) ? -1 : prey(p, i, 96);
            if (target < 0)
            {
                p->pet_clock[i] = pet->rest * COMBAT_FPS - 1; // Készen áll, várja a következőt
                continue;
            }
        }
        switch (id)
        {
            case PET_MOTH:
                fighter_heal(hero, hero->stats.value[STAT_HP] * pet->value / 100);
                break;
            case PET_FOX:
                party_mana(p, i, pet->value);
                break;
            case PET_TURTLE:
                fighter_add_status(hero, STATUS_GUARD, pet->value, 4 * COMBAT_FPS);
                break;
            case PET_WOLF:
                pal_bitten(p, i, target);
                party_blast(p, i, p->view.mobs[target].x, p->view.mobs[target].y, 6, pet->value, STATUS_NONE, 0, 0);
                break;
            case PET_GHOST:
                pal_bitten(p, i, target);
                party_blast(p, i, p->view.mobs[target].x, p->view.mobs[target].y, 6, 20, STATUS_SLOW, pet->value,
                            3 * COMBAT_FPS);
                break;
        }
    }
}
