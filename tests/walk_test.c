// Minden küldetéshelyre, táborhoz, lelőhelyre, pihenőhöz és kapuhoz el lehet-e jutni gyalog.

#include <stdio.h>
#include <string.h>

#include "baked.h"
#include "journal.h"
#include "regions.h"
#include "walk.h"
#include "world.h"

static int failures;

static void check(const char *what, const char *name, int number, int x, int z)
{
    if (walk_reach(x, z))
        return;
    printf("Gyalog nem elérhető: %s %d %s (%d %d)\n", what, number, name, x, z);
    failures++;
}

int main(void)
{
    int x, z;
    regions_init();
    world_init();
    nodes_init();
    static Pit pits[PIT_MAX];
    memcpy(pits, baked()->pits, sizeof(pits));
    int traps = walk_init(pits, false); // Az igazi mozgással a make bake keres, azt a test-baked nézi
    if (traps)
        printf("%d gödörből nincs kiút: make bake\n", traps);
    failures += traps;
    for (int i = 0; i < quest_count; i++)
    {
        const Quest *q = quest_at(i);
        if (q->kind == Q_TALK || q->kind == Q_RUSH || q->kind >= Q_EVENT || q->hall)
            continue;
        for (int step = 0; step < (q->kind == Q_TRAIL ? q->count : 1); step++)
        {
            quest_spot(q, step, &x, &z);
            check("küldetés", q->title, q->id, x, z);
        }
        for (int k = 0; q->kind == Q_PICK && k < PICK_SPOTS(q); k++)
        {
            quest_item_spot(q, k, &x, &z);
            check("holmi", q->title, q->id, x, z);
        }
    }
    for (int i = 0; i < gate_count; i++)
        check("kapu", gates[i].label, i, gates[i].x, gates[i].z);
    for (int i = 0; i < baked()->camp_count; i++)
        check("tábor", "", i, baked_camps()[i].x, baked_camps()[i].z);
    for (int i = 0; i < baked()->node_count; i++)
        if (baked_nodes()[i].group != GROUP_CHEST) // Pár rejtett láda a repülőké
            check("lelőhely", "", i, baked_nodes()[i].x, baked_nodes()[i].z);
    for (int i = 0; i < baked()->rest_count; i++)
        check("pihenő", "", i, baked_rests()[i].x, baked_rests()[i].z);
    for (int i = 0; i < station_count; i++)
        check("műhely", "", i, stations[i].x, stations[i].z);
    if (!failures)
        printf("Mindenhova el lehet jutni gyalog\n");
    return failures != 0;
}
