#include "quest_share.h"

#include <stdio.h>

#include "net.h"
#include "party_quest.h"

int quest_share_line(void)
{
    const HostPacket *v = net_party();
    int me = net_local_slot();
    const PlayerPacket *a = &v->players[me];
    const Journal *mine = &v->rewards[me].journal;
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
    {
        const PlayerPacket *b = &v->players[k];
        int dx = a->x - b->x, dy = a->y - b->y;
        if (k == me || !a->id || !b->id || a->zone != b->zone || dx * dx + dy * dy > QUEST_RANGE * QUEST_RANGE)
            continue;
        const Journal *mate = &v->rewards[k].journal;
        for (int line = 0; line < LINES; line++)
            if (mate->stage[line] == mine->stage[line] && journal_taken(mate, line) && journal_offered(mine, line))
                return line;
    }
    return -1;
}

const char *quest_share_hint(void)
{
    static char text[64];
    int line = quest_share_line();
    if (line < 0)
        return NULL;
    snprintf(text, sizeof(text), "Én is: %s", journal_current(&net_party()->rewards[net_local_slot()].journal, line)->title);
    return text;
}

int quest_share_accept(void)
{
    int line = quest_share_line();
    if (line < 0 || net_craft_busy())
        return -1;
    net_craft_action(ACCEPT + line, 0, 0);
    return line;
}
