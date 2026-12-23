#include "party_quest.h"

#include "stats.h"

static bool active(const NetParty *p, int i)
{
    return p->view.players[i].id && p->view.players[i].zone == p->view.zone;
}

bool quest_near(const NetParty *p, int i, int k)
{
    const PlayerPacket *a = &p->view.players[i], *b = &p->view.players[k];
    int dx = a->x - b->x, dy = a->y - b->y;
    return i != k && active(p, i) && active(p, k) && dx * dx + dy * dy <= QUEST_RANGE * QUEST_RANGE;
}

static Journal *journal(NetParty *p, int i) { return &p->view.rewards[i].journal; }

// Ugyanannál a feladatnál tart, és el is vállalta.
static bool same(NetParty *p, int i, int k, int line)
{
    const Journal *a = journal(p, i), *b = journal(p, k);
    return quest_near(p, i, k) && a->stage[line] == b->stage[line] && journal_taken(b, line);
}

void quest_visit(NetParty *p, int i, int mates)
{
    Journal *j = journal(p, i), old = *j;
    const PlayerPacket *a = &p->view.players[i];
    journal_update(j, a->x, a->y, 0, mates);
    for (int line = 0; line < LINES; line++)
        for (int k = 0; k < NET_MAX_PLAYERS && j->count[line] > old.count[line]; k++)
            if (same(p, i, k, line) && journal(p, k)->count[line] < j->count[line])
                journal(p, k)->count[line] = j->count[line];
}

void quest_solved(NetParty *p, int i, int line)
{
    if (!journal_solve(journal(p, i), line))
        return;
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
        if (same(p, i, k, line))
            journal_solve(journal(p, k), line);
}

void quest_helpers(NetParty *p, int i, int stage)
{
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
    {
        if (!quest_near(p, i, k) || journal(p, k)->stage[LINE_MAIN] <= stage)
            continue;
        int level = p->view.rewards[k].progress.level;
        party_gain(p, k, xp_to_next(level) * 6 / 100, 20 + 4 * level);
        party_event(p, k, EVENT_HELP);
    }
}

// Egy szint még nem lemaradás: közös ölésnél így mindenki egyformán kap.
bool quest_behind(const NetParty *p, int i)
{
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
        if (k != i && active(p, k) && active(p, i)
            && p->view.rewards[k].progress.level > p->view.rewards[i].progress.level + 1)
            return true;
    return false;
}
