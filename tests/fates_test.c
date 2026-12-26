// A döntések: a táblázat rendje, a választás és a következménye, és amit a tárgyaik adnak.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "boons.h"
#include "craft.h"
#include "drop_table.h"
#include "duties.h"
#include "fates.h"
#include "journal.h"
#include "mafia_ties.h"
#include "net_party.h"
#include "prizes.h"
#include "repute.h"
#include "shops.h"

static NetParty party;

// A leadás után egyszer biztosan sorra kerül a következmény is.
static bool leads(int from, int to)
{
    while (to && to != from)
        to = quest_def(to)->after;
    return to == from;
}

static void test_table(void)
{
    int souls[SOULS] = { 0 }, items = 0;
    for (int f = 0; f < FATES; f++)
    {
        const FateDef *d = &fate_defs[f];
        const Quest *q = quest_def(d->quest), *e = quest_def(d->echo);
        assert(q && e && leads(d->quest, d->echo) && fate_of(d->quest) == f && fate_of(d->echo) < 0);
        for (int g = 0; g < f; g++)
            assert(fate_defs[g].quest != d->quest && fate_defs[g].echo != d->echo);
        assert(strlen(d->ask[0]) < 64 && strlen(d->ask[1]) < 64 && d->options[1].label);
        for (int k = 0; k < FATE_OPTIONS; k++)
        {
            const FateOption *o = &d->options[k];
            if (!o->label)
                continue;
            souls[o->soul]++;
            assert(strlen(o->label) < 40 && strlen(o->hint) < 104 && o->greet[0] && o->greet[1]);
            // Amit egy korábbi döntés nyit, az tényleg korábbi, és marad mellette másik kettő.
            assert(!o->pick || (k == 2 && o->after < f && fate_defs[o->after].options[o->pick - 1].label));
            assert(!o->now.n || craft_material(o->now.mat));
            assert(!o->later.n || craft_material(o->later.mat));
            for (int i = 0; i < 3; i++)
                assert(o->echo[i] && strlen(o->echo[i]) < 64);
            if (o->item)
            {
                items++;
                assert(item_fated(o->item) && boon_text(o->item) && content_item(o->item)->min_level <= e->level);
                for (int g = 0; g <= f; g++)
                    for (int m = 0; m < FATE_OPTIONS; m++)
                        assert((g == f && m == k) || fate_defs[g].options[m].item != o->item);
            }
        }
    }
    assert(items == ITEM_FATE_CUP - ITEM_FATE_NAP + 1);
    for (int s = 0; s < SOULS; s++)
        assert(souls[s] > SOUL_NEEDS);
}

static void test_choices(void)
{
    Item item;
    fates_mine = 0;
    assert(!fate_pick(0) && !fate_choice(0) && !fate_settle(0) && !fate_item(0, 10, &item) && !fate_greet("Álmos Benő"));
    assert(!fate_decide(0, 0) && !fate_decide(0, 3) && !fate_decide(FATES, 1) && !fate_decide(-1, 1));
    assert(fate_decide(0, 2) && !fate_decide(0, 1) && fate_pick(0) == 2 && !fate_paid(0));
    assert(fate_greet("Álmos Benő") == fate_defs[0].options[1].greet);
    assert(fate_item(0, 1, &item) && item.base_id == ITEM_FATE_WHISTLE && item.level == 3 && item_valid(&item));
    assert(fate_settle(0) && !fate_settle(0) && fate_paid(0) && fate_pick(0) == 2);
    // A harmadik út csak a bajusz után nyílik.
    assert(!fate_open(8, 3) && !fate_decide(8, 3) && fate_decide(7, 1) && !fate_open(8, 3));
    fates_mine = 0;
    assert(fate_decide(7, 2) && fate_decide(8, 3) && fate_soul(SOUL_TRICK) == 2 && !fate_rune_ready(SOUL_TRICK));
    assert(fate_decide(9, 2) && fate_rune_ready(SOUL_TRICK) && !fate_rune_ready(SOUL_HEART));
    assert(fates_clean(fates_mine) == fates_mine && !fates_clean(4) && !fates_clean(3) && fates_clean(~0ull << 30) == 3ull << 62);
    // Mindenki megkaphat két rúnát, de mind a hármat soha.
    int most = 0, three = 0, found = 0;
    for (int code = 0; code < 59049; code++)
    {
        fates_mine = 0;
        for (int f = 0, c = code; f < FATES; f++, c /= 3)
            fate_decide(f, c % 3 + 1);
        int ready = 0;
        for (int s = 0; s < SOULS; s++)
            ready += fate_rune_ready(s);
        most = ready > most ? ready : most;
        three += ready == 3;
        for (int r = SOULS; r < SOUL_RUNES; r++)
            found |= fate_rune_ready(r) << r;
    }
    assert(found == ((1 << SOUL_RUNES) - 1) - 7); // Minden rejtett rúna elérhető
    printf("Legfeljebb %d rúna, mindhárom %d úton\n", most, three);
    assert(most >= 2);
    fates_mine = 0;
}

// A híred: körbe jár, ki kit nem bír, és egy családhoz lehet örökre csatlakozni.
static void test_repute(void)
{
    fates_mine = 0;
    assert(fates_soul() == FATES_NEW && repute_sworn() < 0 && !repute_gossip(true, 0) && repute_price(200, 0) == 200);
    for (int f = 0; f < FAMILIES; f++)
    {
        assert(!repute_family(f) && !repute_may_swear(f, 100));
        // Akinek a jellemét nem bírja, az a riválisa.
        assert(repute_foe(repute_family_soul(ties_rival(f))) == repute_family_soul(f));
    }
    int joins = 0, all = 0, open = 0;
    for (int code = 0; code < 59049; code++)
    {
        fates_mine = 0;
        for (int f = 0, c = code; f < FATES; f++, c /= 3)
            if (!fate_decide(f, c % 3 + 1))
                fate_decide(f, 1);
        int may = 0;
        for (int f = 0; f < FAMILIES; f++)
        {
            may |= repute_may_swear(f, TRUST_FRIEND) << f;
            assert(!repute_may_swear(f, TRUST_FRIEND - 1) && repute_family(f) >= -REPUTE_MAX && repute_family(f) <= REPUTE_MAX);
        }
        assert(may != 7); // Mindenkinek nem lehet tetszeni
        joins |= may;
        open += may > 0;
        all++;
    }
    printf("Az utak %d%%-án nyílik valamelyik család\n", open * 100 / all);
    assert(joins == 7 && open * 100 / all > 40);
    fates_mine = 0;
    assert(fate_decide(0, 2) && fate_decide(1, 2) && fates_soul() == SOUL_PURSE && repute_of(SOUL_PURSE) == 2 && repute_of(SOUL_HEART) == -2);
    assert(repute_price(200, 2) == 180 && repute_price(200, -2) == 220 && repute_gossip(true, 7) && repute_gossip(false, -1));
    assert(!repute_may_swear(FAMILY_SOCK, 100) && repute_may_swear(FAMILY_SPOON, 100));
    MafiaTies t = { .trust = { [FAMILY_SPOON] = 60, [FAMILY_SOCK] = 40, [FAMILY_HAND] = 5 } };
    ties_join(&t, FAMILY_SPOON);
    assert(t.trust[FAMILY_SPOON] == 100 && t.trust[FAMILY_HAND] == 5 && ties_bits(&t) == (8 << FAMILY_SPOON | 1 << FAMILY_SOCK));
    uint64_t before = fates_mine;
    assert(!repute_swear(FAMILIES) && !repute_swear(-1) && repute_swear(FAMILY_SPOON) && !repute_swear(FAMILY_HAND));
    assert(repute_sworn() == FAMILY_SPOON && !repute_may_swear(FAMILY_SPOON, 100) && fates_clean(fates_mine) == fates_mine);
    assert((fates_mine & ~(3ull << 62)) == before && fate_pick(0) == 2 && fate_decide(9, 1)); // A döntéseket nem bántja
    for (int f = 0; f < FAMILIES; f++)
    {
        Item seal;
        repute_seal(f, 30, &seal);
        assert(seal.base_id == ITEM_FATE_HAND + f && seal.level == 30 && item_valid(&seal) && boon_text(seal.base_id));
    }
    fates_mine = 0;
}

static void test_only_here(void)
{
    Rng rng;
    Item item;
    rng_init(&rng, 5);
    for (int id = ITEM_FATE_NAP; id <= ITEM_FATE_SOCK; id++)
        assert(!item_plain(id) && !item_unique(id) && !item_calling(id) && item_fated(id));
    for (int m = 0; m < content_mob_count; m++)
    {
        int count;
        const Drop *d = drop_rows(content_mobs[m].id, &count);
        for (int cls = 1; cls <= content_class_count; cls++)
        {
            for (int t = 0; t < 40; t++)
                assert(!loot_roll(&rng, &content_mobs[m], LEVEL_MAX, cls, &item) || !item_fated(item.base_id));
            for (int k = 0; k < count; k++)
                for (int t = 0; t < 10; t++)
                    assert(!drop_item(&rng, &d[k], RARITY_COMMON, LEVEL_MAX, cls, &item) || !item_fated(item.base_id));
        }
    }
    for (int shop = 0; shop < SHOP_COUNT; shop++)
        for (int k = 0; k < SHOP_SLOTS; k++)
            assert(!item_fated(shop_item(shop, k).base_id));
    for (int q = 0; q < quest_count; q++)
        for (int cls = 1; cls <= content_class_count; cls++)
            for (int k = 0; k < PRIZE_ITEMS; k++)
                assert(!prize_item(quest_at(q), cls, k, &item) || !item_fated(item.base_id));
}

static void wear(int item)
{
    bool ring = content_item(item)->slot == SLOT_RING;
    party.view.players[0].ring = ring ? item : 0;
    party.view.players[0].amulet = ring ? 0 : item;
}

static int pct(bool third, bool ambush) { return boons_before(&party, 0, 0, third, ambush); }

static void test_boons(void)
{
    party_init(&party, 7);
    PlayerPacket in[NET_MAX_PLAYERS] = { { .id = 1, .class_id = 1, .zone = 1, .weapon = ITEM_SWORD, .x = 500, .y = 500 } };
    party_tick(&party, in);
    Fighter *hero = &party.heroes[0], *mob = &party.enemy[0];
    ArenaMob *m = &party.view.mobs[0];
    memset(party.enemy, 0, sizeof(party.enemy));
    memset(&party.boons, 0, sizeof(party.boons));
    mob->hp = m->max_hp = 1000;
    hero->hp = hero->stats.value[STAT_HP] = 100;
    m->level = 5;
    m->kind = MOB_SLIME;
    m->x = m->y = party.view.players[0].x = party.view.players[0].y = 500;

    wear(ITEM_FATE_NAP);
    assert(pct(false, false) == 130);
    mob->hp = 999;
    assert(pct(true, true) == 100);
    wear(ITEM_FATE_BRANCH);
    assert(pct(false, false) == 100);
    mob->hp = 349;
    assert(pct(false, false) == 125);
    wear(ITEM_FATE_CIRCLE);
    assert(pct(false, false) == 100 && pct(true, false) == 125);
    wear(ITEM_FATE_LENS);
    assert(pct(false, false) == 100 && pct(false, true) == 130);
    wear(ITEM_FATE_BELL);
    assert(pct(false, false) == 100);
    hero->hp = 39;
    assert(pct(false, false) == 125);
    wear(ITEM_FATE_FACE);
    assert(pct(false, false) == 100);
    m->level |= MOB_ELITE;
    assert(pct(false, false) == 112);
    wear(ITEM_FATE_SMUDGE);
    assert(pct(false, false) == 100);
    fighter_add_status(mob, STATUS_SLOW, 30, 60);
    assert(pct(false, false) == 115);
    wear(ITEM_FATE_BEAN);
    assert(pct(false, false) == 100);
    party.hitter[1] = 0;
    boons_kill(&party, 1);
    assert(pct(false, false) == 120 && pct(false, false) == 120);
    for (int t = 0; t < 180; t++)
        boons_tick(&party);
    assert(pct(false, false) == 100);
    wear(ITEM_FATE_CUP);
    boons_evade(&party, 0);
    assert(pct(false, false) == 125 && pct(false, false) == 100); // Csak az első ütés
    wear(ITEM_FATE_WHISTLE);
    assert(pct(false, false) == 100);
    for (int k = 1; k < 5; k++)
    {
        party.enemy[k].hp = 10;
        party.view.mobs[k].x = party.view.mobs[k].y = 510;
        party.view.mobs[k].state |= MOB_ANGRY;
    }
    assert(pct(false, false) == 118); // Négy is csak háromnak számít

    // A családok pecsétjei
    wear(ITEM_FATE_HAND);
    assert(pct(false, false) == 100);
    for (int k = 1; k < 5; k++)
        party.view.mobs[k].state &= ~MOB_ANGRY;
    assert(pct(false, false) == 118);
    wear(ITEM_FATE_SOCK);
    hero->hp = 90;
    assert(pct(false, false) == 100);
    hero->hp = 91;
    assert(pct(false, false) == 115);
    memset(hero->statuses, 0, sizeof(hero->statuses));
    boons_kill(&party, 1);
    assert(!hero->statuses[STATUS_GUARD].frames_left);
    wear(ITEM_FATE_SPOON);
    boons_kill(&party, 1);
    assert(hero->statuses[STATUS_GUARD].frames_left == 120 && pct(false, false) == 100);

    party.view.players[0].id = 1;
    party.view.players[0].zone = party.view.zone;
    // A rúnák: érvényes tárgy marad, és csak a sajátja szerint hat.
    Item *w = &party.weapons[0];
    Rng rng;
    rng_init(&rng, 3);
    item_make(&rng, ITEM_SWORD, RARITY_RARE, 5, w);
    Stats plain = { 0 }, carved = { 0 };
    item_add_stats(w, &plain);
    w->affixes[EXTRA_RUNE].extra = RUNE_SOUL + SOUL_HEART;
    item_add_stats(w, &carved);
    assert(item_valid(w) && carved.value[STAT_HP] > plain.value[STAT_HP]);
    memset(hero->statuses, 0, sizeof(hero->statuses));
    boons_after(&party, 0, 0, true, false);
    assert(!hero->statuses[STATUS_GUARD].frames_left);
    boons_after(&party, 0, 0, false, true);
    assert(hero->statuses[STATUS_GUARD].frames_left);
    w->affixes[EXTRA_RUNE].extra = RUNE_SOUL + SOUL_PURSE;
    hero->mana = 0;
    hero->stats.value[STAT_MANA] = 100;
    boons_after(&party, 0, 0, false, true);
    assert(!hero->mana);
    boons_after(&party, 0, 0, true, false);
    assert(hero->mana == 3);
    w->affixes[EXTRA_RUNE].extra = RUNE_SOUL + SOUL_TRICK;
    boons_after(&party, 0, 0, false, true);
    assert(mob->statuses[STATUS_POISON].frames_left);
    // A rejtettek
    memset(party.enemy, 0, sizeof(party.enemy));
    memset(&party.boons, 0, sizeof(party.boons));
    party.view.players[0].ring = party.view.players[0].amulet = 0;
    mob->hp = 500;
    hero->hp = 100;
    party.view.rewards[0].garas = 2600;
    assert(pct(false, false) == 100);
    w->affixes[EXTRA_RUNE].extra = RUNE_SOUL + RUNE_PURE_PURSE;
    assert(pct(false, false) == 105);
    party.view.rewards[0].garas = GARAS_MAX;
    assert(pct(false, false) == 115);
    w->affixes[EXTRA_RUNE].extra = RUNE_SOUL + RUNE_PURE_TRICK;
    for (int k = 1; k <= 21; k++)
        assert(pct(false, false) == (k % 7 ? 100 : 200));
    w->affixes[EXTRA_RUNE].extra = RUNE_SOUL + RUNE_LIE;
    memset(hero->statuses, 0, sizeof(hero->statuses));
    boons_evade(&party, 0);
    assert(hero->statuses[STATUS_GUARD].frames_left == 60);
    w->affixes[EXTRA_RUNE].extra = RUNE_SOUL + RUNE_PURE;
    memset(hero->statuses, 0, sizeof(hero->statuses));
    boons_tick(&party);
    assert(!hero->statuses[STATUS_GUARD].frames_left);
    hero->hp = 19;
    boons_tick(&party);
    assert(hero->statuses[STATUS_GUARD].frames_left);
    w->affixes[EXTRA_RUNE].extra = RUNE_SOUL + RUNE_KIND;
    hero->mana = 0;
    party.hitter[0] = 0;
    boons_kill(&party, 0);
    assert(hero->mana == 5);
    w->affixes[EXTRA_RUNE].extra = RUNE_SOUL + RUNE_CUT;
    party.enemy[1].hp = party.view.mobs[1].max_hp = 1000;
    party.view.mobs[1].x = party.view.mobs[1].y = 510;
    boons_kill(&party, 0);
    assert(party.enemy[1].hp == 1000); // Az áldozat nem volt beteg
    fighter_add_status(mob, STATUS_POISON, 5, 60);
    boons_tick(&party);
    mob->hp = 1; // Igazi ütés öli meg: az állapotai ezzel elvesznek
    hero->stats.value[STAT_ATTACK] = 500;
    fighter_hit(&party.rng, hero, mob, 500);
    assert(!fighter_alive(mob) && !mob->statuses[STATUS_POISON].frames_left);
    boons_kill(&party, 0);
    assert(party.enemy[1].hp < 1000);
    for (int r = 0; r < SOUL_RUNES; r++)
    {
        w->affixes[EXTRA_RUNE].extra = RUNE_SOUL + r;
        assert(item_valid(w) && soul_rune_name(r) && soul_rune_text(r));
    }
    w->affixes[EXTRA_RUNE].extra = RUNE_SOUL + SOUL_RUNES;
    assert(!item_valid(w));
}

int main(void)
{
    test_table();
    test_choices();
    test_repute();
    test_only_here();
    test_boons();
    printf("Döntések rendben\n");
    return 0;
}
