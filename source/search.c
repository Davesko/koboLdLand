#include "search.h"

#include "packs.h"
#include "party_quest.h"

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

int search_line(const Journal *j, int kind)
{
    for (int line = 0; line < LINES; line++)
        if (kind && journal_game(j, line) && journal_current(j, line)->mob == kind)
            return line;
    return -1;
}

void search_leave_body(NetParty *p, int i, const ArenaMob *m)
{
    CraftSeat *seat = &p->view.craft.seats[i];
    int kind = mob_base(m->kind);
    bool wanted = search_line(&p->view.rewards[i].journal, kind) >= 0;
    // A küldetéshez kellő tetemet egy mellékes elit nem írhatja felül.
    if (!wanted && (!mob_elite(m) || search_line(&p->view.rewards[i].journal, seat->body) >= 0))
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
    Journal *j = &p->view.rewards[i].journal;
    CraftSeat *seat = &p->view.craft.seats[i];
    if (a->action != SEARCH)
        return false;
    if (a->arg2 < SEARCH_PASS || a->arg2 > 100 || !fighter_alive(&p->heroes[i]) || party_in_fight(p, i))
        return true;
    if (a->arg != SEARCH_BODY)
    {
        int x = 0, z = 0;
        if (!journal_game(j, a->arg) || journal_current(j, a->arg)->mob)
            return true;
        journal_spot(j, a->arg, &x, &z);
        if (near(a, x * 16 + 8, z * 16 + 8))
            quest_solved(p, i, a->arg);
        return true;
    }
    if (!seat->body || !near(a, seat->body_x, seat->body_y))
        return true;
    int line = search_line(j, seat->body);
    if (line >= 0)
        quest_solved(p, i, line);
    if (seat->body_level & MOB_ELITE)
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
