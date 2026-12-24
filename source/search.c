#include "search.h"

#include "journal.h"
#include "packs.h"

int search_game(int kind)
{
    switch (mob_habits(kind))
    {
        case MOB_SLIME: case MOB_SPORE: case MOB_PUFFER:
            return TASK_SCRUB; // Ami benne van, azt ki kell halászni
        case MOB_FROST: case MOB_WARDEN_ICE:
            return TASK_ICE;
        case MOB_BONES:
            return TASK_BONES;
        case MOB_WOLF: case MOB_LYNX: case MOB_RIMEWOLF: case MOB_HART: case MOB_MAGMA: case MOB_BAT:
            return TASK_PEEL; // Akinek jó a bőre
        default:
            return TASK_LOCK; // A többi zárt ládában hordja a zsákmányát
    }
}

void search_leave_body(NetParty *p, int i, const ArenaMob *m)
{
    CraftSeat *seat = &p->view.craft.seats[i];
    int kind = mob_base(m->kind);
    if (!mob_elite(m))
        return;
    seat->body = kind;
    seat->body_level = m->level;
    seat->body_x = m->x;
    seat->body_y = m->y;
    p->craft.body[i] = BODY_FRAMES;
}

static bool near(const PlayerPacket *a, int x, int y)
{
    int dx = a->x - x, dy = a->y - y;
    return dx * dx + dy * dy <= SEARCH_RANGE * SEARCH_RANGE;
}

static void plunder(NetParty *p, int i, int level, int score)
{
    const Progress *me = &p->view.rewards[i].progress;
    Item item = { 0 }, better;
    int rolls = score >= SEARCH_GREAT ? 3 : 1;
    for (int k = 0; k < rolls; k++) // Ügyes kézzel a legjobbat találja meg
        if (loot_roll(&p->rng, content_mob(MOB_WARDEN_ICE), me->level, me->class_id, &better)
            && (!item.base_id || better.rarity > item.rarity))
            item = better;
    if (item.base_id)
        party_give(p, i, &item);
    party_gain(p, i, 0, 20 + level * 4 + score / 2);
}

bool search_act(NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    CraftSeat *seat = &p->view.craft.seats[i];
    if (a->action != SEARCH)
        return false;
    if (a->arg2 < SEARCH_PASS || a->arg2 > 100 || a->arg != SEARCH_BODY || !fighter_alive(&p->heroes[i]) || party_in_fight(p, i))
        return true;
    if (!seat->body || !near(a, seat->body_x, seat->body_y))
        return true;
    plunder(p, i, seat->body_level & ~MOB_ELITE, a->arg2);
    seat->body = 0;
    p->craft.body[i] = 0;
    return true;
}

void search_tick(NetParty *p)
{
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        CraftSeat *seat = &p->view.craft.seats[i];
        if (seat->body && (!p->craft.body[i] || !--p->craft.body[i]))
            seat->body = 0;
        seat->body_left = (p->craft.body[i] + CRAFT_UNIT - 1) / CRAFT_UNIT;
    }
}
