#include "agenda.h"

#include <stdio.h>

#include "fx.h"
#include "net_party.h"
#include "panel.h"
#include "quests.h"
#include "regions.h"
#include "town.h"

#define PASSING 16 // Ennyi mezőről szól, hogy itt leadható
#define LEFT    40 // Ennyiről megint szólhat

static Agenda known[LOG_ROOM];
static uint32_t about[LOG_ROOM]; // Melyik állapotról szól
static uint16_t told;

static void open_air(int *x, int *z)
{
    if (!indoor(*z))
        return;
    const Passage *gate = &gates[inner_gate(*x, *z)];
    *x = gate->x;
    *z = gate->z;
}

static void look(int slot)
{
    const Quest *q = journal_at(&journal_mine, slot);
    const LogEntry *e = &journal_mine.log[slot];
    const PlayerPacket *me = &net_party()->players[net_local_slot()];
    Agenda *a = &known[slot];
    int x = me->x / 16, z = me->y / 16, to_x, to_z;
    about[slot] = e->id | e->count << 16 | (uint32_t)e->state << 24;
    *a = (Agenda){ .far = AGENDA_ANYWHERE };
    if (!q)
        return;
    if (!town_goal(slot, x, z, &to_x, &to_z))
    {
        if (q->kind < Q_EVENT)
            *a = (Agenda){ x, z, AGENDA_HERE }; // Épp a helyén állok
        return;
    }
    open_air(&x, &z);
    open_air(&to_x, &to_z);
    *a = (Agenda){ to_x, to_z, fx_sqrt_int((to_x - x) * (to_x - x) + (to_z - z) * (to_z - z)) };
}

const Agenda *agenda_at(int slot)
{
    const LogEntry *e = &journal_mine.log[slot];
    if (about[slot] != (e->id | e->count << 16 | (uint32_t)e->state << 24))
        look(slot);
    return &known[slot];
}

static int weight(int slot)
{
    int far = agenda_at(slot)->far;
    bool failed = journal_mine.log[slot].state & LOG_FAILED;
    return (far < 0 ? 20000 : far) + (failed ? 80000 : journal_ready(&journal_mine, slot) ? 0 : 40000);
}

int agenda_order(int8_t out[LOG_ROOM])
{
    int n = 0;
    for (int slot = 0; slot < LOG_ROOM; slot++)
    {
        if (!journal_at(&journal_mine, slot))
            continue;
        int at = n++;
        for (; at && weight(out[at - 1]) > weight(slot); at--)
            out[at] = out[at - 1];
        out[at] = slot;
    }
    return n;
}

int agenda_first(void)
{
    int8_t order[LOG_ROOM];
    return agenda_order(order) ? order[0] : 0;
}

int agenda_ready(void)
{
    int n = 0;
    for (int slot = 0; slot < LOG_ROOM; slot++)
        n += journal_at(&journal_mine, slot) && journal_ready(&journal_mine, slot);
    return n;
}

void agenda_tick(int tracked)
{
    static uint8_t clock;
    static char text[80];
    if (++clock % 4)
        return;
    int slot = clock / 4 % LOG_ROOM; // Másodpercenként mindegyik sorra kerül
    look(slot);
    const Quest *q = journal_at(&journal_mine, slot);
    int far = known[slot].far;
    if (!q || far < 0 || far > LEFT || !journal_ready(&journal_mine, slot))
        told &= ~(1 << slot);
    else if (slot != tracked && far <= PASSING && !(told >> slot & 1) && !panel_fighting() && !town_talking() && panel_free(text))
    {
        told |= 1 << slot;
        snprintf(text, sizeof(text), "Itt leadható: %s", journal_host(&journal_mine, slot));
        panel_notice(text);
    }
}
