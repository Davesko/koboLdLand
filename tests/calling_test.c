// A kasztok küldetéssora: végigvihető, és a jutalma máshonnan nem jön.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "calling.h"
#include "content.h"
#include "drop_table.h"
#include "duties.h"
#include "loot.h"
#include "net_party.h"
#include "packs.h"
#include "shops.h"
#include "skills.h"

static int letters(const char *text) // Az ékezetes betű is egy
{
    int n = 0;
    for (; *text; text++)
        n += (*text & 0xc0) != 0x80;
    return n;
}

static void test_lines(void)
{
    for (int cls = 1; cls <= content_class_count; cls++)
    {
        int gifts = 0;
        calling_mine = (Calling){ 0 };
        for (int s = 0; s < CALLING_STEPS; s++)
        {
            const CallingDef *d = calling_def(cls, s);
            char text[96];
            assert(d && d->class_id == cls && d->count);
            assert(!s || calling_level(s) > calling_level(s - 1));
            if (d->type == CALLING_KILL)
            {
                const MobDef *mob = content_mob(d->what);
                assert(mob && mob_base(d->what) == d->what && mob->min_level <= calling_level(s));
            }
            else if (d->type == CALLING_CAST)
            {
                const SkillDef *skill = content_skill(d->what);
                assert(skill && skill->class_id == cls && skill->level <= calling_level(s));
            }
            else
                assert(!d->what);
            assert(letters(d->title) <= 28 && letters(d->story[0]) <= 44 && letters(d->story[1]) <= 44);
            calling_goal(d, text, sizeof(text));
            assert(letters(text) + letters(calling_target(d)) < 44);
            calling_reward(cls, s, text, sizeof(text));
            assert(letters(text) < 46);

            assert(!calling_offered(&calling_mine, cls, calling_level(s) - 1));
            assert(calling_offered(&calling_mine, cls, calling_level(s)));
            calling_note(cls, d->type, d->what); // Elvállalás előtt nem számít
            assert(!calling_mine.count);
            calling_mine.taken = 1;
            calling_note(cls, d->type, d->what + 1);
            assert(!calling_mine.count && !calling_ready(&calling_mine, cls));
            for (int k = 0; k < d->count + 3; k++)
                calling_note(cls, d->type, d->what);
            assert(calling_mine.count == d->count && calling_ready(&calling_mine, cls));

            int prize = calling_prize(cls, s);
            if (prize)
            {
                const ItemDef *item = content_item(prize);
                gifts++;
                assert(item && item_calling(prize) && item->min_level <= calling_level(s));
                for (int k = 0; k < content_class_count; k++)
                    assert(class_can_use(&content_classes[k], item) == (content_classes[k].id == cls));
            }
            calling_finish(&calling_mine, cls);
            assert(calling_mine.step == s + 1 && !calling_mine.taken && !calling_mine.count);
        }
        assert(gifts == 2 && !calling_def(cls, CALLING_STEPS));
        assert(!calling_offered(&calling_mine, cls, LEVEL_MAX));
    }
    // A csapatkombó is kombó, a rablás semmi.
    calling_mine = (Calling){ .step = 2, .taken = 1 };
    assert(calling_def(CLASS_MAGE, 2)->type == CALLING_COMBO);
    calling_event(CLASS_MAGE, EVENT_TEAM);
    calling_event(CLASS_MAGE, EVENT_COMBO);
    calling_event(CLASS_MAGE, EVENT_ROB);
    assert(calling_mine.count == 2);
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
    test_only_here();
    puts("A kasztküldetések próbája sikerült.");
}
