#include "pals.h"

#include <string.h>

#include "fx.h"
#include "net_party.h"
#include "packs.h"

#define SHARE 60 // A gazdája sebének ennyi százaléka

void pals_reset(NetParty *p, int i)
{
    memset(p->pals[i], 0, sizeof(p->pals[i]));
    p->pal_calm[i] = 0;
    p->view.live.pals[i] = 0;
}

int pal_rest(int state) { return state > PAL_FULL ? state - PAL_FULL : 0; }
int pal_max(int level) { return 60 + 12 * level; }

int pal_life(int state, int level)
{
    if (!state || pal_rest(state))
        return 0;
    int life = pal_max(level) * state / PAL_FULL;
    return life ? life : 1;
}

bool pal_up(const NetParty *p, int i)
{
    int state = p->view.live.pals[i];
    return state && !pal_rest(state);
}

static void hurt(NetParty *p, int i, int loss)
{
    Pal *pal = &p->pals[i][0];
    p->pal_calm[i] = 0;
    if (pal->hp > loss)
        pal->hp -= loss;
    else
    {
        pal->hp = 0;
        pal->rest = PAL_REST;
    }
}

void pal_bitten(NetParty *p, int i, int mob)
{
    const PlayerPacket *a = &p->view.players[i];
    const ArenaMob *m = &p->view.mobs[mob];
    if (!pal_up(p, i) || !p->pals[i][0].hp)
        return;
    int loss = 6 + fx_clamp(mob_level(m) - p->view.rewards[i].progress.level, -3, 6);
    if (lord_kind(m->kind) || giant_kind(m->kind) || mob_elite(m))
        loss += 3;
    if (a->mate) // Megnőve többet bír
        loss -= beast_stage(a->mate_level);
    hurt(p, i, loss);
}

// A most kint lévő kerül előre, a legrégebben látottat felejti el.
static void front(Pal list[PAL_MEMORY], int key)
{
    int k = 0;
    while (k < PAL_MEMORY - 1 && list[k].key != key)
        k++;
    Pal pal = list[k].key == key ? list[k] : (Pal){ .key = key, .hp = PAL_FULL };
    for (; k > 0; k--)
        list[k] = list[k - 1];
    list[0] = pal;
}

static void second(NetParty *p, int i, bool out)
{
    if (p->pal_calm[i] < PAL_CALM)
        p->pal_calm[i]++;
    for (int k = 0; k < PAL_MEMORY; k++)
    {
        Pal *pal = &p->pals[i][k];
        if (!pal->key)
            continue;
        if (pal->rest)
        {
            if (!--pal->rest)
                pal->hp = PAL_FULL / 2;
        }
        else if (k || !out || p->pal_calm[i] == PAL_CALM)
            pal->hp = pal->hp > PAL_FULL - 4 ? PAL_FULL : pal->hp + 4;
    }
}

void pals_tick(NetParty *p)
{
    bool beat = ++p->pal_clock >= COMBAT_FPS;
    if (beat)
        p->pal_clock = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &p->view.players[i];
        const Fighter *hero = &p->heroes[i];
        const NetReward *r = &p->view.rewards[i]; // Még az előző képkocka élete
        int key = !a->id ? 0 : a->mate ? a->mate_hue << 8 | a->mate : a->pet & 15;
        Pal *pal = &p->pals[i][0];
        if (key && pal->key != key)
            front(p->pals[i], key);
        // Ha a páncélcsere miatt lett kevesebb, az nem seb.
        int max = hero->stats.value[STAT_HP], lost = r->hp - hero->hp;
        if (key && pal->hp && lost > 0 && max > 0 && r->max_hp == max)
            hurt(p, i, fx_clamp(lost * SHARE / max, 1, PAL_FULL));
        if (beat && a->id)
            second(p, i, key);
        p->view.live.pals[i] = !key ? 0 : pal->rest ? PAL_FULL + pal->rest : pal->hp;
    }
}
