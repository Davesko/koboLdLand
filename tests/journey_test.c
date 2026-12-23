// Végigviszi a történetet számokban: elég tapasztalat jön-e a főszálból, a
// mellékfeladatokból és az útközbeni harcból az 50. szintig. Futtatás: make test

#include <assert.h>
#include <stdio.h>

#include "content.h"
#include "hall.h"
#include "journal.h"
#include "nodes.h"
#include "packs.h"
#include "regions.h"
#include "stats.h"
#include "world.h"

static Progress me;
static int kills;

static void fight(int kind, int level, int count)
{
    for (; count > 0; count--, kills++)
        progress_add_xp(&me, xp_for_kill(content_mob(kind), level, me.level));
}

// Ennyi szörnyet győz le két feladat közt, útközben. Magasabb szinten több idő
// telik egy tájon. A legrosszabb lemaradást adja vissza szintben.
static int journey(int first, int more, bool sides, bool report)
{
    me = (Progress){ .class_id = CLASS_WARRIOR, .level = 1 };
    kills = 0;
    Journal j = { 0 };
    int worst = 0;
    for (const Quest *q; (q = journal_current(&j, LINE_MAIN));)
    {
        if (q->level - me.level > worst)
            worst = q->level - me.level;
        const Chapter *c = &chapters[chapter_of(j.stage[LINE_MAIN])];
        if (report && c->first == j.stage[LINE_MAIN])
            printf("  %-20s %2d-%2d. szint: %2d. szinten érkezik, eddig %d ellenfél\n", c->title, c->low, c->high, me.level, kills);
        fight(MOB_WOLF, q->level, first + q->level * more / 10);
        int hall = q->mob ? hall_index(q->mob) : -1;
        if (hall >= 0)
        {
            fight(MOB_WOLF, q->level, 6); // Az őrség két hulláma
            fight(q->mob, q->level, 1);
        }
        else if (q->mob)
            fight(q->mob, q->level, q->count);
        progress_add_xp(&me, q->xp);
        j.stage[LINE_MAIN]++;
        // Ami mellékfeladat a szintjének való, azt is megcsinálja.
        for (int line = 1; line < LINES && sides; line++)
            for (const Quest *s; (s = journal_current(&j, line)) && journal_offered(&j, line) && s->level <= me.level && !s->squad;)
            {
                if (s->mob && s->mob < KILL_EVENT)
                    fight(s->mob, s->level, s->count);
                progress_add_xp(&me, s->xp);
                j.stage[line]++;
            }
    }
    if (report)
        printf("  A végén %d. szintű, %d ellenfelet győzött le, legfeljebb %d szinttel maradt el.\n", me.level, kills, worst);
    return worst;
}

int main(void)
{
    world_init();
    nodes_init();
    journal_init();
    // Mindig akad hova menni: a fejezetek szintben egymásba érnek.
    for (int stage = 0; stage < STAGES; stage++)
    {
        const Chapter *c = &chapters[chapter_of(stage)];
        Journal j = { .stage[LINE_MAIN] = stage };
        const Quest *q = journal_current(&j, LINE_MAIN);
        assert(q->level >= c->low && q->level <= c->high);
        assert(!stage || q->level <= c->high + 1);
        // A célja addigra már nyitva van.
        if (story_need(q->x, q->z) > stage)
            printf("Zárt hely: %d. %s (%d)\n", stage, q->title, story_need(q->x, q->z));
        assert(story_need(q->x, q->z) <= stage);
    }
    puts("Mindent megcsinál:");
    int all = journey(3, 4, true, true);
    assert(me.level == LEVEL_MAX && all <= 1);
    puts("Csak a főszál, több harccal:");
    int main_only = journey(3, 7, false, true);
    assert(me.level == LEVEL_MAX && main_only <= 2);
    puts("A történet az 50. szintig végigjátszható.");
    return 0;
}
