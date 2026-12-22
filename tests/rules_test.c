// A játékszabályok tesztje. Futtatás: make test

#include <stdio.h>
#include <string.h>

#include "content.h"
#include "loot.h"
#include "rng.h"
#include "stats.h"

static int failures;

#define CHECK(cond) \
    do { if (!(cond)) { failures++; printf("HIBA %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static void test_content(void)
{
    int weights = 0;
    for (int i = 0; i < content_rarity_count; i++)
    {
        CHECK(content_rarities[i].id == i); // A sorrend itt számít
        CHECK(content_rarities[i].affixes <= ITEM_AFFIX_MAX);
        weights += content_rarities[i].weight;
    }
    CHECK(weights == 1000);

    for (int i = 0; i < content_class_count; i++)
        CHECK(content_classes[i].id > 0 && content_classes[i].id <= 255);
    for (int i = 0; i < content_affix_count; i++)
    {
        CHECK(content_affixes[i].id > 0 && content_affixes[i].id <= 65535);
        CHECK(content_affixes[i].min >= 1 && content_affixes[i].min <= content_affixes[i].max);
        CHECK(scale_by_level(content_affixes[i].max, LEVEL_MAX) <= 65535);
    }
    for (int i = 0; i < content_item_count; i++)
    {
        const ItemDef *item = &content_items[i];
        CHECK(item->id > 0 && item->id <= 65535);
        CHECK(item->attack > 0 || item->armor > 0);
        CHECK(content_item(item->id) == item);
        int users = 0;
        for (int c = 0; c < content_class_count; c++)
            users += class_can_use(&content_classes[c], item);
        CHECK(users > 0);
    }
    for (int i = 0; i < content_mob_count; i++)
    {
        const MobDef *mob = &content_mobs[i];
        CHECK(mob->id > 0 && content_rarity(mob->min_rarity));
        CHECK(mob->min_level >= 1 && mob->min_level <= mob->max_level && mob->max_level <= LEVEL_MAX);
    }
    CHECK(!content_item(0) && !content_item(9999));
}

static void test_rng(void)
{
    Rng a, b;
    rng_init(&a, 42);
    rng_init(&b, 42);
    int seen[6] = { 0 };
    for (int i = 0; i < 60000; i++)
    {
        int x = rng_range(&a, 1, 6);
        CHECK(x == rng_range(&b, 1, 6));
        CHECK(x >= 1 && x <= 6);
        seen[x - 1]++;
    }
    for (int i = 0; i < 6; i++)
        CHECK(seen[i] > 9500 && seen[i] < 10500);

    rng_init(&a, 0);
    CHECK(rng_next(&a) != 0);
}

static void test_xp(void)
{
    Progress p;
    progress_init(&p, CLASS_WARRIOR);
    CHECK(progress_add_xp(&p, xp_to_next(1) - 1) == 0 && p.level == 1);
    CHECK(progress_add_xp(&p, 1) == 1 && p.level == 2 && p.xp == 0);
    CHECK(progress_add_xp(&p, xp_to_next(2) + xp_to_next(3) + 7) == 2 && p.level == 4 && p.xp == 7);
    progress_add_xp(&p, 0xFFFFFFFF);
    CHECK(p.level == LEVEL_MAX && p.xp == 0 && progress_skill_points(&p) == 25);
    CHECK(progress_add_xp(&p, 1000) == 0 && p.xp == 0);

    const MobDef *slime = content_mob(MOB_SLIME);
    CHECK(xp_for_kill(slime, 1, 1) * 10 == xp_to_next(1));
    CHECK(xp_for_kill(slime, 5, 8) == xp_for_kill(slime, 5, 5));
    CHECK(xp_for_kill(slime, 5, 9) < xp_for_kill(slime, 5, 8));
    CHECK(xp_for_kill(slime, 1, 20) == 0);
    CHECK(xp_for_kill(slime, 5, 3) > xp_for_kill(slime, 5, 5));
}

static void test_loot(void)
{
    Rng rng;
    rng_init(&rng, 7);
    const MobDef *wolf = content_mob(MOB_WOLF);
    const MobDef *boss = content_mob(MOB_MINE_BRUTE);

    for (int c = 0; c < content_class_count; c++)
    {
        const ClassDef *cls = &content_classes[c];
        int drops = 0, rarity[5] = { 0 }, slots[SLOT_COUNT] = { 0 };
        for (int i = 0; i < 100000; i++)
        {
            Item item;
            if (!loot_roll(&rng, wolf, 10, cls->id, &item))
            {
                CHECK(item.base_id == 0);
                continue;
            }
            drops++;
            rarity[item.rarity]++;
            slots[content_item(item.base_id)->slot]++;
            CHECK(item_valid(&item));
            CHECK(class_can_use(cls, content_item(item.base_id)));
            for (int a = 0; a < ITEM_AFFIX_MAX; a++)
                for (int b = a + 1; b < ITEM_AFFIX_MAX; b++)
                    CHECK(item.affixes[a].id == 0 || item.affixes[a].id != item.affixes[b].id);
        }
        CHECK(drops > 29000 && drops < 31000);
        CHECK(rarity[RARITY_COMMON] > drops * 58 / 100 && rarity[RARITY_COMMON] < drops * 62 / 100);
        CHECK(rarity[RARITY_LEGENDARY] > 0);
        for (int s = 0; s < SLOT_COUNT; s++)
            CHECK(slots[s] > drops / 10); // 8 hely, mind kb. 12,5%
    }

    for (int i = 0; i < 1000; i++)
    {
        Item item;
        CHECK(loot_roll(&rng, boss, 10, CLASS_MAGE, &item) && item.rarity >= RARITY_RARE);
        CHECK(loot_roll(&rng, boss, 1, CLASS_MAGE, &item) && content_item(item.base_id)->min_level == 1);
    }

    // Hibás vagy ismeretlen tárgy nem adhat semmit.
    Item bad;
    item_make(&rng, ITEM_SWORD, RARITY_RARE, 5, &bad);
    CHECK(item_valid(&bad));
    bad.base_id = 9999;
    Stats stats;
    memset(&stats, 0, sizeof(stats));
    item_add_stats(&bad, &stats);
    CHECK(!item_valid(&bad) && stats.value[STAT_ATTACK] == 0);
    item_make(&rng, ITEM_SWORD, RARITY_RARE, 0, &bad);
    CHECK(bad.base_id == 0);
}

// Szintjéhez illő, adott ritkaságú felszerelés.
static void gear_up(Rng *rng, const ClassDef *cls, int level, int rarity, Stats *gear)
{
    memset(gear, 0, sizeof(*gear));
    for (int s = 0; s < SLOT_COUNT; s++)
        for (int i = 0; i < content_item_count; i++)
        {
            const ItemDef *def = &content_items[i];
            if ((int)def->slot != s || def->min_level > level || !class_can_use(cls, def))
                continue;
            Item item;
            item_make(rng, def->id, rarity, level, &item);
            item_add_stats(&item, gear);
            break;
        }
}

static int hits_to_kill(Rng *rng, const Stats *from, int level, const Stats *to)
{
    int total = 0;
    for (int fight = 0; fight < 200; fight++)
        for (int hp = to->value[STAT_HP]; hp > 0; total++)
            hp -= roll_hit(rng, from, level, to, 100).damage;
    return total / 200;
}

static void test_balance(void)
{
    static const int levels[] = { 1, 10, 25, 50 };
    Rng rng;
    rng_init(&rng, 99);
    const MobDef *wolf = content_mob(MOB_WOLF);

    printf("Farkas ellen, azonos szinten (utes a gyozelemig / a halalig):\n");
    printf("%-8s %5s  %-12s %-12s\n", "Kaszt", "Szint", "Kozonseges", "Legendas");
    for (int c = 0; c < content_class_count; c++)
        for (int l = 0; l < 4; l++)
        {
            int level = levels[l], win[2], lose[2];
            Progress p = { content_classes[c].id, level, 0 };
            Stats mob;
            stats_for_mob(wolf, level, &mob);
            for (int r = 0; r < 2; r++)
            {
                Stats gear, me;
                gear_up(&rng, &content_classes[c], level, r ? RARITY_LEGENDARY : RARITY_COMMON, &gear);
                stats_for_player(&p, &gear, &me);
                win[r] = hits_to_kill(&rng, &me, level, &mob);
                lose[r] = hits_to_kill(&rng, &mob, level, &me);
            }
            printf("%-8s %5d  %3d / %-6d %3d / %-6d\n", content_classes[c].name, level,
                   win[0], lose[0], win[1], lose[1]);
            CHECK(win[0] >= 2 && win[0] <= 7);
            CHECK(lose[0] >= win[0] * 2);              // Egyedül is nyerhető
            CHECK(win[1] <= win[0] && lose[1] > lose[0]); // A jobb loot tényleg jobb
        }
}

int main(void)
{
    test_content();
    test_rng();
    test_xp();
    test_loot();
    test_balance();
    printf(failures ? "%d hiba\n" : "Minden teszt rendben\n", failures);
    return failures != 0;
}
