// Hírnév, napi küldetések, címek és a kész vidékek jutalma. Futtatás: make test

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "content.h"
#include "fates.h"
#include "look.h"
#include "prizes.h"
#include "renown.h"
#include "repute.h"
#include "shops.h"

static Journal j;

static void finish(int region)
{
    for (int i = 0; i < quest_count; i++)
        if (quest_region(quest_at(i)->id) == region)
            j.done[quest_at(i)->id >> 5] |= 1u << (quest_at(i)->id & 31);
}

int main(void)
{
    // Üres napló: mindenhol idegen, csak otthon ismerik.
    for (int breed = 0; breed < BREED_COUNT; breed++)
    {
        assert(renown_count(&j, 1, breed, 100) && !renown_count(&j, 1, breed, 100));
        for (int land = 0; land < REALMS; land++)
        {
            assert(renown_rank(land) == (land == renown_home(breed) ? RANK_KNOWN : RANK_STRANGER));
            assert(!renown_percent(land) && !renown_today(land) && !renown_owned(land + 1) && region_title(land)[0]);
        }
    }
    assert(renown_due() < 0 && !renown_title(0) && !renown_title(TITLE_WORLD + 1));

    // Napi csak az 50. szinten van, és csak abból, ami már megvolt.
    finish(REGIO_NIGHT);
    renown_count(&j, 49, BREED_EARED, 100);
    assert(!renown_today(REGIO_NIGHT) && renown_percent(REGIO_NIGHT) == 100 && renown_whole() == 1);
    assert(renown_due() == REGIO_NIGHT && renown_owned(REGIO_NIGHT + 1) && !renown_owned(TITLE_WORLD));
    assert(renown_rank(REGIO_NIGHT) >= RANK_PAL && renown_rank(REGIO_NIGHT) < RANK_KIN);
    renown_mine.paid |= 1 << REGIO_NIGHT;
    renown_count(&j, 50, BREED_EARED, 100);
    assert(renown_due() < 0);

    int days = 0, kinds = 0;
    bool seen[QUEST_MAX] = { false };
    for (int day = 100; day < 160; day++)
    {
        renown_count(&j, 50, BREED_EARED, day);
        int id = renown_today(REGIO_NIGHT), before = renown_points(REGIO_NIGHT);
        const Quest *q = quest_def(id);
        assert(q && quest_region(id) == REGIO_NIGHT && journal_daily(&j, id) && journal_offered(&j, id, 50));
        assert(!renown_today(REGIO_GREEN));
        kinds += !seen[id];
        seen[id] = true;
        int slot = journal_take(&j, id, 50);
        assert(slot >= 0 && j.log[slot].state & LOG_DAILY && journal_daily(&j, id));
        renown_count(&j, 50, BREED_EARED, day);
        assert(!renown_today(REGIO_NIGHT) && !journal_offered(&j, id, 50)); // Míg nálam van, nincs másik
        journal_clean(&j);
        assert(j.log[slot].id == id && j.log[slot].state & LOG_DAILY); // Mentésen is túléli
        j.log[slot].count = q->count;
        assert(journal_claim(&j, slot) == q);
        renown_daily(REGIO_NIGHT, day);
        renown_count(&j, 50, BREED_EARED, day);
        assert(!renown_today(REGIO_NIGHT) && (renown_points(REGIO_NIGHT) > before || before == 255));
        if (renown_rank(REGIO_NIGHT) < RANK_KIN)
            days++;
    }
    assert(days >= 3 && days <= 20 && kinds >= 4 && !renown_next(REGIO_NIGHT));
    // A jellemünk minden vidéken számít, de nulla alá nem visz, és elég hozzá egy döntés.
    memset(&j, 0, sizeof(j));
    memset(&renown_mine, 0, sizeof(renown_mine));
    fates_mine = 0;
    renown_count(&j, 1, BREED_EARED, 100);
    int home = renown_points(REGIO_GREEN);
    assert(!renown_count(&j, 1, BREED_EARED, 100) && fate_decide(0, 1) && fate_decide(1, 1));
    assert(renown_count(&j, 1, BREED_EARED, 100) && renown_points(REGIO_GREEN) == home + 10);
    int up = 0, down = 0;
    for (int land = 0; land < REALMS; land++)
    {
        assert(renown_points(land) >= 0);
        up += repute_land(land) > 0;
        down += repute_land(land) < 0;
    }
    assert(renown_rank(REGIO_SMOKE) == RANK_KNOWN && !renown_points(REGIO_POCKET) && up >= 5 && down >= 5);
    fates_mine = 0;
    printf("%d féle napi küldetés, %d nap a legfelső fokig\n", kinds, days + 1);

    // Mindenhol van miből napit adni, és minden vidék kész állapotban jutalmat ad.
    for (int land = 0; land < REALMS; land++)
        finish(land);
    renown_count(&j, 50, BREED_HORNED, 500);
    assert(renown_whole() == REALMS && renown_owned(TITLE_WORLD));
    for (int land = 0; land < REALMS; land++)
    {
        assert(renown_today(land) && renown_rank(land) >= RANK_PAL && prize_land_garas(land) > 500);
        for (int c = 0; c < content_class_count; c++)
        {
            Item item;
            assert(prize_land_item(land, content_classes[c].id, &item) && item_valid(&item));
            assert(class_can_use(&content_classes[c], content_item(item.base_id)));
        }
    }
    // A csapatküldetés az 50. szintre való, és a saját vidékének számít.
    for (int id = QUEST_GROUPS; id < QUEST_CLASSES; id++)
    {
        const Quest *q = quest_def(id);
        assert(q && q->group && q->level == 50 && renown_land(id) >= 0 && !journal_offered(&j, id, 49));
        assert(journal_offered(&j, id, 50) == !q->after);
        Item item;
        for (int k = 0; q->prize == PRIZE_CHOICE && k < PRIZE_ITEMS; k++)
            assert(prize_item(q, CLASS_MAGE, k, &item) && item.rarity == RARITY_LEGENDARY && item_valid(&item));
    }
    // A bolt a hírnévvel olcsóbb.
    for (int shop = 0; shop < SHOP_COUNT; shop++)
    {
        Item item = shop_item(shop, 5);
        assert(renown_shop(shop) >= 0 && renown_shop(shop) < REALMS);
        assert(shop_cost(shop, BREED_COUNT, RANK_KIN, &item) < shop_cost(shop, BREED_COUNT, RANK_PAL, &item));
        assert(shop_cost(shop, BREED_COUNT, RANK_KNOWN, &item) == shop_price(&item) && shop_cost(shop, BREED_COUNT, 99, &item) == shop_price(&item));
    }
    _Static_assert(SHOP_RANKS == RANKS, "A bolt és a hírnév fokai");
    puts("A hírnév próbája sikerült.");
    return 0;
}
