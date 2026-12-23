// A külső, a tárgyak egyedi kinézete és a festés szabályai. Futtatás: make test

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "gear.h"
#include "look.h"
#include "paint.h"
#include "tiles.h"

static Rng rng;

static void test_look(void)
{
    for (int i = 0; i < LOOK_OPTIONS; i++)
        for (int k = 0; k < look_options[i].count; k++)
            assert(look_options[i].names[k] && look_options[i].names[k][0]);
    KoboldLook first = look_first();
    assert(first.hair && !look_options[LOOK_HAIR].colors && look_options[LOOK_SKIN].colors);
    for (int run = 0; run < 2000; run++)
    {
        KoboldLook look = look_random(&rng), same = look;
        look_clean(&same);
        assert(!memcmp(&look, &same, sizeof(look)));
        for (int i = 0; i < LOOK_OPTIONS; i++)
            *look_field(&look, i) = rng_next(&rng);
        look_clean(&look);
        for (int i = 0; i < LOOK_OPTIONS; i++)
            assert(look_value(&look, i) < look_options[i].count);
    }
    // A régi mentések mind a 288 külseje érvényes
    for (int old = 0; old < 256; old++)
    {
        KoboldLook look = look_legacy(old), same = look;
        look_clean(&same);
        assert(!memcmp(&look, &same, sizeof(look)) && look.skin == old % 6);
    }
}

static void test_gear(void)
{
    // Ugyanaz a tárgy mindig ugyanolyan, két példány viszont szinte sosem.
    static const uint8_t bases[] = { ITEM_PLATE_HEAD, ITEM_MAIL_BODY, ITEM_LEATHER_HEAD, ITEM_CLOTH_BODY, ITEM_SWORD };
    for (unsigned b = 0; b < sizeof(bases); b++)
    {
        int same = 0;
        for (int i = 0; i < 400; i++)
        {
            Item one, two;
            item_make(&rng, bases[b], 2, 10, &one);
            item_make(&rng, bases[b], 2, 10, &two);
            Gear a = gear_of(&one), again = gear_of(&one), c = gear_of(&two);
            assert(item_seed(&one) >= SEED_FIRST && !memcmp(&a, &again, sizeof(a)));
            assert(a.tile <= TILE_STRANDS && a.spikes <= 3 && a.size <= 3);
            same += !memcmp(&a, &c, sizeof(a));
        }
        assert(same < 20);
    }
    // A külső nem változtat az értékeken.
    Item item;
    item_make(&rng, ITEM_PLATE_BODY, 4, 20, &item);
    Stats before = { 0 }, after = { 0 };
    item_add_stats(&item, &before);
    item_set_seed(&item, 1234567);
    item.affixes[EXTRA_PAINT].extra = 12;
    item_add_stats(&item, &after);
    assert(item_valid(&item) && !memcmp(&before, &after, sizeof(before)));
}

static int count(const uint8_t *art, int face, int color)
{
    int n = 0;
    for (int i = 0; i < PAINT_SIDE * PAINT_SIDE; i++)
        n += paint_get(art, face, i % PAINT_SIDE, i / PAINT_SIDE) == color;
    return n;
}

static void test_wardrobe(void)
{
    int painted=0;
    for(int id=ITEM_BRASS_HEAD;id<=ITEM_SUN_SHIELD;id++)
    {
        Item worn[SLOT_COUNT]={0},bag[1]={0};
        const ItemDef *def=content_item(id);
        assert(def);
        Item *part=&worn[def->slot];
        item_make(&rng,id,RARITY_HEROIC,30,part);
        Gear g=gear_of(part);
        assert(g.size<=3 && g.tile<=TILE_STRANDS && g.pads<PADS_COUNT);
        if(def->slot==SLOT_WEAPON)
        {
            assert(weapon_perk(id)->perk && paint_place(part)<0);
            continue;
        }
        assert(paint_place(part)>=0 && paint_slot(paint_place(part))==def->slot);
        uint8_t art[PAINT_BYTES]={0};
        memset(&paint_mine,0,sizeof(paint_mine));
        paint_mine.stock[7]=PAINT_FACES;
        for(int face=0;face<PAINT_FACES;face++) paint_put(art,face,face,15-face,7);
        assert(paint_commit(part,art,worn,bag,1));
        Item upgraded;
        item_make(&rng,id,RARITY_LEGENDARY,32,&upgraded);
        item_keep_extras(&upgraded,part);
        assert(item_valid(&upgraded) && item_seed(&upgraded)==item_seed(part));
        assert(paint_art(&upgraded) && !memcmp(art,paint_art(&upgraded),sizeof(art)));
        painted++;
    }
    assert(painted==52);
}

static void test_paint(void)
{
    static uint8_t before[PAINT_BYTES], now[PAINT_BYTES];
    uint16_t cost[PAINT_COLORS];
    Item worn[SLOT_COUNT] = { 0 }, bag[40] = { 0 };
    memset(&paint_mine, 0, sizeof(paint_mine));
    paint_mine.stock[3] = 100;
    paint_mine.stock[5] = 400;

    // Csak a szomszédait nem rontja el
    paint_put(now, 2, 7, 9, 5);
    paint_put(now, 2, 6, 9, 3);
    assert(paint_get(now, 2, 7, 9) == 5 && paint_get(now, 2, 6, 9) == 3 && !paint_get(now, 2, 8, 9));
    paint_cost(before, now, cost);
    assert(cost[5] == 1 && cost[3] == 1 && !cost[0]);

    // A kiöntés addig tart, amíg van festék, és a határvonalnál megáll.
    memset(now, 0, sizeof(now));
    paint_fill(before, now, 0, 8, 8, 3);
    assert(count(now, 0, 3) == 100);
    memset(now, 0, sizeof(now));
    for (int y = 0; y < PAINT_SIDE; y++)
        paint_put(now, 0, 4, y, 3);
    paint_fill(before, now, 0, 0, 0, 5);
    assert(count(now, 0, 5) == 4 * PAINT_SIDE && count(now, 0, 3) == PAINT_SIDE);
    paint_fill(before, now, 0, 9, 9, 0);
    assert(count(now, 0, 0) == 11 * PAINT_SIDE);

    // Rákerül a tárgyra, és elfogy
    item_make(&rng, ITEM_PLATE_BODY, 1, 5, &worn[SLOT_BODY]);
    Item *body = &worn[SLOT_BODY];
    assert(!paint_art(body) && paint_commit(body, now, worn, bag, 40) && item_paint(body) == 1 && item_valid(body));
    assert(paint_mine.stock[3] == 100 - 16 && paint_mine.stock[5] == 400 - 64);
    assert(!memcmp(paint_art(body), now, PAINT_BYTES));
    // Változatlanul nem kerül semmibe; a lekapart nem jár vissza.
    assert(paint_commit(body, now, worn, bag, 40) && paint_mine.stock[5] == 336);
    memset(now, 0, sizeof(now));
    assert(paint_commit(body, now, worn, bag, 40) && !item_paint(body) && paint_mine.stock[5] == 336);
    // Amire nincs festék, az nem megy.
    paint_put(now, 0, 0, 0, 9);
    assert(!paint_commit(body, now, worn, bag, 40) && !item_paint(body));

    // Tizenkét festett tárgynak van hely. Ha egy elvész, a helye újra kiadható.
    memset(now, 0, sizeof(now));
    paint_put(now, 0, 0, 0, 5);
    for (int i = 0; i < ITEM_ART_MAX; i++)
    {
        item_make(&rng, ITEM_PLATE_HEAD, 1, 5, &bag[i]);
        assert(paint_commit(&bag[i], now, worn, bag, 40) && item_paint(&bag[i]) == i + 1);
    }
    assert(!paint_commit(body, now, worn, bag, 40));
    bag[6] = (Item){ 0 };
    assert(paint_commit(body, now, worn, bag, 40) && item_paint(body) == 7);

    // Kardra, gyűrűre nem lehet
    Item sword;
    item_make(&rng, ITEM_SWORD, 1, 5, &sword);
    assert(paint_place(&sword) < 0);
    for (int p = 0; p < PAINT_PLACES; p++)
        for (int f = 0; f < PAINT_FACES; f++)
            assert(paint_face_name(p, f)[0]);

    // A tégely nem csordul túl.
    paint_mine.stock[4] = PAINT_MAX - 10;
    assert(paint_add(4, PAINT_JAR) == 10 && !paint_add(4, 5) && !paint_add(0, 5));

    // Csarnok urából mindig esik, legendás csak ritkán, közönségesből soha.
    int legendary[3] = { 0 }, found[3] = { 0 };
    for (int rank = 0; rank < 3; rank++)
        for (int i = 0; i < 4000; i++)
        {
            int color = paint_loot(&rng, rank);
            assert(color >= 0 && color < PAINT_COLORS);
            found[rank] += color > 0;
            legendary[rank] += color && paint_defs[color].rarity == RARITY_LEGENDARY;
        }
    assert(found[2] == 4000 && found[1] > found[0] && found[0] > 300);
    assert(!legendary[0] && legendary[1] && legendary[2] > legendary[1]);
}

int main(void)
{
    rng_init(&rng, 42);
    test_look();
    test_gear();
    test_wardrobe();
    test_paint();
    puts("Külső: minden rendben");
    return 0;
}
