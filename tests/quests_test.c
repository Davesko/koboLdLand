// A küldetések táblázatai: van-e gazdájuk, helyük, szörnyük, és végig lehet-e vinni őket.
// Futtatás: make test

#include <stdio.h>
#include <string.h>

#include "baked.h"
#include "camps.h"
#include "prowl.h"
#include "content.h"
#include "fx.h"
#include "journal.h"
#include "land.h"
#include "look.h"
#include "packs.h"
#include "regions.h"
#include "world.h"

static int failures;
#define CHECK(cond, what) \
    do { if (!(cond)) { failures++; printf("HIBA %s:%d: %s (%s)\n", __FILE__, __LINE__, #cond, what); } } while (0)

static bool dry(int x, int z)
{
    GroundId g = world_ground(x, z);
    int32_t wx = x * FX_ONE + FX_ONE / 2, wz = z * FX_ONE + FX_ONE / 2, px = wx, pz = wz;
    world_push_out(&px, &pz, FX(0.25));
    return g != GROUND_WATER && g != GROUND_LAVA && fx_length(px - wx, pz - wz) < FX(1);
}

static bool in_region(int region, int x, int z)
{
    int area = habitat(x, z);
    if (area == TOWN || area == CAVERN || region == REGIO_CLASS || region == REGIO_GROUP)
        return true;
    return region == REGIO_GREEN ? area == GREEN || area == GROVE || area == GEESE || area == SWAMP || area == GRAVES || area == COAST
         : region == REGIO_HART ? area == HARTWOOD
         : region == REGIO_FROST ? area == SNOWFIELD
         : region == REGIO_NIGHT ? area == DARKWOOD
         : region == REGIO_GOLD ? area == GOLDWOOD
         : region == REGIO_POCKET ? area == GREEN
         : region == REGIO_ASH ? area == FIRE
         : region == REGIO_DEEP ? area == DEPTHS
         : region == REGIO_DESERT ? area == DESERT
         : region == REGIO_LAVA ? area == LAVAFIELD
         : region == REGIO_SMOKE ? area == DREAM
         : region == REGIO_JUNGLE ? area == JUNGLE
         : region == REGIO_ABYSS ? area == ABYSS
         : region == REGIO_ICE ? area == ICE
         : region == REGIO_BLACK ? area == BLACK_ICE
         : region == REGIO_ASHTRAY ? area == ASHTRAY
         : area == AMBER || area == STORMPEAK;
}

static void test_table(void)
{
    static bool seen[QUEST_MAX];
    int kinds[Q_KINDS] = { 0 }, games = 0;
    for (int i = 0; i < quest_count; i++)
    {
        const Quest *q = quest_at(i);
        CHECK(q->id > 0 && q->id < QUEST_MAX && !seen[q->id], q->title);
        CHECK(!q->after || seen[q->after], "az előzménye előbb áll");
        CHECK(!q->after || quest_region(q->after) == quest_region(q->id), q->title);
        seen[q->id] = true;
        CHECK(region_title(quest_region(q->id))[0], q->title);
        CHECK(q->level >= 1 && q->level <= LEVEL_MAX, q->title);
        CHECK(strlen(q->title) <= 40 && strlen(q->story) <= 60 && strlen(q->goal) <= 60, q->title);
        kinds[q->kind]++;
        games += q->game != TASK_NONE;
        CHECK((q->kind == Q_PICK) <= (q->count + 3 <= 16), "tizenhat bitben fér el a holmi");
        if (q->mob)
            CHECK(content_mob(q->mob), q->title);
        if (q->kind == Q_TALK || q->kind == Q_RUSH || q->kind >= Q_EVENT || q->hall)
            continue;
        for (int step = 0; step < (q->kind == Q_TRAIL ? q->count : 1); step++)
        {
            int x, z;
            quest_spot(q, step, &x, &z);
            if (!dry(x, z) || !in_region(quest_region(q->id), x, z) || indoor(z))
                printf("%d. %s, %d. pont: %d %d, vidék %d\n", q->id, q->title, step, x, z, habitat(x, z)), failures++;
        }
        if (q->kind == Q_KILL || q->kind == Q_DROP || q->kind == Q_SKIN)
        {
            // Az elsőnek közel kell lennie, és legyen még belőle a környéken.
            int from_x, from_z, x, z, near = 0;
            quest_spot(q, 0, &x, &z);
            from_x = x, from_z = z;
            int mobs[2] = { 0 }; // A jel közeli és távoli körzetében, lásd prowl.c
            for (int c = 0; c < baked()->camp_count; c++)
            {
                const Camp *camp = &baked_camps()[c];
                near += camp->kind == q->mob && fx_length((camp->x - from_x) * 16, (camp->z - from_z) * 16) / 16 < 110 && camp->level <= q->level + 4;
                if (camp->kind == q->mob && !camp->chief && camp->level > q->level + 2
                    && fx_length((camp->x - from_x) * 16, (camp->z - from_z) * 16) / 16 < 25)
                    printf("%d. %s: %d. szintű küldetés, %d. szintű tábor\n", q->id, q->title, q->level, camp->level), failures++;
                if (camp->kind == q->mob)
                    for (int far = 0; far < 2; far++)
                        if (fx_length((camp->x - from_x) * 16, (camp->z - from_z) * 16) / 16 < (far ? PROWL_FAR : PROWL_NEAR)
                            && (!far || camp->level <= q->level + PROWL_OVER))
                            mobs[far] += camp->count;
            }
            int need = q->kind == Q_DROP ? q->count * 3 : q->count; // A holmi legkésőbb a harmadiknál esik
            if (mobs[0] < need && mobs[1] < need)
                printf("%d. %s: %d kell, közel %d, távolabb %d\n", q->id, q->title, need, mobs[0], mobs[1]), failures++;
            if (near < 2)
                printf("%d. %s: csak %d tábor (%d %d)\n", q->id, q->title, near, x, z), failures++;
        }
        for (int k = 0; q->kind == Q_PICK && k < PICK_SPOTS(q); k++)
        {
            int x, z, a, b;
            quest_item_spot(q, k, &x, &z);
            CHECK(dry(x, z), q->title);
            for (int m = 0; m < k; m++)
            {
                quest_item_spot(q, m, &a, &b);
                if (a == x && b == z)
                    printf("%d. %s: egymáson a %d. és %d. holmi\n", q->id, q->title, k, m), failures++;
            }
        }
    }
    printf("%d küldetés, %d kisjátékos\n", quest_count, games);
    for (int k = 0; k < Q_KINDS; k++)
        CHECK(kinds[k] || k == Q_VISIT, "minden feladatfajta előfordul");
}

// Egy csarnokban két hullám őr és egy főellenség van: ennyiből bármilyen szerencsével meg kell lennie.
static void test_halls(void)
{
    static Journal j;
    for (int i = 0; i < quest_count; i++)
    {
        const Quest *q = quest_at(i);
        if (!q->hall || (q->kind != Q_KILL && q->kind != Q_DROP))
            continue;
        memset(&j, 0, sizeof(j));
        j.log[0].id = q->id; // Kasztküldetést és folytatást nem lehetne üres naplóval felvenni
        for (int k = 0; k < (q->count > 1 ? 7 : 1); k++)
            journal_kill(&j, q->mob, q->hall, 0);
        CHECK(journal_ready(&j, 0), q->title);
    }
}

// Mindet el lehet vállalni, be lehet fejezni és le lehet adni, egyszer.
static void test_log(void)
{
    static Journal j;
    memset(&j, 0, sizeof(j));
    for (int i = 0; i < quest_count; i++)
    {
        const Quest *q = quest_at(i);
        CHECK(journal_take(&j, q->id, q->level) >= 0, q->title);
        int slot = journal_slot(&j, q->id), x, z;
        CHECK(journal_take(&j, q->id, q->level) < 0, "kétszer nem");
        for (int turn = 0; turn < 400 && !journal_ready(&j, slot); turn++)
            switch (q->kind)
            {
                case Q_VISIT: case Q_TRAIL: quest_spot(q, j.log[slot].count, &x, &z); journal_visit(&j, x, z); break;
                case Q_KILL: case Q_DROP: journal_kill(&j, q->mob, q->hall, turn * 2654435761u); break;
                case Q_SKIN: if (!journal_solve(&j, slot)) journal_kill(&j, q->mob, q->hall, 0); break;
                case Q_PLAY: journal_solve(&j, slot); break;
                case Q_EVENT: case Q_CAST: case Q_COMBO: case Q_DODGE: case Q_BREAK: journal_note(&j, q->kind); break;
                case Q_DEFEND: case Q_SUMMON: j.log[slot].state |= LOG_BUSY; journal_kill(&j, q->mob, q->hall, 0); break;
                default: journal_add(&j, slot, 1); break;
            }
        CHECK(journal_ready(&j, slot), q->title);
        CHECK(journal_claim(&j, slot) == q && journal_done(&j, q->id), q->title);
        CHECK(!journal_offered(&j, q->id, LEVEL_MAX), "leadva nem jön vissza");
    }
    // Lejáró idő, eldobás, tele napló, magas szintű küldetés.
    memset(&j, 0, sizeof(j));
    for (int i = 0; i < quest_count; i++)
    {
        const Quest *q = quest_at(i);
        if (q->after)
            j.done[q->after >> 5] |= 1u << (q->after & 31);
    }
    for (int i = 0; i < quest_count; i++)
        if (quest_at(i)->kind == Q_RUSH)
        {
            j.done[quest_at(i)->id >> 5] &= ~(1u << (quest_at(i)->id & 31));
            int slot = journal_take(&j, quest_at(i)->id, 50), late = 0;
            for (int s = 0; s < quest_at(i)->count * 10; s++)
                late += journal_second(&j) != 0;
            CHECK(late == 1 && !journal_ready(&j, slot) && !strcmp(journal_host(&j, slot), quest_at(i)->giver), quest_at(i)->title);
            journal_again(&j, slot);
            CHECK(journal_ready(&j, slot), "újraindul");
            journal_drop(&j, slot);
            CHECK(!journal_used(&j) && journal_offered(&j, quest_at(i)->id, 50), "eldobva újra felvehető");
        }
    int taken = 0;
    for (int i = 0; i < quest_count; i++)
        taken += journal_take(&j, quest_at(i)->id, 50) >= 0;
    CHECK(taken == LOG_ROOM && journal_used(&j) == LOG_ROOM, "tizenhat fér a naplóba");
    j.log[3].id = 500;
    j.log[4] = j.log[5];
    journal_clean(&j);
    CHECK(journal_used(&j) == LOG_ROOM - 2, "a sérült sorok kiesnek");
}

// Mindhárom faluból el lehet indulni, és az első szinten van mit csinálni.
static void test_homes(void)
{
    static const char *const names[] = { "Szarvasliget", "Dérfalva", "Alsókorty" };
    for (int b = 0; b < BREED_COUNT; b++)
    {
        int32_t x, z;
        world_home(b, &x, &z);
        const Settlement *s = settlement_at(x >> 12, z >> 12);
        CHECK(s && !strcmp(s->name, names[b]), names[b]);
        CHECK(dry(x >> 12, z >> 12), names[b]);
    }
    int low, high;
    region_levels(HARTWOOD, &low, &high);
    CHECK(low == 1 && high == 9, "Szarvasliget");
    region_levels(SNOWFIELD, &low, &high);
    CHECK(low == 1 && high == 9, "Dérfalva");
}

// A sorozat részei: az első 1, a következő eggyel több. Elágazásnál az egész az első folytatásé.
static void test_parts(void)
{
    for (int i = 0; i < quest_count; i++)
    {
        const Quest *q = quest_at(i);
        int part, whole, before, all;
        journal_part(q->id, &part, &whole);
        CHECK(part >= 1 && part <= whole, q->title);
        CHECK((part == 1) == !q->after, q->title);
        if (!q->after)
            continue;
        journal_part(q->after, &before, &all);
        CHECK(before == part - 1 && all >= part, q->title);
    }
}

int main(void)
{
    world_init();
    test_table();
    test_halls();
    test_log();
    test_homes();
    test_parts();
    printf(failures ? "%d HIBA\n" : "Küldetések: rendben\n", failures);
    return failures != 0;
}
