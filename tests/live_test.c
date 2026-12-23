// Az élő világ szabályai: legendás képességek és a főellenségek trükkjei.
// Mindet négy játékossal, a gazda igazi menetével.

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "land.h"
#include "journal.h"
#include "nodes.h"
#include "fx.h"
#include "lug.h"
#include "maps.h"
#include "net_party.h"
#include "packs.h"
#include "pets.h"
#include "regions.h"
#include "world.h"

static NetParty party;
static HostPacket *const v = &party.view;
static PlayerPacket in[NET_MAX_PLAYERS];
static int cx;
#define CZ (HALL_Z * 16)

static void tick(int frames)
{
    while (frames-- > 0)
        party_tick(&party, in);
}

static void press(int i, int action)
{
    in[i].action = action;
    ++in[i].attack;
    tick(1);
}

// A rajz (content/) egy mezője a világban, 1/16 mezőben.
static void drawn(int x, int z, uint16_t *to_x, uint16_t *to_y)
{
    land_from_plan(x, z, &x, &z);
    *to_x = x * 16;
    *to_y = z * 16;
}

static void team(int players, int cls, int weapon, int level, int x, int y)
{
    party_init(&party, 40 + weapon + level);
    memset(in, 0, sizeof(in));
    for (int i = 0; i < players; i++)
    {
        party_welcome(&party, i, &(Carry){ .level = level, .potions = 5, .garas = 200 });
        in[i] = (PlayerPacket){ .id = i + 1, .class_id = cls, .zone = 2, .weapon = weapon, .x = x, .y = y };
    }
    tick(1);
    for (int i = 0; i < players; i++)
        assert(v->players[i].id);
}

static void arm(int i, int weapon)
{
    party.weapons[i] = (Item){ .base_id = weapon, .rarity = RARITY_LEGENDARY, .level = 18 };
    v->players[i].weapon = in[i].weapon = weapon;
    v->rewards[i].rarity = RARITY_LEGENDARY;
}

static int wielder(int weapon)
{
    int cls = CLASS_WARRIOR;
    while (!class_can_use(content_class(cls), content_item(weapon)))
        cls++;
    assert(content_class(cls));
    return cls;
}

// Három szívós, elkábult ellenfél a bányában. Más tábor közben nem ébred.
static int camp_mobs(void)
{
    in[0].x = in[1].x = (ROOM_LEFT(ROOM_MINE) + 7) * 16;
    in[0].y = in[1].y = (ROOM_NORTH(ROOM_MINE) + 9) * 16;
    for (int m = 0; m < CAMP_SLOTS; m++)
    {
        party_remove_mob(&party, m);
        party.camps.camp[m] = CAMP_LENT;
    }
    party.happen.wait = 60000;
    tick(20);
    for (int m = 6; m < 9; m++)
    {
        party_add_mob(&party, m, MOB_SLIME, 18, in[0].x + 12 * (m - 6), in[0].y);
        party.enemy[m].stats.value[STAT_HP] = party.enemy[m].hp = v->mobs[m].hp = v->mobs[m].max_hp = 30000;
        party.enemy[m].statuses[STATUS_STUN] = (StatusEffect){ 0, 20000 };
        party.minds[m].leashed = true;
        party.minds[m].home_x = in[0].x;
        party.minds[m].home_y = in[0].y;
    }
    return 6;
}

static void setup(int weapon)
{
    int cls = wielder(weapon), start = arena_weapon(cls, 0);
    party_init(&party, weapon);
    memset(in, 0, sizeof(in));
    for (int i = 0; i < 2; i++)
    {
        party_welcome(&party, i, &(Carry){ .level = 20, .potions = 5 });
        in[i] = (PlayerPacket){ .id = i + 1, .class_id = cls, .zone = 2, .weapon = start,
                                .x = (ROOM_LEFT(ROOM_MINE) + 7) * 16, .y = (ROOM_NORTH(ROOM_MINE) + 9) * 16 };
    }
    tick(1);
    assert(v->players[0].id);
    arm(0, weapon);
}

static int zones(int kind)
{
    int n = 0;
    for (int k = 0; k < ZONES; k++)
        n += v->live.zones[k].kind == kind;
    return n;
}

static void roll(int i)
{
    party.dodge[i] = 0;
    press(i, EVADE);
}

static int lost(int m) { return 30000 - party.enemy[m].hp; }

static void perfect(void)
{
    party.cooldown[0] = 0;
    party.since[0] = 100;
    press(0, PERFECT);
    tick(20);
}

static void test_powers(void)
{
    int count = 0;
    for (int k = 0; k < content_item_count; k++)
    {
        Item item = { .base_id = content_items[k].id, .rarity = RARITY_LEGENDARY, .level = 18 };
        count += item_power(&item) != POWER_NONE;
        assert(!item_power(&item) || ((item_unique(item.base_id) || item_calling(item.base_id)) && item_power_text(&item)));
        item.rarity = RARITY_HEROIC;
        assert(item_power(&item) == POWER_NONE && !item_power_text(&item));
    }
    assert(count == 12 + 6); // Az egyedi és a kasztfegyverek

    setup(ITEM_SUNEDGE);
    int m = camp_mobs();
    roll(0);
    tick(70);
    assert(zones(ZONE_FIRE) >= 2 && lost(m) > 0);
    tick(4 * COMBAT_FPS);
    assert(!zones(ZONE_FIRE));

    setup(ITEM_BASALT_AXE);
    m = camp_mobs();
    party.enemy[m].hp = 1;
    party.cooldown[0] = 0;
    press(0, BASIC);
    tick(3);
    assert(!v->mobs[m].hp && zones(ZONE_BOOM) && lost(m + 1) > 0 && lost(m + 2) > 0);

    setup(ITEM_COMET);
    m = camp_mobs();
    in[0].lock = m + 1;
    press(0, BASIC);
    tick(30);
    assert(lost(m) > 0 && lost(m + 1) > 0 && lost(m + 2) > 0);

    setup(ITEM_FANG);
    m = camp_mobs();
    roll(0);
    tick(10);
    assert(lost(m) > 0 && lost(m + 1) > 0);
    int once = lost(m);
    tick(20);
    assert(lost(m) == once); // Egy gurulás egyszer szúr

    for (int twice = 0; twice < 2; twice++)
    {
        setup(twice ? ITEM_STARFALL : ITEM_GLACIER);
        m = camp_mobs();
        // Bármelyik kaszt földre célzott vagy maga körüli képessége.
        const SkillDef *s = NULL;
        for (int n = 0; n < content_skill_count; n++)
            if (content_skills[n].class_id == in[0].class_id && content_skills[n].damage_pct
                && content_skills[n].target == TARGET_GROUND)
                s = &content_skills[n];
        assert(s);
        party.bars[0].id[0] = s->id;
        for (int k = 0; k < TREE_NODES; k++)
            if (tree_skill(s->class_id, k) == s)
                tree_set(&party.books[0], k, 1);
        party.heroes[0].stats.value[STAT_CRIT] = 0;
        party.heroes[0].mana = 999;
        in[0].aim_x = in[0].x;
        in[0].aim_y = in[0].y;
        press(0, X_SKILL);
        tick(37);
        int first = lost(m);
        assert(first > 0 && zones(ZONE_ICE) == !twice);
        tick(40);
        assert(lost(m) > first);
        assert(!twice || lost(m) - first < first * 4 / 5); // A második csapás gyengébb
        assert(twice || party.enemy[m].statuses[STATUS_SLOW].frames_left);
    }

    setup(ITEM_TIDE);
    camp_mobs();
    party.heroes[0].hp = party.heroes[1].hp = 20;
    press(0, DRINK);
    assert(party.heroes[1].hp > 60 && zones(ZONE_SOUL));

    setup(ITEM_THUNDER);
    m = camp_mobs();
    perfect();
    assert(lost(m) && lost(m + 1) && lost(m + 2) && zones(ZONE_BOLT) == 3);

    setup(ITEM_COBRA);
    m = camp_mobs();
    party.enemy[m].hp = 1;
    party.enemy[m].statuses[STATUS_POISON] = (StatusEffect){ 9, 300 };
    tick(1);
    party.cooldown[0] = 0;
    press(0, BASIC);
    tick(14);
    assert(!v->mobs[m].hp && party.enemy[m + 1].statuses[STATUS_POISON].frames_left);

    setup(ITEM_ECLIPSE);
    camp_mobs();
    party.heroes[0].hp = 0;
    tick(1);
    assert(party.heroes[0].hp > 0 && zones(ZONE_SOUL));
    party.heroes[0].hp = 0;
    tick(5);
    assert(!party.heroes[0].hp); // Percenként csak egyszer

    setup(ITEM_ORBIT);
    m = camp_mobs();
    camps_alert(&party, m, 0);
    tick(100);
    assert(lost(m) > 0);

    setup(ITEM_QUAKE);
    m = camp_mobs();
    for (int k = 0; k < 3; k++)
        party.enemy[m + k].statuses[STATUS_STUN].frames_left = 0;
    perfect();
    assert(party.enemy[m + 1].statuses[STATUS_STUN].frames_left && zones(ZONE_SHOCK));
}

// A csarnok urához viszi a csapatot.
static void enter_hall(int hall, int players)
{
    cx = (32 * hall + 12) * 16;
    team(players, CLASS_WARRIOR, ITEM_SWORD, 30, cx, CZ + 60);
    for (int t = 0; t < 4000 && v->wave < 2; t++)
    {
        for (int m = 0; m < WAVE_COUNT; m++)
            party.enemy[m].hp = 0;
        v->hall.done = v->hall.need;
        tick(1);
    }
    assert(v->wave == 2 && v->mobs[0].kind == hall_boss(hall));
}

static void full(void)
{
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        party.heroes[i].stats.value[STAT_HP] = party.heroes[i].hp = 5000;
        party.heroes[i].statuses[STATUS_POISON] = (StatusEffect){ 0 };
    }
}

static void put(int i, int x, int z)
{
    in[i].x = cx + x;
    in[i].y = CZ + z;
}

// Amit egy figyelmes játékos tesz.
static void obey(int i, int slack)
{
    const TrickView *t = &v->live.trick;
    int x, z, left = t->left - 1, age = t->span - left;
    switch (t->kind)
    {
        case TRICK_EGGS: case TRICK_TOLL:
            put(i, t->spots[(age / 30 + i) % (t->kind == TRICK_EGGS ? 4 : 3)][0] * 2,
                t->spots[(age / 30 + i) % (t->kind == TRICK_EGGS ? 4 : 3)][1] * 2);
            break;
        case TRICK_BASIN:
            put(i, t->spots[t->turn & 3][0] * 2, t->spots[t->turn & 3][1] * 2);
            break;
        case TRICK_POOLS: put(i, age < 50 ? in[i].x - cx : -150 + i * 100, age < 50 ? in[i].y - CZ : 185); break;
        case TRICK_HUSH: break;
        case TRICK_CURRENT: put(i, t->spots[0][0] * -80, t->spots[0][1] * -80); break;
        case TRICK_BOMB:
            if (i == t->who)
                put(i, v->mobs[0].x - cx, v->mobs[0].y - CZ);
            else
                put(i, 150, 150);
            break;
        case TRICK_BEAM: trick_beam(t, left, &x, &z); put(i, x, z); break;
        case TRICK_GEESE:
            for (int k = 0; k < LANES; k++)
                if (!(t->taken & 1 << k))
                    put(i, 0, k * LANE_W - LANES * LANE_W / 2 + LANE_W / 2);
            break;
        case TRICK_SHRINK: put(i, slack, 0); break;
        case TRICK_RINGS: put(i, 0, 60); v->rewards[i].evade = 5; break;
        case TRICK_RAY: put(i, 0, 0); break;
        default: break;
    }
}

static void test_tricks(void)
{
    for (int hall = 0; hall < HALL_COUNT; hall++)
        for (int good = 0; good < 2; good++)
        {
            enter_hall(hall, 4);
            full();
            int boss = 0, start = 0, frames = 0, events = 0;
            TrickView seen = { 0 };
            for (int t = 0; t < 1400 && !(seen.kind && !v->live.trick.kind); t++)
            {
                party.swing[0] = 200; // Most csak a trükk számít
                v->mobs[0].x = cx;
                v->mobs[0].y = CZ - 40;
                if (!v->live.trick.kind)
                {
                    // A rossz csapat rossz helyen áll: szétszórva, a szélen.
                    for (int i = 0; i < 4; i++)
                        put(i, i & 1 ? 178 : -178, -174 + i * 116);
                    full();
                    party.enemy[0].hp = v->mobs[0].max_hp / 2 + 100;
                    boss = party.enemy[0].hp;
                    party.enemy[0].statuses[STATUS_GUARD] = (StatusEffect){ 0 };
                }
                else
                {
                    seen = v->live.trick;
                    frames++;
                    for (int i = 0; i < 4; i++)
                    {
                        if (good)
                            obey(i, i * 8);
                        else if (seen.kind == TRICK_HUSH || seen.kind == TRICK_BOMB)
                            put(i, (seen.left + i) % 60 - 30, 60);
                        else if (seen.kind == TRICK_POOLS)
                            put(i, seen.spots[i][0] * 2, seen.spots[i][1] * 2);
                        else if (seen.kind == TRICK_CURRENT)
                            put(i, seen.spots[0][0] * 170, seen.spots[0][1] * 170);
                        else if (seen.kind == TRICK_GEESE)
                            for (int k = 0; k < LANES; k++)
                                if (seen.taken & 1 << k)
                                    put(i, 0, k * LANE_W - LANES * LANE_W / 2 + LANE_W / 2);
                    }
                }
                tick(1);
                // A segítők nem zavarnak bele.
                for (int m = 1; m < WAVE_COUNT; m++)
                    party.enemy[m].hp = 0;
            }
            assert(seen.kind == trick_of(hall_boss(hall)) && frames > 0);
            assert(trick_text(&seen, 0));
            for (int i = 0; i < 4; i++)
                start += 5000 - party.heroes[i].hp;
            events = party.enemy[0].hp - boss;
            if (good)
                assert(start == 0 && events <= 0);
            else
                assert(start > 0 || events > 0);
            if (good && seen.kind == TRICK_BOMB)
                assert(events < 0); // Visszakapta
            if (!good && seen.kind == TRICK_TOLL)
                assert(v->rewards[0].garas < 200);
        }
    // Egyedül is végigmegy, és a fal felé sodor.
    TrickView t = { .kind = TRICK_CURRENT, .left = 100, .span = 270, .spots = { { 1, 0 } } };
    int32_t x, z;
    assert(trick_push(&t, &x, &z) && x > 0 && !z);
    enter_hall(4, 1);
    tick(1500);
}

// Fokozat csapatban: a próbák és a trükkök egymás után jönnek, ami nem fér az
// életbe, az páncél, és legendás ráadás csak csapatban jár.
static void test_mixed(void)
{
    for (int group = 0; group < 2; group++)
    {
        int legends = 0;
        for (int run = 0; run < 12; run++)
        {
            cx = (32 * 2 + 12) * 16;
            team(4, CLASS_WARRIOR, ITEM_SWORD, 50, 832, 744);
            party.rng.state += run * 977;
            for (int i = 0; i < 4; i++)
            {
                v->rewards[i].grade = 9;
                put(i, 30 * i - 45, 60);
                in[i].pose = group ? POSE_GROUP : 0;
            }
            party.wish = 10;
            tick(1);
            assert(v->live.grade.grade == 10 && v->trial.mode == (group ? TRIAL_GROUP : TRIAL_STORY));
            for (int t = 0; t < 4000 && v->wave < 2; t++)
            {
                for (int m = 0; m < WAVE_COUNT; m++)
                    party.enemy[m].hp = 0;
                v->hall.done = v->hall.need;
                full();
                tick(1);
            }
            assert(v->mobs[0].kind == hall_boss(2) && v->mobs[0].max_hp <= 60000);
            assert(!group || (v->mobs[0].max_hp == 60000 && party.tough > 0 && party.tough < 80));
            int tricks = 0, trials = 0;
            for (int t = 0; t < (run ? 0 : 60 * 60); t++)
            {
                full();
                tick(1);
                bool trial = v->trial.captive || v->trial.cast;
                assert(!(trial && v->live.trick.kind)); // Sosem egyszerre
                assert(!v->mobs[0].hp || v->hall.shield || party.enemy[0].statuses[STATUS_GUARD].value == party.tough);
                tricks += v->live.trick.kind != 0;
                trials += trial;
                if (v->trial.captive && v->trial.captive != 1) // Az első mindig segít
                {
                    in[0].x = in[v->trial.captive - 1].x;
                    in[0].y = in[v->trial.captive - 1].y;
                }
                if (v->trial.cast)
                {
                    trial_struck(&party, 0);
                    trial_struck(&party, 1);
                }
            }
            assert(run || (tricks && !trials == !group));
            for (int i = 0; i < 4; i++)
                memset(party.gifts[i], 0, sizeof(party.gifts[i]));
            for (int i = 0; i < 4; i++)
                grades_reward(&party, i, 0);
            for (int i = 0; i < 4; i++)
            {
                assert(party.gifts[i][0].rarity >= RARITY_HEROIC && !party.gifts[i][1].base_id);
                legends += party.gifts[i][0].rarity == RARITY_LEGENDARY;
            }
        }
        assert(group ? legends > 10 : !legends);
    }
}

static void test_grades(void)
{
    // Egymás utáni heteken mindig más pár jön, és a kettő sosem ugyanaz.
    party_init(&party, 1);
    int seen = 0;
    for (int week = 2900; week < 2960; week++)
    {
        uint8_t old[2] = { v->live.grade.rules[0], v->live.grade.rules[1] };
        grades_week(&party, week);
        const uint8_t *r = v->live.grade.rules;
        assert(r[0] && r[1] && r[0] != r[1] && r[0] < RULE_COUNT && r[1] < RULE_COUNT && r[0] != old[0]);
        assert(*rule_text(r[0]));
        seen |= 1 << r[0] | 1 << r[1];
    }
    assert(seen == (1 << RULE_COUNT) - 2);

    int hp[2], garas[2];
    for (int round = 0; round < 2; round++)
    {
        cx = 12 * 16;
        team(4, CLASS_WARRIOR, ITEM_SWORD, 50, 832, 744);
        in[0].arg = 2;
        press(0, GRADE); // Előbb az elsőt kell teljesíteni
        assert(!party.wish);
        in[0].arg = round;
        press(0, GRADE);
        for (int i = 0; i < 4; i++)
            put(i, 0, 120);
        tick(2);
        assert(v->live.grade.grade == round);
        v->live.grade.rules[0] = RULE_BURST;
        full();
        put(1, -64, -64);
        in[1].action = BASIC;
        v->mobs[0].kind = MOB_GOOSE; // Pöfeteg nem lehet: az magától is szétpukkan
        party.enemy[0].hp = 0;
        tick(1);
        assert(zones(ZONE_FUSE) == round);
        for (int t = 0; t < 70; t++) // Csak a robbanás sebezhessen, az őrség ne
        {
            for (int m = 1; m < WAVE_COUNT; m++)
            {
                party.swing[m] = 200;
                v->mobs[m].warning = 0;
            }
            tick(1);
        }
        assert((party.heroes[1].hp < 5000) == round);
        for (int t = 0; t < 4000 && v->wave < 2; t++)
        {
            for (int m = 0; m < WAVE_COUNT; m++)
                party.enemy[m].hp = 0;
            v->hall.done = v->hall.need;
            full();
            tick(1);
        }
        assert(v->mobs[0].kind == hall_boss(0));
        hp[round] = v->mobs[0].max_hp;
        garas[round] = v->rewards[0].garas;
        int drops = v->rewards[0].drops;
        party.enemy[0].hp = 0;
        tick(120);
        garas[round] = v->rewards[0].garas - garas[round];
        assert(v->rewards[0].grade == round && (uint8_t)(v->rewards[0].drops - drops) == 1 + round);
        assert(!round || v->rewards[0].last_drop.rarity >= RARITY_HEROIC);
        Carry c;
        assert(party_carry(v, 0, &c) && c.grade == round);
        carry_clean(&c, CLASS_WARRIOR);
        assert(c.grade == round);
        c.level = 49;
        carry_clean(&c, CLASS_WARRIOR);
        assert(!c.grade);
        for (int i = 0; i < 4; i++)
        {
            in[i].x = 832;
            in[i].y = 744;
        }
        tick(1);
        assert(!v->live.grade.grade && !party.wish);
    }
    assert(hp[1] > hp[0] * 11 / 10 && garas[1] > garas[0]);
    // Elkésett kérésnél a menet az új fokozaton indul újra.
    in[0].arg = 1;
    for (int i = 0; i < 4; i++)
        put(i, 0, 120);
    tick(5);
    assert(!v->live.grade.grade);
    press(0, GRADE);
    tick(1);
    assert(v->live.grade.grade == 1 && v->wave == 0);
    // Minden szabály mellett végig lehet állni a termet.
    for (int rule = 1; rule < RULE_COUNT; rule++)
    {
        v->live.grade.rules[0] = rule;
        full();
        tick(500);
    }
}

// Két területre ható képesség egymásra rakva: harmadik robbanás, mindkettő hatásával.
static void test_stack(void)
{
    const SkillDef *meteor = content_skill(SKILL_METEOR), *cloud = content_skill(SKILL_TOXIC_CLOUD);
    cx = 832;
    int dealt[4];
    for (int round = 0; round < 4; round++)
    {
        team(3, CLASS_MAGE, ITEM_STAFF, 30, 832, 744);
        tick(2);
        party_add_mob(&party, 0, MOB_LAVA_GIANT, 20, 860, 744);
        int x = v->mobs[0].x, y = v->mobs[0].y;
        party.enemy[0].hp = party.enemy[0].stats.value[STAT_HP] = 50000;
        assert(!stack_land(&party, 0, meteor, x, y));
        assert(!stack_land(&party, 0, cloud, x, y)); // Magamra nem rakhatok
        party.stacks = (StackBrain){ 0 };
        assert(!stack_land(&party, 0, meteor, x, y));
        for (int k = 0; k < (round == 1 ? STACK_WAIT + 1 : 20); k++)
            stack_tick(&party); // Az 1. körben elkésik
        int events = v->rewards[0].events, mine = v->rewards[1].events;
        bool fused = stack_land(&party, 1, cloud, x + (round == 2 ? 200 : 20), y); // A 2. körben messze csap le
        assert(fused == (round == 0 || round == 3));
        assert((v->rewards[0].events != events) == fused && (v->rewards[1].events != mine) == fused);
        if (fused)
            assert(v->rewards[0].event == EVENT_FUSE && party.enemy[0].statuses[STATUS_POISON].frames_left);
        if (round == 3)
            assert(stack_land(&party, 2, meteor, x, y)); // A harmadik még nagyobbat szól
        dealt[round] = 50000 - party.enemy[0].hp;
    }
    assert(dealt[0] > 0 && !dealt[1] && !dealt[2] && dealt[3] > dealt[0] * 2);
    // Üres helyen nincs mit összeolvasztani, és a két kör megmarad.
    party_remove_mob(&party, 0);
    party.stacks = (StackBrain){ 0 };
    assert(!stack_land(&party, 0, meteor, 400, 400) && !stack_land(&party, 1, meteor, 400, 400));
    assert(party.stacks.list[0].left && party.stacks.list[1].left);
}

// Elterült társ: a felsegítés áll, amíg viszik, letéve folytatódik.
static void test_lug(void)
{
    cx = 832;
    team(3, CLASS_WARRIOR, ITEM_SWORD, 20, 832, 744);
    tick(5);
    assert(lug_carrier(v, 1) < 0 && lug_reach(v, 0) < 0 && !lug_hint(v, 0));
    party.heroes[1].hp = 0;
    in[2].x += 100;
    tick(2);
    assert(lug_fallen(v, 1) && lug_reach(v, 0) == 1 && lug_reach(v, 2) < 0 && lug_reach(v, 1) < 0);
    lug_toggle(v, 0);
    in[0].work = lug_work();
    assert(in[0].work == WORK_LUG + 1);
    tick(1);
    int lift = v->rewards[1].lift;
    assert(lug_carrier(v, 1) == 0 && lift < LIFT_FRAMES / 2);
    for (int t = 0; t < 100; t++)
    {
        in[0].x += 1;
        in[1].x = in[0].x; // Az elterült saját gépe követi
        in[1].y = in[0].y;
        tick(1);
        lug_update(v, 0, false);
        assert(v->rewards[1].lift == lift && lug_work() && !v->rewards[1].hp);
    }
    // Másvalaki nem veheti el, letéve viszont feláll mellette.
    in[2].x = in[0].x;
    in[2].y = in[0].y;
    tick(1);
    assert(lug_reach(v, 2) < 0);
    lug_toggle(v, 0);
    in[0].work = lug_work();
    assert(!in[0].work);
    tick(LIFT_FRAMES + 2);
    assert(v->rewards[1].hp && lug_carrier(v, 1) < 0);
    // Ha a cipelő is elesik, leejti. Örökké senkit nem lehet vinni.
    party.heroes[1].hp = 0;
    in[2].x += 100;
    tick(1);
    lug_toggle(v, 0);
    in[0].work = lug_work();
    int frames = 0;
    for (; frames < 2000 && !v->rewards[1].hp; frames++)
        tick(1);
    assert(frames > 200 && frames < 1300);
    party.heroes[1].hp = 0;
    tick(1);
    party.heroes[0].hp = 0;
    tick(1);
    lug_update(v, 0, false);
    assert(!lug_work() && lug_carrier(v, 1) < 0);
    in[0].work = 0;
}

static bool even_hall(int hall) { return !(hall & 1); }

static void test_maps(void)
{
    // A mag minden tulajdonsága érvényes, és van választék.
    int halls = 0, bosses = 0, rules = 0;
    for (int seed = 0; seed < 256; seed++)
    {
        char name[40];
        map_name(seed, name, sizeof(name));
        assert(strlen(name) > 5 && boss_kind(map_boss(seed)));
        assert(map_goal(seed, 0) && map_goal(seed, 1) && map_goal(seed, 0) != map_goal(seed, 1) && !map_goal(seed, 2));
        halls |= 1 << map_hall(seed);
        bosses |= 1 << hall_index(map_boss(seed));
        rules |= 1 << map_rule(seed);
        for (int w = 0; w < 2; w++)
            for (int k = 0; k < 3; k++)
                assert(content_mob(map_guard(seed, w, k)) && !boss_kind(map_guard(seed, w, k)));
    }
    assert(halls == (1 << HALL_COUNT) - 1 && bosses == halls && rules == (1 << RULE_COUNT) - 2);

    // A térképtok: csak nyitott csarnokba visz, tele csak jobbat fogad el.
    maps_mine = (Maps){ 0 };
    assert(!maps_add(MAP_FIRST - 1, 1, NULL) && !maps_add(MAP_LAST + 1, 1, NULL));
    for (int k = 0; k < MAP_MAX; k++)
        assert(maps_add(40 + k, k * 37, even_hall) && even_hall(map_hall(maps_mine.list[k].seed)));
    assert(!maps_add(40, 9, NULL) && maps_add(50, 9, NULL) && maps_count() == MAP_MAX && maps_mine.list[0].level == 50);
    maps_mine.list[2].level = 200;
    maps_clean(&maps_mine);
    assert(maps_count() == MAP_MAX - 1 && !maps_mine.list[MAP_MAX - 1].level);

    // Két menet: egy 45-ös és egy 60-as, abban a csarnokban, ahová a mag visz.
    int seed = 0, attack[2], health[2];
    while (map_hall(seed) != 0)
        seed++;
    for (int round = 0; round < 2; round++)
    {
        int level = round ? 60 : 45;
        cx = 12 * 16;
        team(4, CLASS_WARRIOR, ITEM_SWORD, 50, 832, 744);
        grades_week(&party, 2900);
        uint8_t week[2] = { v->live.grade.rules[0], v->live.grade.rules[1] };
        in[0].arg = 61;
        in[0].arg2 = seed;
        press(0, MAP);
        assert(!party.wish);
        in[0].arg = level;
        press(0, MAP);
        for (int i = 0; i < 4; i++)
            put(i, 0, 120);
        tick(2);
        assert(map_live(&v->live.grade) && map_level(&v->live.grade) == level);
        assert(v->live.grade.rules[0] == map_rule(seed) && v->live.grade.rules[1] == seed);
        assert(v->hall.goal == map_goal(seed, 0) && v->mobs[0].kind == map_guard(seed, 0, 0));
        assert(v->mobs[0].level == (round ? 50 : 45));
        maps_mine = (Maps){ .list = { { 38, 7 }, { level, seed } } };
        maps_see(&v->live.grade);
        for (int t = 0; t < 4000 && v->wave < 2; t++)
        {
            for (int m = 0; m < WAVE_COUNT; m++)
                party.enemy[m].hp = 0;
            v->hall.done = v->hall.need;
            full();
            tick(1);
        }
        assert(v->mobs[0].kind == map_boss(seed) && v->mobs[0].max_hp > 5000);
        health[round] = v->mobs[0].max_hp;
        attack[round] = party.enemy[0].stats.value[STAT_ATTACK];
        int drops = v->rewards[1].drops, found = 0, grade = v->rewards[1].grade;
        party.enemy[0].hp = 0;
        for (int t = 0; t < 400; t++)
        {
            uint8_t was = v->craft.seats[1].hauls;
            full();
            tick(1);
            if (was != v->craft.seats[1].hauls && v->craft.seats[1].haul[was % HAULS].kind == HAUL_MAP)
                found = v->craft.seats[1].haul[was % HAULS].n;
        }
        assert(found & MAP_DONE && (found & 127) >= level && (found & 127) <= MAP_LAST);
        assert(v->rewards[1].drops != drops && v->rewards[1].grade == grade);
        for (int i = 0; i < 4; i++)
        {
            in[i].x = 832;
            in[i].y = 744;
        }
        tick(1);
        // Kilépve a hét szabályai jönnek vissza, és csak a bejárt lap fogy el.
        assert(!v->live.grade.grade && v->live.grade.rules[0] == week[0] && v->live.grade.rules[1] == week[1]);
        maps_done();
        assert(maps_count() == 1 && maps_mine.list[0].level == 38);
        maps_done();
        assert(maps_count() == 1);
    }
    assert(health[1] > health[0] && attack[1] > attack[0] * 3 / 2);
    // Másik csarnokban a térkép nem él, a rendes menet indul.
    while (map_hall(seed) == 0)
        seed++;
    in[0].arg = 45;
    in[0].arg2 = seed;
    press(0, MAP);
    put(0, 0, 120);
    tick(2);
    assert(party.area >= 0 && !v->live.grade.grade && v->mobs[0].kind == hall_guard(0, 0));
}

static void test_tame(void)
{
    // Minden faj él valahol a vadonban, és van neve meg képessége.
    int species = 0;
    for (int k = 0; k < content_mob_count; k++)
    {
        int kind = content_mobs[k].id;
        if (!beast_skill(kind))
            continue;
        species++;
        assert(*beast_name(kind) && *beast_text(kind) && !boss_kind(kind) && !giant_kind(kind) && kind < 240);
        bool lives = false;
        for (int c = 0; c < camp_count(); c++)
            lives |= camp_at(c)->kind == kind;
        assert(lives);
    }
    assert(species >= 20);

    // Fejlődés: a gazdája szintjéig, és a 30. szinten vége.
    Beast b = { .species = MOB_WOLF, .hue = 1, .level = 1 };
    assert(!beast_grow(&b, 500, 1) && b.level == 1);
    for (int k = 0; k < 4000; k++)
        beast_grow(&b, 1, 50);
    assert(b.level == TAME_TOP && !b.xp && beast_stage(9) == 0 && beast_stage(10) == 1 && beast_stage(20) == 2);
    Flock f = { .list = { b, { .species = MOB_CLOSING, .hue = 1, .level = 3 }, { .species = MOB_WOLF, .hue = 99, .level = 3 } }, .active = 2 };
    flock_clean(&f);
    assert(f.list[0].species && !f.list[1].species && !f.list[2].species && !f.active);

    // Addig ébreszti a tábort, amíg ritka nem akad benne.
    int camp = 3;
    while (!beast_skill(camp_at(camp)->kind) || camp_at(camp)->count < 2)
        camp++;
    team(4, CLASS_WARRIOR, ITEM_SWORD, 20, camp_at(camp)->x * 16, camp_at(camp)->z * 16);
    TameView *t = &v->live.tame;
    int tries = 0;
    while (!t->slot && tries++ < 400)
    {
        camps_reset(&party);
        for (int m = 0; m < BOSS; m++)
            party_remove_mob(&party, m);
        full();
        tick(8);
    }
    assert(t->slot && tries > 1 && t->hue && !t->tired);
    int j = t->slot - 1, kind = v->mobs[j].kind;
    in[2].x = v->mobs[j].x;
    in[2].y = v->mobs[j].y;
    press(2, TAME); // Amíg erős, nem hagyja magát
    assert(!t->caught);
    uint8_t drops = v->rewards[2].drops, xp = v->rewards[2].progress.xp;
    party.enemy[j].hp = 0; // Egyetlen hatalmas ütés sem öli meg
    full();
    tick(1);
    assert(t->tired && v->mobs[j].hp && party.enemy[j].hp > 0);
    party_blast(&party, 0, v->mobs[j].x, v->mobs[j].y, 10, 900, STATUS_NONE, 0, 0);
    full();
    tick(3);
    assert(v->mobs[j].hp);
    in[2].x = v->mobs[j].x + 200;
    press(2, TAME); // Messziről nem megy
    assert(!t->caught);
    in[2].x = v->mobs[j].x + 10;
    press(2, TAME);
    assert(t->caught == 1 && t->who == 2 && t->species == kind && t->got && t->level >= 1 && !t->slot && !v->mobs[j].hp);
    tick(5);
    assert(v->rewards[2].drops == drops && (uint8_t)v->rewards[2].progress.xp == xp && t->caught == 1);

    // Minden képesség hat: a támadó sebez, a védő véd, a gyógyító gyógyít.
    for (int n = 0; n < content_mob_count; n++)
    {
        BeastSkill skill = beast_skill(content_mobs[n].id);
        if (!skill)
            continue;
        setup(ITEM_SUNEDGE);
        int m = camp_mobs();
        camps_alert(&party, m, 0);
        in[0].mate = content_mobs[n].id;
        in[0].mate_level = 25;
        in[0].mate_hue = 1;
        party.heroes[0].hp = 20;
        bool guard = false;
        for (int k = 0; k < 420; k++)
        {
            tick(1);
            guard |= party.heroes[0].statuses[STATUS_GUARD].frames_left > 0;
        }
        if (skill == BEAST_GUARD)
            assert(guard);
        else if (skill == BEAST_LIGHT)
            assert(party.heroes[0].hp > 20);
        else
            assert(lost(m) + lost(m + 1) + lost(m + 2) > 0);
    }
}

static void test_pals(void)
{
    Pal *pal = party.pals[0];
    uint8_t *state = &v->live.pals[0];
    setup(ITEM_SUNEDGE);
    in[0].mate = 0;
    in[0].pet = 0;
    tick(1);
    assert(!*state && !pal_up(&party, 0));

    // Új társ teljes élettel jön, és a gazdája sebéből neki is jut.
    in[0].mate = MOB_WOLF;
    in[0].mate_hue = 2;
    in[0].mate_level = 20;
    full();
    tick(1);
    assert(*state == PAL_FULL && pal_up(&party, 0));
    int max = party.heroes[0].stats.value[STAT_HP];
    party.heroes[0].hp -= max / 2;
    tick(1);
    int hurt = *state;
    assert(hurt >= 65 && hurt <= 75);
    assert(pal_life(hurt, 20) < pal_max(20) && pal_life(1, 1) >= 1);

    // Aki helyette jön, ép. Az elrakott közben gyógyul, de nem lesz azonnal ép.
    in[0].mate = 0;
    in[0].pet = PET_TURTLE;
    full();
    tick(1);
    assert(*state == PAL_FULL);
    in[0].pet = 0;
    tick(2 * COMBAT_FPS);
    assert(!*state);
    in[0].mate = MOB_WOLF;
    tick(1);
    assert(*state > hurt && *state < PAL_FULL);

    // Akit megtámad, visszaharap.
    int m = camp_mobs(), before = pal->hp;
    camps_alert(&party, m, 0);
    pal_bitten(&party, 0, m);
    assert(pal->hp < before);

    // Kidől, elrakva is pihen tovább, utána fél élettel áll fel.
    pal->hp = 1;
    pal_bitten(&party, 0, m);
    tick(1);
    assert(pal_rest(*state) == PAL_REST || pal_rest(*state) == PAL_REST - 1);
    assert(!pal_up(&party, 0) && !pal_life(*state, 20));
    in[0].mate = 0;
    tick(3 * COMBAT_FPS);
    in[0].mate = MOB_WOLF;
    tick(1);
    assert(pal_rest(*state) && pal_rest(*state) < PAL_REST - 1);
    pal->rest = 1;
    for (int k = 0; k < BOSS; k++)
        party_remove_mob(&party, k);
    full();
    tick(COMBAT_FPS);
    assert(pal_up(&party, 0) && pal->hp >= PAL_FULL / 3);

    // Más játékos nem örökli.
    pals_reset(&party, 0);
    assert(!pal->key && !*state);
    in[0].mate = 0;

    Flock f = { .last = 200 };
    flock_clean(&f);
    assert(!f.last);
}

// Egy esemény az elejétől a végéig, a szörnyei azonnal elesnek.
static void run_event(HappenKind kind)
{
    HappenView *e = &v->live.happen;
    int camp = 0;
    uint16_t home_x, home_y, pub_x, pub_y;
    drawn(60, 24, &home_x, &home_y);
    drawn(76, 58, &pub_x, &pub_y);
    while (abs(camp_at(camp)->x - home_x / 16) + abs(camp_at(camp)->z - home_y / 16) > 60)
        camp++;
    bool brawl = kind == HAPPEN_BRAWL;
    team(4, CLASS_WARRIOR, ITEM_SWORD, 20, brawl ? pub_x : camp_at(camp)->x * 16 + 8, brawl ? pub_y : camp_at(camp)->z * 16 + 8);
    tick(20);
    for (int m = 0; m < BOSS; m++)
        party_remove_mob(&party, m); // Legyen szabad hely
    camps_reset(&party);
    assert(!e->kind && events_start(&party, kind, 0) && e->kind == kind && *happen_name(kind));
    assert(!events_start(&party, kind, 0));
    int first = party.happen.first;
    assert(!first == (kind == HAPPEN_MERCHANT));
    for (int i = 0; i < 4; i++)
    {
        in[i].x = e->x + 10 * i;
        in[i].y = e->y + 20;
    }
    if (kind == HAPPEN_MERCHANT)
    {
        v->rewards[1].garas = 900;
        in[1].arg = 0;
        press(1, EVENT);
        tick(3); // A tárgyat a következő kör adja át
        assert(v->rewards[1].garas == 900 - merchant_price(0) && v->rewards[1].last_drop.rarity >= RARITY_HEROIC);
        press(1, EVENT); // Mindenből egy jut fejenként
        assert(v->rewards[1].garas == 900 - merchant_price(0));
        in[1].arg = 200;
        press(1, EVENT);
        in[1].x += 300;
        in[1].arg = 1;
        press(1, EVENT); // Messziről nem árul
        assert(v->rewards[1].garas == 900 - merchant_price(0));
        for (int t = 0; t < 200 * 60 && e->kind; t++)
            tick(1);
        assert(!e->kind && party.happen.wait);
        return;
    }
    assert(kind != HAPPEN_GIANT || mob_elite(&v->mobs[first]));
    Journal *j = &v->rewards[2].journal;
    j->stage[LINE_GOOSE] = 4;
    assert(journal_current(j, LINE_GOOSE)->mob == KILL_EVENT && journal_take(j, LINE_GOOSE));
    int garas = v->rewards[2].garas, waves = 0, last = -1, from_x = e->x, from_y = e->y, road = party.happen.road;
    bool rolled = false;
    uint8_t drops = v->rewards[2].drops;
    for (int t = 0; t < 90 * 60 && e->state < HAPPEN_WON; t++)
    {
        full();
        if (e->state == HAPPEN_ROLL) // Kísérik
        {
            rolled = true;
            for (int i = 0; i < 4; i++)
            {
                in[i].x = e->x + 10 * i;
                in[i].y = e->y + 20;
            }
        }
        tick(1);
        for (int m = first; m < first + HAPPEN_PACK && e->kind; m++)
            assert(party.camps.camp[m] == CAMP_LENT); // Tábor nem foglalja el
        if (e->state == HAPPEN_RUN && last != e->wave)
        {
            last = e->wave;
            waves++;
        }
        for (int m = first; t % 90 == 89 && m < first + HAPPEN_PACK; m++)
            party.enemy[m].hp = 0;
    }
    assert(e->state == HAPPEN_WON && waves == (kind == HAPPEN_GIANT ? 0 : kind == HAPPEN_MOLE ? 1 : HAPPEN_WAVES));
    assert(journal_ready(j, LINE_GOOSE));
    if (kind == HAPPEN_CARAVAN)
        assert(rolled == (road > 0) && abs(e->x - from_x) + abs(e->y - from_y) >= road);
    tick(3); // A tárgyat a következő kör adja át
    assert(v->rewards[2].garas >= garas + 170 && v->rewards[2].drops != drops);
    tick(8 * 60);
    assert(!e->kind && !party.happen.first);
    for (int m = 0; m < CAMP_SLOTS; m++)
        assert(party.camps.camp[m] != CAMP_LENT); // Mind visszakerült
}

// Esemény közben csarnokba mennek: a hullámot az esemény vége nem bántja.
static void leave_for_hall(void)
{
    uint16_t wild_x, wild_y;
    drawn(57, 158, &wild_x, &wild_y);
    team(1, CLASS_WARRIOR, ITEM_SWORD, 20, wild_x, wild_y);
    tick(20);
    for (int m = 0; m < BOSS; m++)
        party_remove_mob(&party, m);
    camps_reset(&party);
    assert(events_start(&party, HAPPEN_GEESE, 0) && party.happen.first >= WAVE_COUNT);
    in[0].x = 12 * 16;
    in[0].y = HALL_Z * 16 + 60;
    int waves = 0;
    for (int t = 0; t < 200 * 60 && v->live.happen.kind; t++)
    {
        full();
        int before[WAVE_COUNT];
        for (int m = 0; m < WAVE_COUNT; m++)
            before[m] = v->mobs[m].hp;
        tick(1);
        for (int m = 0; m < WAVE_COUNT; m++)
        {
            waves += before[m] > 0;
            assert(!before[m] || v->mobs[m].hp);
        }
    }
    assert(waves && !v->live.happen.kind);
}

// A vakond elfut, és ha nem érik utol, elássa magát: jutalom nincs.
static void mole_escapes(void)
{
    HappenView *e = &v->live.happen;
    uint16_t wild_x, wild_y;
    drawn(57, 158, &wild_x, &wild_y);
    team(1, CLASS_WARRIOR, ITEM_SWORD, 20, wild_x, wild_y);
    tick(20);
    for (int m = 0; m < BOSS; m++)
        party_remove_mob(&party, m);
    camps_reset(&party);
    assert(events_start(&party, HAPPEN_MOLE, 0));
    int garas = v->rewards[0].garas;
    in[0].x = e->x + 12 * 16;
    in[0].y = e->y;
    for (int t = 0; t < 60 * 60 && e->state < HAPPEN_WON; t++)
    {
        full();
        tick(1);
    }
    assert(e->state == HAPPEN_LOST && v->rewards[0].garas <= garas && !v->mobs[party.happen.first].hp);
}

// A karaván a történettel megnyíló vidékeken is elindul, a zártakra nem megy.
static void far_roads(void)
{
    for (int open = 0; open < 2; open++)
    {
        int rolls = 0;
        for (int c = 0, tried = 0; c < camp_count() && tried < 12; c += 23)
        {
            const Camp *camp = camp_at(c);
            if (story_need(camp->x, camp->z) < 4)
                continue;
            tried++;
            team(1, CLASS_WARRIOR, ITEM_SWORD, 20, camp->x * 16 + 8, camp->z * 16 + 8);
            v->rewards[0].journal.stage[LINE_MAIN] = open ? STAGES : 0;
            assert(open ? party_story(v) >= 8 : !party_story(v));
            for (int m = 0; m < BOSS; m++)
                party_remove_mob(&party, m);
            camps_reset(&party);
            if (!events_start(&party, HAPPEN_CARAVAN, 0))
                continue;
            const HappenView *e = &v->live.happen;
            assert(story_need(e->x / 16, e->y / 16) <= party_story(v));
            rolls += party.happen.road > 0 && story_need(e->x / 16, e->y / 16);
        }
        assert(open ? rolls > 0 : !rolls);
    }
}

static void test_events(void)
{
    far_roads();
    leave_for_hall();
    mole_escapes();
    for (int kind = HAPPEN_BRAWL; kind < HAPPENS; kind++)
        run_event(kind);
    // A magára hagyott karaván odavész, és magától is jön új esemény.
    HappenView *e = &v->live.happen;
    int camp = 0;
    uint16_t home_x, home_y, pub_x, pub_y;
    drawn(60, 24, &home_x, &home_y);
    drawn(76, 58, &pub_x, &pub_y);
    while (abs(camp_at(camp)->x - home_x / 16) + abs(camp_at(camp)->z - home_y / 16) > 60)
        camp++;
    team(1, CLASS_WARRIOR, ITEM_SWORD, 20, camp_at(camp)->x * 16 + 8, camp_at(camp)->z * 16 + 8);
    for (int m = 0; m < BOSS; m++)
        party_remove_mob(&party, m);
    camps_reset(&party);
    assert(events_start(&party, HAPPEN_CARAVAN, 0));
    in[0].x = e->x + 9 * 16;
    in[0].y = e->y;
    for (int t = 0; t < 170 * 60 && e->state < HAPPEN_WON && e->kind; t++)
    {
        full();
        tick(1);
        if (e->state == HAPPEN_RUN)
        {
            in[0].x = e->x + 20 * 16;
            for (int m = party.happen.first; m < party.happen.first + HAPPEN_PACK; m++)
                party.minds[m].state = MOB_PATROL;
        }
    }
    assert(e->state == HAPPEN_LOST);
    int seen = 0;
    uint8_t serial = e->serial;
    for (int t = 0; t < 12 * 60 * 60 && seen < 2; t++)
    {
        full();
        tick(1);
        if (e->serial != serial)
        {
            serial = e->serial;
            seen++;
        }
    }
    assert(seen == 2);
}

static void test_den(void)
{
    // A bútorhelyek szabad padlón vannak, nem egymáson, és nem az ajtóban.
    for (int k = 0; k < DEN_PLACES; k++)
    {
        int x, z, a, b;
        den_spot(k, &x, &z);
        assert(room_index(x, z) == ROOM_DEN && world_prop(x, z) == PROP_NONE);
        assert((x - DEN_X) * (x - DEN_X) + (z - DEN_Z) * (z - DEN_Z) > 9);
        for (int n = 0; n < k; n++)
        {
            den_spot(n, &a, &b);
            assert((x - a) * (x - a) + (z - b) * (z - b) >= 9);
        }
    }
    assert(den_furniture_count <= 32 && !den_furniture(den_furniture_count) && !den_furniture(-1));
    DenLook look = { .place = { 200, 3 }, .trophies = 0xffff };
    den_clean(&look);
    assert(!look.place[0] && look.place[1] == 3 && look.trophies == (1 << DEN_TROPHIES) - 1);
    uint16_t x, z;
    drawn(78, 67, &x, &z);
    const Passage *gate = near_gate(x / 16, z / 16);
    assert(gate && room_index(gate->tx, gate->tz) == ROOM_DEN);
}

// Lejátszik egy játékot, és visszaadja, kik nyertek. smart: ez a hely ügyesen játszik.
static int play(int game, int humans, int smart)
{
    TavernView *t = &v->live.tavern;
    int tx = 0, tz = 0;
    for (int z = 0; z < 16 && !tx; z++)
        for (int x = 0; x < 24 && !tx; x++)
            if (world_prop(ROOM_LEFT(ROOM_TAVERN) + x, ROOM_NORTH(ROOM_TAVERN) + z) == PROP_TABLE)
            {
                tx = ROOM_LEFT(ROOM_TAVERN) + x;
                tz = ROOM_NORTH(ROOM_TAVERN) + z + 1;
            }
    for (int i = 0; i < 4; i++)
    {
        in[i].x = tx * 16 + 8;
        in[i].y = tz * 16 + 8;
        v->rewards[i].garas = 1000;
    }
    in[0].arg = TABLE_OPEN;
    in[0].arg2 = game | 1 << 4;
    press(0, TAVERN);
    assert(t->game == game && t->phase == ROUND_JOIN && t->humans == 1 && v->rewards[0].garas == 900);
    in[1].arg = TABLE_JOIN;
    in[1].arg2 = 2; // Más tétre nem ül be
    press(1, TAVERN);
    assert(t->humans == 1 && v->rewards[1].garas == 1000);
    for (int i = 1; i < humans; i++)
    {
        in[i].arg = TABLE_JOIN;
        in[i].arg2 = 10;
        press(i, TAVERN);
        assert(v->rewards[i].garas == 900);
    }
    if (humans < 4)
    {
        in[0].arg = TABLE_START;
        press(0, TAVERN);
    }
    else
        tick(1);
    assert(t->phase == ROUND_PLAY);
    for (int f = 0; f < 80 * 60 && t->phase == ROUND_PLAY; f++)
    {
        for (int i = 0; i < humans && f % 20 == 10; i++)
        {
            const TavernSeat *s = &t->seats[i];
            in[i].arg = TABLE_MOVE;
            in[i].arg2 = game == GAME_DICE ? s->value < 17 : i == smart ? DRINK_PERFECT : DRINK_GOOD;
            if (t->phase == ROUND_PLAY && (game != GAME_RACE || (i == smart && (s->state == GOOSE_PECK || s->extra > 60))))
                press(i, TAVERN);
        }
        tick(1);
    }
    assert(t->phase == ROUND_SHOW && t->winners < 16);
    int winners = t->winners, count = __builtin_popcount(winners);
    for (int i = 0; i < humans; i++)
        assert(v->rewards[i].garas == 900 + (winners >> i & 1 ? 400 / count : 0));
    tick(7 * 60);
    assert(!t->game);
    return winners;
}

static void test_tavern(void)
{
    // Minden kocsmában van játékasztal.
    int rooms = 0;
    for (int r = 0; r < ROOM_COUNT; r++)
    {
        bool found = false;
        for (int z = 0; z < 16; z++)
            for (int x = 0; x < 24; x++)
                found |= room_index(ROOM_LEFT(r) + x, ROOM_NORTH(r) + z) == r && tavern_table(ROOM_LEFT(r) + x, ROOM_NORTH(r) + z);
        assert(found == tavern_room(r));
        rooms += found;
    }
    assert(rooms == 7);
    team(4, CLASS_WARRIOR, ITEM_SWORD, 20, 832, 744);
    TavernView *t = &v->live.tavern;
    for (int game = GAME_DICE; game < GAMES; game++)
    {
        int smart = 0, others = 0;
        assert(*tavern_name(game));
        for (int n = 0; n < 24; n++)
        {
            int won = play(game, 1 + n % 4, 0);
            smart += won & 1;
            others += won >> 1 & 1;
        }
        assert(smart > 0 && smart < 24 + (game == GAME_DRINK));
        if (game != GAME_DICE)
            assert(smart > others); // Az ügyesség számít
        printf("%s: az ügyes %d, a szomszédja %d a 24-ből\n", tavern_name(game), smart, others);
    }
    // Aki kisétál, helyette törzsvendég játszik. Ha mind elmennek, vége.
    in[0].arg = TABLE_OPEN;
    in[0].arg2 = GAME_DICE;
    press(0, TAVERN);
    in[1].arg = TABLE_JOIN;
    in[1].arg2 = 2;
    press(1, TAVERN);
    assert(t->humans == 3);
    in[0].x = 832;
    in[0].y = 744;
    tick(1);
    assert(t->humans == 2);
    in[1].arg = TABLE_START; // Most már ő indíthat
    press(1, TAVERN);
    assert(t->phase == ROUND_PLAY);
    in[1].arg = TABLE_LEAVE;
    press(1, TAVERN);
    tick(1);
    assert(!t->game);
}

int main(void)
{
    world_init();
    nodes_init();
    journal_init();
    test_powers();
    test_tricks();
    test_grades();
    test_maps();
    test_lug();
    test_stack();
    test_mixed();
    test_tame();
    test_pals();
    test_events();
    test_den();
    test_tavern();
    puts("Az élő világ próbája sikerült.");
}
