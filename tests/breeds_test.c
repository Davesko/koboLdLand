// A három nép passzívjai, a hazai árengedmény és a népfüggő párbeszédsorok.

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "breeds.h"
#include "dialog.h"
#include "journal.h"
#include "net_party.h"
#include "packs.h"
#include "regions.h"
#include "shops.h"
#include "world.h"

static NetParty party;
static HostPacket *const v = &party.view;
static PlayerPacket in[NET_MAX_PLAYERS];

static void start(int breed)
{
    party_init(&party, 7);
    memset(in, 0, sizeof(in));
    party_welcome(&party, 0, &(Carry){ .level = 10, .breed = breed });
    in[0] = (PlayerPacket){ .id = 1, .class_id = CLASS_WARRIOR, .zone = 2, .weapon = arena_weapon(CLASS_WARRIOR, 0),
                            .x = 48 * 16, .y = (HALL_TOP + 88) * 16 };
    party_tick(&party, in);
    assert(v->players[0].id && v->rewards[0].breed == breed);
}

static int slot_of(int kind)
{
    for (int j = 0; j < MOB_COUNT; j++)
        party_remove_mob(&party, j);
    party_place_mob(&party, 0, kind, 10, in[0].x + 12, in[0].y);
    return 0;
}

// Egy gurulás a szörny mellett: mennyit sebzett rajta.
static int roll(void)
{
    int j = slot_of(MOB_WOLF), before = party.enemy[j].hp, lost = 0;
    in[0].action = EVADE;
    in[0].attack++;
    for (int i = 0; i < 20; i++)
    {
        party_tick(&party, in);
        if (v->mobs[j].kind == MOB_WOLF && before - party.enemy[j].hp > lost)
            lost = before - party.enemy[j].hp;
    }
    return lost;
}

int main(void)
{
    world_init();
    int hp[BREED_COUNT], crit[BREED_COUNT], hurt[BREED_COUNT], ail[BREED_COUNT];
    for (int b = 0; b < BREED_COUNT; b++)
    {
        start(b);
        hp[b] = v->rewards[0].max_hp;
        crit[b] = party.heroes[0].stats.value[STAT_CRIT];
        party_ail(&party, 0, STATUS_SLOW, 30, 100);
        ail[b] = party.heroes[0].statuses[STATUS_SLOW].frames_left;
        hurt[b] = roll();
    }
    assert(hp[BREED_SHAGGY] == hp[BREED_EARED] * 105 / 100 && hp[BREED_HORNED] == hp[BREED_EARED]);
    assert(crit[BREED_EARED] == crit[BREED_HORNED] + 20 && crit[BREED_SHAGGY] == crit[BREED_HORNED]);
    assert(ail[BREED_HORNED] == 85 && ail[BREED_SHAGGY] == 100);
    assert(hurt[BREED_HORNED] > 0 && !hurt[BREED_SHAGGY] && !hurt[BREED_EARED]);

    assert(breed_frost(BREED_SHAGGY, mob_cold(MOB_FROST), 100) == 80);
    assert(breed_frost(BREED_SHAGGY, mob_cold(MOB_WOLF), 100) == 100 && breed_frost(BREED_EARED, true, 100) == 100);

    // A plusz zsebekből mindig visszaszámolható a vett táska.
    for (int size = 20; size <= 40; size += 5)
        for (int b = 0; b < BREED_COUNT; b++)
        {
            int big = breed_bag(b, size);
            assert(breed_sack(big) == size && big <= 40 && (b == BREED_SHAGGY && size < 40 ? big > size : big == size));
        }

    for (int shop = 0; shop < SHOP_COUNT; shop++)
        for (int b = 0; b < BREED_COUNT; b++)
        {
            Item item = shop_item(shop, 3);
            assert((shop_cost(shop, b, 0, &item) < shop_price(&item)) == (shop_kin(shop) == b));
        }

    // Aki előnnyel indul, annak a párbeszéde meg is mondja. Más nem látja a sorát.
    int heads = 0, kin = 0;
    for (int i = 0; i < quest_count; i++)
        for (int b = 0; b < BREED_COUNT; b++)
        {
            int id = quest_at(i)->id, head = journal_head(id, b), own = 0;
            dialog_listen(b);
            for (int l = dialog_find(id, false); l >= 0; l = dialog_next(l))
            {
                assert(!dialog_lines[l].kin || dialog_lines[l].kin == b + 1);
                own += dialog_lines[l].kin != 0;
            }
            assert(!head || (own && head < journal_need(quest_at(i))));
            heads += head > 0;
            kin += own;
        }
    assert(heads == 9);
    printf("A három nép rendben: %d előny, %d saját sor\n", heads, kin);
    return 0;
}
