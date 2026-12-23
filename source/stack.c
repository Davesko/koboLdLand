#include "stack.h"

#include "fx.h"
#include "net_party.h"

void stack_tick(NetParty *p)
{
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
        if (p->stacks.list[k].left)
            p->stacks.list[k].left--;
}

static int dist2(int x, int y, int a, int b) { return fx_span2(x, y, a, b); }

static bool anyone(const NetParty *p, int x, int y, int radius)
{
    for (int j = 0; j < MOB_COUNT; j++)
        if (fighter_alive(&p->enemy[j]) && !mafia_peace(&p->view.live.mafia, j) && dist2(x, y, p->view.mobs[j].x, p->view.mobs[j].y) <= radius * radius)
            return true;
    return false;
}

static void burst(NetParty *p, int i, const Stack *s)
{
    int power = STACK_POWER * (__builtin_popcount(s->who) - 1);
    // A sebzés egyszer jár, a hatások mind ráragadnak. A kábítás rövid marad.
    party_blast(p, i, s->x, s->y, s->radius, power, STATUS_NONE, 0, 0);
    if (s->effects & 1 << STATUS_SLOW)
        party_blast(p, i, s->x, s->y, s->radius, 10, STATUS_SLOW, 50, 180);
    if (s->effects & 1 << STATUS_POISON)
        party_blast(p, i, s->x, s->y, s->radius, 10, STATUS_POISON, 30, 240);
    if (s->effects & 1 << STATUS_STUN)
        party_blast(p, i, s->x, s->y, s->radius, 10, STATUS_STUN, 0, 45);
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
        if (s->who & 1 << k)
        {
            party_mana(p, k, 10);
            party_event(p, k, EVENT_FUSE);
        }
}

bool stack_land(NetParty *p, int i, const SkillDef *s, int x, int y)
{
    if (!s->radius || !s->damage_pct || s->target >= TARGET_SELF)
        return false;
    Stack *place = &p->stacks.list[0];
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
    {
        Stack *old = &p->stacks.list[k];
        int reach = old->radius > s->radius ? old->radius : s->radius;
        if (old->left < place->left)
            place = old;
        // Akkor olvad össze, ha az egyik közepe a másik körébe esik.
        if (!old->left || old->who & 1 << i || dist2(x, y, old->x, old->y) > reach * reach)
            continue;
        Stack both = { (old->x + x) / 2, (old->y + y) / 2, 0, STACK_WAIT, old->who | 1 << i,
                       old->effects | 1 << s->status };
        both.radius = reach * 5 / 4 > STACK_MAX_R ? STACK_MAX_R : reach * 5 / 4;
        if (!anyone(p, both.x, both.y, both.radius))
            continue;
        *old = both; // A harmadik és a negyedik is ráépülhet
        burst(p, i, &both);
        return true;
    }
    *place = (Stack){ x, y, s->radius, STACK_WAIT, 1 << i, 1 << s->status };
    return false;
}
