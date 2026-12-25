// Az egymásra ható rendszerek: elemek, rajtaütés, napszak, elitek jellemvonásai, bosszú.

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lore.h"
#include "net_party.h"
#include "craft.h"
#include "packs.h"
#include "regions.h"
#include "vows.h"
#include "world.h"

static NetParty party;
static HostPacket *const v = &party.view;
static PlayerPacket in[NET_MAX_PLAYERS];

static void tick(int frames)
{
    while (frames-- > 0)
    {
        for (int i = 0; i < 32; i++)
            party.camps.rare_rest[i] = 60000;
        v->live.tame.slot = v->live.tame.tired = 0;
        party_tick(&party, in);
    }
}

static void begin(int cls, int weapon, int level)
{
    memset(in, 0, sizeof(in));
    party_init(&party, 5);
    party.happen.wait = 60000;
    party_welcome(&party, 0, &(Carry){ .level = level, .potions = 5, .garas = 30 });
    in[0] = (PlayerPacket){ .id = 1, .class_id = cls, .zone = 2, .weapon = weapon };
}

// Egy magányos lakójú, száraz tábor.
static int lonely(int from)
{
    for (int c = from; c < camp_count(); c++)
    {
        const Camp *a = camp_at(c);
        bool dry = a->count == 1 && !a->chief && !mob_peaceful(a->kind) && !giant_kind(a->kind) && a->level >= 9
                   && mob_notice(a->kind) >= 60 && a->level < 20;
        int m = mood(a->x, a->z);
        dry &= m == MOOD_CLEAR || m == MOOD_NIGHT;
        for (int x = -6; x <= 6 && dry; x++)
            for (int z = -6; z <= 6 && dry; z++)
                dry = world_ground(a->x + x, a->z + z) != GROUND_WATER && world_ground(a->x + x, a->z + z) != GROUND_PATH;
        if (dry)
            return c;
    }
    assert(!"nincs ilyen tábor");
    return 0;
}

static int meet(int camp, int dx)
{
    in[0].x = camp_at(camp)->x * 16 + dx;
    in[0].y = camp_at(camp)->z * 16;
    for (int f = 0; f < 200 && camp_slot(&party, camp, 0) < 0; f++)
        tick(1);
    int m = camp_slot(&party, camp, 0);
    assert(m >= 0);
    return m;
}

static void calm_down(int m)
{
    party.minds[m].state = MOB_PATROL;
    party.minds[m].wait = 60000;
    party.minds[m].goal_x = v->mobs[m].x;
    party.minds[m].goal_y = v->mobs[m].y;
}

static void sturdy(int m)
{
    party.enemy[m].stats.value[STAT_HP] = party.enemy[m].hp = 60000;
    v->mobs[m].hp = v->mobs[m].max_hp = 60000;
    fighter_add_status(&party.enemy[m], STATUS_STUN, 0, 30000);
}

static void test_pairs(void)
{
    // Minden elempár mást tesz, és a sorrend nem számít.
    uint32_t seen = 0;
    for (int a = EL_FIRE; a < ELEMENTS; a++)
    {
        assert(!element_pair(a, a) && !element_pair(a, EL_NONE));
        for (int b = EL_FIRE; b < ELEMENTS; b++)
            if (a != b)
            {
                assert(element_pair(a, b) && element_pair(a, b) == element_pair(b, a));
                assert(*reaction_name(element_pair(a, b)) && *reaction_text(element_pair(a, b)));
                seen |= 1u << element_pair(a, b);
            }
    }
    assert(__builtin_popcount(seen) == REACTIONS - 1);
    // Minden kaszt egymaga is tud reagáltatni: legalább két eleme van.
    for (int c = CLASS_WARRIOR; c <= CLASS_WARDEN; c++)
    {
        int kinds = 0;
        for (int id = 1; id < 60; id++)
        {
            const SkillDef *s = content_skill(id);
            if (s && s->class_id == c && skill_element(id))
            {
                assert(s->damage_pct); // Csak ami üt, az hagy nyomot
                kinds |= 1 << skill_element(id);
            }
        }
        assert(__builtin_popcount(kinds) >= 2);
    }
}

static void test_reactions(void)
{
    begin(CLASS_MAGE, ITEM_STAFF, 15);
    int m = meet(lonely(0), 40);
    sturdy(m);
    party.elements.pause[0] = 0;
    element_hit(&party, 0, m, EL_FIRE);
    tick(8);
    assert(element_on(v, m) == EL_FIRE);
    int hp = party.enemy[m].hp, events = v->rewards[0].events;
    element_hit(&party, 0, m, EL_FIRE); // Ugyanaz az elem csak megújítja
    assert(party.enemy[m].hp == hp);
    element_hit(&party, 0, m, EL_ICE);
    assert(party.enemy[m].hp < hp && v->rewards[0].event == EVENT_REACT + REACT_STEAM && v->rewards[0].events != events);
    tick(8);
    assert(element_on(v, m) == EL_NONE);
    // Pihenő alatt nem reagál, de a nyom megmarad.
    hp = party.enemy[m].hp;
    element_hit(&party, 0, m, EL_FIRE);
    element_hit(&party, 0, m, EL_ICE);
    assert(party.enemy[m].hp == hp && party.elements.kind[m] == EL_FIRE);
    tick(REACT_REST);
    element_hit(&party, 0, m, EL_VENOM);
    assert(party.enemy[m].hp < hp);
    // Esőben vizes, és a villám ráz.
    tick(REACT_REST);
    v->live.air = 1 | AIR_FOUL;
    tick(8);
    assert(element_on(v, m) == EL_WATER);
    element_hit(&party, 0, m, EL_STORM);
    assert(v->rewards[0].event == EVENT_REACT + REACT_SHOCK);
    tick(AURA_FRAMES);
    v->live.air = 1;
    tick(8);
    assert(element_on(v, m) == EL_NONE);
}

static void test_ambush(void)
{
    begin(CLASS_WARRIOR, ITEM_SWORD, 15);
    int camp = lonely(0), m = meet(camp, 300), range = mob_notice(v->mobs[m].kind);
    calm_down(m);
    in[0].x = v->mobs[m].x + 40;
    in[0].y = v->mobs[m].y;
    v->players[0] = in[0];
    v->live.air = 1;
    assert(air_notice(&party, m, 0, range) == range);
    v->live.air = 3;
    int night = air_notice(&party, m, 0, range);
    v->live.air = 3 | AIR_FOUL;
    int storm = air_notice(&party, m, 0, range);
    party.minds[m].goal_x = v->mobs[m].x - 50; // Háttal áll
    int behind = air_notice(&party, m, 0, range);
    assert(night < range && storm < night && behind < storm && behind >= 22);
    assert(air_ambush(&party, 0, m));
    party.minds[m].state = MOB_HUNT;
    assert(!air_ambush(&party, 0, m));
}

static void test_traits(void)
{
    begin(CLASS_WARRIOR, ITEM_SWORD, 15);
    int m = meet(lonely(0), 40), kinds = 0;
    ArenaMob *a = &v->mobs[m];
    a->level = 5 | MOB_ELITE;
    assert(!trait_of(a));
    a->level = 12;
    assert(!trait_of(a));
    for (int level = TRAIT_LEVEL; level < 50; level++)
    {
        a->level = level | MOB_ELITE;
        assert(trait_of(a) && *trait_name(trait_of(a)) && *trait_hint(trait_of(a)));
        kinds |= 1 << trait_of(a);
        if (trait_of(a) == TRAIT_SHELL)
        {
            party.traits.open[m] = 0;
            assert(trait_guard(&party, 0, m, true, false) < 50);
            trait_crack(&party, 0, m);
            assert(trait_guard(&party, 0, m, true, false) == 100);
        }
        if (trait_of(a) == TRAIT_THORNS)
        {
            in[0].x = v->players[0].x = a->x + 10;
            in[0].y = v->players[0].y = a->y;
            int hp = party.heroes[0].hp;
            trait_guard(&party, 0, m, true, false);
            assert(party.heroes[0].hp == hp);
            trait_guard(&party, 0, m, false, false);
            assert(party.heroes[0].hp < hp);
            party.heroes[0].hp = 1;
            trait_guard(&party, 0, m, false, false);
            assert(party.heroes[0].hp == 1); // A tüske nem öl
            party.heroes[0].hp = hp;
        }
    }
    assert(__builtin_popcount(kinds) == TRAITS - 1);
}

static void test_grudge(void)
{
    begin(CLASS_WARRIOR, ITEM_SWORD, 15);
    int camp = lonely(0), m = meet(camp, 30), level = mob_level(&v->mobs[m]);
    camps_alert(&party, m, 0);
    party.heroes[0].hp = 1;
    for (int f = 0; f < 2000 && fighter_alive(&party.heroes[0]); f++)
    {
        party.heroes[0].hp = party.heroes[0].hp > 1 ? 1 : party.heroes[0].hp;
        tick(1);
    }
    assert(!fighter_alive(&party.heroes[0]));
    assert(v->live.grudges[0].camp == camp + 1 && v->live.grudges[0].wins == 1 && v->rewards[0].event == EVENT_GRUDGE);
    // Messze ébredek, a tábor elalszik. Mire visszaérek, erősebb, és neve van.
    in[0].x += 200 * 16;
    tick(400);
    assert(camp_slot(&party, camp, 0) < 0);
    m = meet(camp, 200);
    assert(mob_level(&v->mobs[m]) == level + 1 && mob_elite(&v->mobs[m]) && grudge_on(v, m) && *grudge_name(grudge_on(v, m)));
    // Ez a szörny lehet Burkos is, de a bosszúja a táborában számít.
    assert(party.vengeful[m] == 1);
    int garas = v->rewards[0].garas;
    party.enemy[m].hp = 0;
    tick(1);
    assert(!v->live.grudges[0].camp && v->rewards[0].garas > garas);
}

// Akit rögtön leütnek, mielőtt megerősödne, azért nem jár jutalom. A vezér sem lesz kétszer elit.
static void test_grudge_edges(void)
{
    begin(CLASS_WARRIOR, ITEM_SWORD, 15);
    int camp = lonely(0), m = meet(camp, 30);
    grudge_fell(&party, 0, m);
    assert(v->live.grudges[0].camp && !party.vengeful[m]);
    int events = v->rewards[0].events;
    grudge_killed(&party, m);
    assert(!v->live.grudges[0].camp && v->rewards[0].events == events);
    for (int c = 0; c < camp_count(); c++)
    {
        int x, y;
        bool elite;
        camp_member(c, 0, &x, &y, &elite);
        if (!elite || camp_at(c)->level < 10 || camp_at(c)->level > 16 || mob_peaceful(camp_at(c)->kind))
            continue;
        begin(CLASS_WARRIOR, ITEM_SWORD, 15);
        m = meet(c, 200);
        int hp = v->mobs[m].max_hp;
        grudge_fell(&party, 0, m);
        in[0].x += 200 * 16;
        tick(400);
        m = meet(c, 200);
        assert(party.vengeful[m] == 1 && mob_elite(&v->mobs[m]) && v->mobs[m].max_hp < hp * 3 / 2);
        return;
    }
    assert(!"nincs elit vezér");
}

// Egy csapás kombó, reakció és bosszú is lehet: mindnek ki kell mennie, a kombónak elsőként.
static void test_events(void)
{
    static const int all[] = { EVENT_REACT + REACT_LAVA, EVENT_ROUT, EVENT_REVENGE };
    begin(CLASS_WARRIOR, ITEM_SWORD, 15);
    tick(EVENT_GAP + 1);
    for (int first = 0; first < 2; first++) // Akkor is, ha a reakció jött előbb
    {
        if (first)
            party_event(&party, 0, all[0]);
        party_event(&party, 0, EVENT_COMBO);
        for (int k = first; k < 3; k++)
            party_event(&party, 0, all[k]);
        assert(v->rewards[0].event == EVENT_COMBO);
        for (int k = 0; k < 3; k++)
        {
            tick(EVENT_GAP);
            assert(v->rewards[0].event == all[k]);
        }
        tick(EVENT_GAP);
    }
    party_event(&party, 0, all[0]);
    party_event(&party, 0, EVENT_DODGE);
    assert(v->rewards[0].event == EVENT_DODGE && party.lines[0].count == 1);
}

// Az elit vezér halálára a falkája futni kezd, és a robbanás a szörnyeket is éri.
static void test_rout(void)
{
    for (int c = 0; c < camp_count(); c++)
    {
        const Camp *a = camp_at(c);
        int x, y;
        bool elite;
        camp_member(c, 0, &x, &y, &elite);
        if (!elite || a->count < 3 || a->level < 10 || a->level > 16 || mob_peaceful(a->kind) || indoor(a->z))
            continue;
        begin(CLASS_WARRIOR, ITEM_SWORD, 30);
        int m = meet(c, 60), other = -1;
        camps_alert(&party, m, 0);
        for (int k = 0; k < CAMP_SLOTS; k++)
            if (k != m && party.camps.camp[k] == c && party.minds[k].state == MOB_HUNT)
                other = k;
        if (other < 0)
            continue;
        party.hitter[m] = 0;
        party.enemy[m].hp = 0;
        tick(1);
        assert(party.traits.fear[other] && v->rewards[0].event == EVENT_ROUT);
        ArenaMob *o = &v->mobs[other];
        int before = (o->x - in[0].x) * (o->x - in[0].x) + (o->y - in[0].y) * (o->y - in[0].y);
        int life = party.enemy[other].hp;
        tick(60);
        int after = (o->x - in[0].x) * (o->x - in[0].x) + (o->y - in[0].y) * (o->y - in[0].y);
        assert(after > before);
        while (party.traits.fear[other])
        {
            assert(party.minds[other].state == MOB_HUNT && party.enemy[other].hp <= life); // Nem ment haza gyógyulni
            tick(1);
        }
        int hp = party.enemy[other].hp;
        zone_add(&party, ZONE_FUSE, o->x, o->y, 60, 20, 0);
        for (int f = 0; f < 60 && party.enemy[other].hp == hp; f++)
            tick(1);
        assert(party.enemy[other].hp < hp);
        return;
    }
    assert(!"nincs elit vezetésű falka");
}

static void test_lore(void)
{
    int sum = 0;
    assert(!lore_note(REACT_NONE) && !lore_note(REACTIONS));
    for (int r = REACT_NONE + 1; r < REACTIONS; r++)
    {
        assert(!lore_known(r));
        sum += lore_note(r);
        assert(lore_known(r) && !lore_note(r)); // Csak egyszer fizet
    }
    assert(lore_count() == REACTIONS - 1 && sum == (REACTIONS - 1) * LORE_GARAS + LORE_ALL);
    assert(lore_clean(~0u) == lore_mine);
}

static void act(int action, int arg)
{
    in[0].attack++;
    in[0].action = action;
    in[0].arg = arg;
    tick(1);
}

// Valódi ölések jutalma ezzel a fogadalommal, mindig ugyanazokkal a magokkal.
static void worth(int vow, int air, int *xp, int *garas)
{
    *xp = *garas = 0;
    for (int seed = 0; seed < 60; seed++)
    {
        begin(CLASS_WARRIOR, ITEM_SWORD, 12);
        in[0].vow = vow;
        int m = meet(lonely(0), 40);
        rng_init(&party.rng, seed);
        v->rewards[0].progress.xp = 0;
        v->rewards[0].garas = 0;
        v->live.air = air;
        party.enemy[m].hp = 0;
        tick(1);
        assert(v->rewards[0].progress.level == 12 && v->rewards[0].progress.xp);
        *xp += v->rewards[0].progress.xp;
        *garas += v->rewards[0].garas;
    }
}

static bool about(int value, int base, int pct) { return abs(value * 100 - base * (100 + pct)) <= base * 6; }

static void test_vows(void)
{
    begin(CLASS_WARRIOR, ITEM_SWORD, 12);
    tick(1);
    Fighter *hero = &party.heroes[0];
    NetReward *r = &v->rewards[0];
    int full = hero->stats.value[STAT_HP], potions = r->potions;
    // Száraz torok: se ital, se gyógyító holmi, és az ital is megmarad.
    in[0].vow = VOW_DRY;
    hero->hp = full / 4;
    act(DRINK, 0);
    assert(hero->hp == full / 4 && r->potions == potions && !r->potion_wait);
    int food = 0;
    for (int g = 1; g < 100 && !food; g++)
        food = craft_good(g) && craft_good(g)->kind == GOOD_HEAL ? g : 0;
    assert(food);
    act(USE, food);
    assert(hero->hp == full / 4 && !r->potion_wait);
    in[0].vow = VOW_NONE;
    act(DRINK, 0);
    assert(hero->hp > full / 4 && r->potions == potions - 1);
    // Papírbőr: azonnal lecsökken, és a feloldozás nem gyógyít.
    hero->hp = full;
    in[0].vow = VOW_PAPER;
    tick(1);
    int thin = hero->stats.value[STAT_HP];
    assert(thin == full * VOW_PAPER_HP / 100 && hero->hp <= thin);
    in[0].vow = VOW_NONE;
    tick(1);
    assert(hero->stats.value[STAT_HP] == full && hero->hp <= thin + 1);
    // Ismeretlen fogadalom nem ér semmit.
    in[0].vow = VOWS;
    tick(1);
    assert(vow_of(&party, 0) == VOW_NONE && !vow_pct(&party, 0, in[0].y) && vow_clean(200) == VOW_NONE);
    int day, dark, coins, night_coins, xp, garas;
    worth(VOW_NONE, 1, &day, &coins);
    worth(VOW_NONE, 3, &dark, &night_coins);
    worth(VOW_DRY, 1, &xp, &garas);
    assert(about(xp, day, VOW_DRY_PCT) && about(garas, coins, VOW_DRY_PCT) && garas > coins);
    worth(VOW_PAPER, 1, &xp, &garas);
    assert(about(xp, day, VOW_PAPER_PCT) && about(garas, coins, VOW_PAPER_PCT));
    worth(VOW_NIGHT, 1, &xp, &garas);
    assert(about(xp, day, -VOW_DAY_PCT) && about(garas, coins, -VOW_DAY_PCT));
    worth(VOW_NIGHT, 3, &xp, &garas);
    assert(xp > dark && garas > night_coins && xp - dark <= day * (VOW_NIGHT_PCT + 3) / 100);
    // Szintenként egy eskü, de letenni mindig lehet.
    vow_level = 12;
    assert(!vow_free(VOW_DRY, 12) && vow_free(VOW_NONE, 12) && vow_free(VOW_DRY, 13) && vow_free(VOW_DRY, LEVEL_MAX));
    vow_level = 0;
    assert(vow_free(VOW_DRY, 1));
}

int main(void)
{
    world_init();
    test_pairs();
    test_reactions();
    test_ambush();
    test_traits();
    test_grudge();
    test_grudge_edges();
    test_events();
    test_rout();
    test_lore();
    test_vows();
    puts("Mélység: rendben");
    return 0;
}
