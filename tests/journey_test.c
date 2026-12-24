// Mennyit érnek a kezdővidékek: egy vidék minden küldetése a közben legyőzött
// szörnyekkel együtt a 9-10. szintig visz, és közben sosem ugrik túl nagyot az
// ajánlott szint. Futtatás: make test

#include <assert.h>
#include <stdio.h>

#include "content.h"
#include "journal.h"
#include "prizes.h"
#include "stats.h"

static Progress me;
static int kills;

static void fight(int kind, int level, int count)
{
    for (; count > 0; count--, kills++)
        progress_add_xp(&me, xp_for_kill(content_mob(kind), level, me.level));
}

// Mindig a legkönnyebb elvállalhatót csinálja. road: ennyi szörny két feladat közt.
static int region(int region, int road)
{
    static Journal j;
    j = (Journal){ 0 };
    me = (Progress){ .class_id = CLASS_WARRIOR, .level = 1 };
    kills = 0;
    int worst = 0, done = 0;
    for (;;)
    {
        const Quest *next = NULL;
        for (int i = 0; i < quest_count; i++)
        {
            const Quest *q = quest_at(i);
            if (quest_region(q->id) == region && journal_offered(&j, q->id, me.level) && (!next || q->level < next->level))
                next = q;
        }
        if (!next)
            break;
        done++;
        if (next->level - me.level > worst)
            worst = next->level - me.level;
        fight(MOB_WOLF, next->level, road);
        if (next->mob)
            fight(next->mob, next->level, next->kind == Q_DROP ? next->count * 2 : next->count);
        progress_add_xp(&me, prize_xp(next));
        j.done[next->id >> 5] |= 1u << (next->id & 31);
    }
    printf("  %-14s %2d küldetés, %3d ellenfél, a végén %2d. szint, lemaradás legfeljebb %d\n", region_title(region), done, kills, me.level, worst);
    int all = 0;
    for (int i = 0; i < quest_count; i++)
        all += quest_region(quest_at(i)->id) == region;
    assert(done == all); // Nem marad elérhetetlen
    return worst;
}

int main(void)
{
    for (int r = REGIO_GREEN; r <= REGIO_FROST; r++)
    {
        assert(region(r, 4) <= 1);
        assert(me.level >= 9 && me.level <= 12);
        assert(region(r, 1) <= 3); // Aki alig harcol, az se akad el
    }
    puts("A három kezdővidék végigjátszható.");
    return 0;
}
