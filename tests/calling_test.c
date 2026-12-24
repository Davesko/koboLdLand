// A kasztok küldetéssora: végigvihető, és a jutalma máshonnan nem jön.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "content.h"
#include "drop_table.h"
#include "duties.h"
#include "journal.h"
#include "loot.h"
#include "net_party.h"
#include "orders.h"
#include "packs.h"
#include "prizes.h"
#include "shops.h"
#include "skills.h"

static void test_lines(void)
{
    static Journal j;
    for (int cls = 1; cls <= content_class_count; cls++)
    {
        int gifts = 0, first = QUEST_CLASSES + (cls - 1) * CLASS_STEPS;
        memset(&j, 0, sizeof(j));
        for (int s = 0; s < CLASS_STEPS; s++)
        {
            const Quest *q = quest_def(first + s);
            assert(q && quest_class(q->id) == cls && quest_region(q->id) == REGIO_CLASS);
            assert(q->after == (s ? first + s - 1 : 0) && journal_calling(&j, cls) == q->id);
            assert(!s || q->level > quest_def(q->id - 1)->level);
            // Csak a kasztjának, és csak az ajánlott szinttől.
            journal_be(cls % content_class_count + 1);
            assert(!journal_offered(&j, q->id, LEVEL_MAX));
            journal_be(cls);
            assert(!journal_offered(&j, q->id, q->level - 1));
            int slot = journal_take(&j, q->id, q->level);
            assert(slot >= 0);
            if (q->kind >= Q_CAST)
            {
                for (int k = 0; k < q->count; k++)
                {
                    assert(!journal_ready(&j, slot) && !journal_note(&j, q->kind == Q_CAST ? Q_COMBO : Q_CAST));
                    assert(journal_note(&j, q->kind) == 1 << slot);
                }
            }
            else
                journal_add(&j, slot, q->count);
            assert(journal_ready(&j, slot));
            Item item;
            if (q->prize == PRIZE_GIFT)
            {
                gifts++;
                assert(prize_item(q, cls, 0, &item) && !prize_item(q, cls, 1, &item));
                prize_item(q, cls, 0, &item);
                const ItemDef *def = content_item(item.base_id);
                assert(item_calling(item.base_id) && item_valid(&item) && def->min_level <= q->level);
                assert(!prize_item(q, cls % content_class_count + 1, 0, &item));
                for (int k = 0; k < content_class_count; k++)
                    assert(class_can_use(&content_classes[k], def) == (content_classes[k].id == cls));
            }
            assert(journal_claim(&j, slot) == q);
        }
        assert(gifts == 2 && !journal_calling(&j, cls));
    }
    journal_be(0);
}

// A városi megrendelés: ugyanaznap ugyanaz, naponta városonként egyszer.
static void test_orders(void)
{
    int asked = 0;
    for (int prof = 1; prof < PROF_COUNT; prof++)
        for (int skill = 1; skill <= SKILL_CAP; skill += 13)
        {
            Craft c = { 0 };
            craft_choose(&c, prof);
            c.rank = 3;
            c.skill = skill;
            for (int i = 0; i < craft_recipe_count(prof); i++)
                if (craft_recipe(prof, i)->source == FROM_TEACH && craft_recipe(prof, i)->skill <= skill)
                    craft_learn(&c, i);
            for (int city = 0; city < 8; city++)
            {
                int day = 20000 + skill;
                Order a = order_at(city, day, &c), b = order_at(city, day, &c);
                assert(a.kind == b.kind && a.count == b.count && a.count > 0 && a.count <= craft_stack(a.kind));
                assert(strcmp(craft_kind_name(a.kind), "?") && !order_ready(city, day, &c) && !order_finish(city, day, &c));
                craft_add(&c, a.kind, a.count);
                int before = c.skill;
                assert(order_finish(city, day, &c) && order_done(city, day) && !order_done(city, day + 1));
                assert(c.skill == before + (before < SKILL_CAP) && !order_finish(city, day, &c));
                asked++;
            }
        }
    Craft none = { 0 };
    assert(!order_at(0, 1, &none).count);
    printf("%d megrendelés rendben\n", asked);
}

static void test_only_here(void)
{
    Rng rng;
    Item item;
    rng_init(&rng, 12);
    for (int id = ITEM_CALL_WARRIOR; id <= ITEM_CALL_WARDEN_JEWEL; id++)
        assert(!item_plain(id) && !item_unique(id));
    for (int m = 0; m < content_mob_count; m++)
    {
        int count;
        const Drop *d = drop_rows(content_mobs[m].id, &count);
        for (int cls = 1; cls <= content_class_count; cls++)
        {
            for (int t = 0; t < 40; t++)
                assert(!loot_roll(&rng, &content_mobs[m], LEVEL_MAX, cls, &item) || !item_calling(item.base_id));
            for (int k = 0; k < count; k++)
                for (int t = 0; t < 10; t++)
                    assert(!drop_item(&rng, &d[k], RARITY_COMMON, LEVEL_MAX, cls, &item) || !item_calling(item.base_id));
        }
    }
    for (int shop = 0; shop < SHOP_COUNT; shop++)
        for (int k = 0; k < SHOP_SLOTS; k++)
            assert(!item_calling(shop_item(shop, k).base_id));
    for (int prof = 1; prof < PROF_COUNT; prof++)
        for (int s = 0; s < DUTY_STEPS; s++)
            assert(!item_calling(duty_prize(prof, s)));
    for (int cls = 1; cls <= content_class_count; cls++)
        for (int k = 0; arena_weapon(cls, k); k++)
            assert(!item_calling(arena_weapon(cls, k)));
}

int main(void)
{
    test_lines();
    test_orders();
    test_only_here();
    puts("A kasztküldetések próbája sikerült.");
}
