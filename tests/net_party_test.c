#include "trades.h"
#include "land.h"
#include "journal.h"
#include "nodes.h"
#include "net_party.h"
#include "knacks.h"
#include "parts.h"
#include "elements.h"
#include "prizes.h"
#include "drop_table.h"
#include "orders.h"
#include "prizes.h"
#include "duties.h"
#include "packs.h"
#include "sets.h"
#include "pets.h"
#include "search.h"
#include "shops.h"
#include "feats.h"
#include "wire.h"
#include <string.h>
#include <stddef.h>
#include <stdlib.h>
#include "world.h"
#include "regions.h"
#include <assert.h>
#include <stdio.h>

static NetParty party;
static HostPacket *const v = &party.view;
static PlayerPacket in[NET_MAX_PLAYERS];

// A tesztek 10. szintű koboldokkal futnak.
static void welcome(int i)
{
    party_welcome(&party, i, &(Carry){.level=10, .potions=5, .garas=30});
}

static void begin(int seed)
{
    party_init(&party, seed);
    party.happen.wait = 60000; // Az eseményeket a live_test nézi
    for (int i = 0; i < NET_MAX_PLAYERS; i++) welcome(i);
}

static bool rares; // A ritkák véletlenül jönnek, azokat a test_rare nézi

static void tick(int frames)
{
    while (frames-- > 0)
    {
        for (int i = 0; i < 32 && !rares; i++) party.camps.rare_rest[i] = 60000;
        if (!rares) v->live.tame.slot = v->live.tame.tired = 0; // A ritka színűt a live_test nézi
        party_tick(&party, in);
    }
}

static void press(int i, int action)
{
    in[i].action = action;
    ++in[i].attack;
    tick(1);
}

static void join(int i, int cls, int weapon, int x, int y)
{
    welcome(i);
    in[i] = (PlayerPacket){.id=i+1, .class_id=cls, .zone=2, .weapon=weapon, .x=x, .y=y};
}

static int64_t far(int x, int y, int a, int b)
{
    return (int64_t)(x-a)*(x-a) + (int64_t)(y-b)*(y-b);
}

// Egy tábor, ahol ennyien laknak ebből a fajból.
// Ugyanaz a sorsolás, amivel a camps.c vén vezért ad egy tábornak.
static bool elder(int camp)
{
    uint32_t v = camp * 613 + 77;
    v = (v ^ (v >> 15)) * 0x2c1b3c6du;
    v = (v ^ (v >> 12)) * 0x297a2d39u;
    return camp_at(camp)->level >= 4 && (v ^ (v >> 15)) % 8 == 0;
}

static int pack_of(int kind, int count)
{
    for (int c = 0; c < camp_count(); c++)
        if (camp_at(c)->kind == kind && camp_at(c)->count >= count && !camp_at(c)->chief && !indoor(camp_at(c)->z)
            && !elder(c)) return c;
    assert(!"Nincs ilyen tábor");
    return -1;
}

// A rajz (content/) egy mezője a világban, 1/16 mezőben.
static void drawn(int x, int z, uint16_t *to_x, uint16_t *to_y)
{
    land_from_plan(x, z, &x, &z);
    *to_x = x * 16;
    *to_y = z * 16;
}

// Egy tábor, aminek a közelében egy másik is van.
static int pair_of(int kind)
{
    for (int c = 0; c < camp_count(); c++)
        for (int o = 0; camp_at(c)->kind == kind && o < camp_count(); o++)
        {
            int64_t d = far(camp_at(c)->x, camp_at(c)->z, camp_at(o)->x, camp_at(o)->z);
            if (d > 10*10 && d < 14*14) return c;
        }
    assert(!"Nincs ilyen pár");
    return -1;
}

// A táborhoz lép, és visszaadja, hol áll az első élő lakója.
static int visit(int camp, int dx)
{
    in[0].x = camp_at(camp)->x*16 + dx;
    in[0].y = camp_at(camp)->z*16;
    tick(8);
    for (int t = 0; t < 120; t++, tick(1)) // A frissen meghaltak helye később szabadul fel
        for (int k = 0; k < PACK_MAX; k++)
            if (camp_slot(&party, camp, k) >= 0) return camp_slot(&party, camp, k);
    assert(!"Nem ébredt fel a tábor");
    return -1;
}

// A várakozó anyagokat a sorban kivárja, és összeszámolja.
static int collect(int i, int kind)
{
    static uint8_t seen[3];
    const CraftSeat *seat = &v->craft.seats[i];
    int n = 0;
    for (int f = 0; f < 200; f++)
    {
        tick(1);
        while (seen[i] != seat->hauls)
        {
            const Haul *h = &seat->haul[seen[i]++ % HAULS];
            if (h->kind == kind) n += h->n ? h->n : -1;
        }
    }
    return n;
}

static void use_good(int i, int good)
{
    v->rewards[i].potion_wait = 0;
    in[i].arg = good;
    press(i, USE);
}

static void test_crafts(void)
{
    // Minden lelőhely elérhető helyen van, és minden vidéken minden terem.
    int per[GATHER_GROUPS + 1][TIERS] = {{0}}, chests = 0;
    for (int k = 0; k < node_count(); k++)
    {
        const Node *n = node_at(k);
        bool chest = n->group == GROUP_CHEST;
        chests += chest;
        if (!chest)
            per[n->group][n->tier]++;
        assert(world_prop(n->x, n->z) == (chest ? PROP_CHEST : PROP_NONE) && !indoor(n->z));
        assert(node_near(n->x*16+8, n->z*16+8) == k);
    }
    // Ha betelt a lista, akkor lemaradt láda.
    assert(chests >= 60);
    for (int g = 0; g < GATHER_GROUPS; g++)
        for (int t = 0; t < TIERS; t++)
            assert(per[g][t] >= 5);
    for (int k = 0; k < station_count; k++)
    {
        int32_t x = stations[k].x*FX_ONE + FX_ONE/2, z = stations[k].z*FX_ONE + FX_ONE/2, px = x, pz = z;
        world_push_out(&px, &pz, FX(0.3));
        assert(px == x && pz == z && !near_gate(stations[k].x, stations[k].z));
        assert(world_ground(stations[k].x, stations[k].z) != GROUND_LAVA);
        // Műhelynél senki ne zavarja a munkát.
        for (int c = 0; c < camp_count(); c++)
            assert(far(stations[k].x, stations[k].z, camp_at(c)->x, camp_at(c)->z) >= 10*10);
    }

    memset(in, 0, sizeof(in));
    begin(21);
    int ore = 0, box = 0; // Zöldhoni érc és egy láda
    while (node_at(ore)->group || node_at(ore)->tier)
        ore++;
    while (node_at(box)->group != GROUP_CHEST)
        box++;
    const Node *n = node_at(ore);
    for (int i = 0; i < 3; i++)
        join(i, CLASS_WARRIOR + i, i == 1 ? ITEM_BOW : i == 2 ? ITEM_STAFF : ITEM_SWORD, n->x*16+8, n->z*16+8);
    in[0].craft = PROF_SMITH;
    tick(2);
    for (int m = 0; m < BOSS; m++) party_remove_mob(&party, m);
    // Aki előbb ér oda, az viszi. A mester duplát kap.
    in[0].arg = in[1].arg = ore & 255;
    in[0].arg2 = in[1].arg2 = 1 | ore >> 8 << 2;
    in[0].action = in[1].action = GATHER;
    ++in[0].attack; ++in[1].attack;
    tick(1);
    assert(craft_node_taken(&v->craft, ore));
    assert(collect(0, MAT_COPPER) == 4);
    assert(collect(1, MAT_COPPER) == -1);
    assert(party.craft.node_rest[0] > NODE_REST - 10);
    party.craft.node_rest[0] = 1;
    tick(60);
    assert(!craft_node_taken(&v->craft, ore));
    // Távolról nem lehet.
    in[0].arg = (ore + 1) & 255;
    in[0].arg2 = 1 | (ore + 1) >> 8 << 2;
    press(0, GATHER);
    assert(!craft_node_taken(&v->craft, ore + 1));

    // A láda azé, aki kinyitja: garas, egy tárgy, és utána üres.
    n = node_at(box);
    int purse = v->rewards[0].garas, had = v->rewards[0].drops;
    in[0].x = n->x*16+8; in[0].y = n->z*16+8;
    tick(2);
    for (int round = 0; round < 2; round++)
    {
        in[0].arg = box & 255; in[0].arg2 = box >> 8 << 2;
        press(0, GATHER);
        tick(30);
        assert(craft_node_taken(&v->craft, box) && v->rewards[0].garas >= purse + 60);
        assert(v->rewards[0].drops == (uint8_t)(had + 1) && item_valid(&v->rewards[0].last_drop));
    }

    // Erősítők: hatnak, lejárnak, az étel a társnak is jár.
    for (int i = 0; i < 3; i++) drawn(70, 47, &in[i].x, &in[i].y);
    for (int i = 0; i < 3; i++) party.heroes[i].hp = party.heroes[i].stats.value[STAT_HP]; // A ládánál megüthették
    tick(2);
    int hp = v->rewards[1].max_hp, attack = party.heroes[0].stats.value[STAT_ATTACK];
    use_good(0, G_STEW);
    tick(1);
    assert(v->rewards[1].max_hp == hp + hp / 10 && v->craft.seats[2].meal == G_STEW);
    use_good(0, G_RAGE);
    assert(party.heroes[0].stats.value[STAT_ATTACK] == attack + attack * 12 / 100);
    assert(party.craft.brew[0] > 179 * 60);
    party.craft.brew[0] = 2;
    tick(2);
    assert(party.heroes[0].stats.value[STAT_ATTACK] == attack && !v->craft.seats[0].brew);
    party.heroes[0].hp = 10;
    use_good(0, G_HEAL1);
    assert(party.heroes[0].hp > 10 + v->rewards[0].max_hp / 2);
    // Adalékkal: másfélszer annyi ideig, erősebben, mellékhatással. Hamis adalék nem hat.
    in[0].arg2 = SPICE_LORD;
    use_good(0, G_RAGE);
    assert(party.heroes[0].stats.value[STAT_ATTACK] == attack + attack * 15 / 100 && party.craft.brew[0] > 269 * 60);
    in[0].arg2 = 99;
    use_good(0, G_RAGE);
    assert(party.heroes[0].stats.value[STAT_ATTACK] == attack + attack * 12 / 100 && party.craft.brew[0] < 181 * 60);
    party.craft.brew[0] = 2;
    in[0].arg2 = SPICE_RAINBOW;
    use_good(0, G_HEAL1);
    assert(v->craft.seats[0].trip == G_RAINBOW && party.craft.trip[0] > 59 * 60 && party.craft.trip[0] <= 3600);
    party.craft.trip[0] = 2;
    tick(2);
    assert(!v->craft.seats[0].trip);
    in[0].arg2 = 0;
    use_good(0, G_HEAL1);
    int wait = v->rewards[0].potion_wait;
    in[0].arg = G_HEAL2;
    press(0, USE); // Még várni kell
    assert(wait > 500 && v->rewards[0].potion_wait == wait - 1);

    // Bomba, csapda, ágyú
    drawn(40, 42, &in[0].x, &in[0].y);
    tick(2);
    for (int m = 0; m < BOSS; m++) party_remove_mob(&party, m);
    party_add_mob(&party, 0, MOB_WOLF, 10, in[0].x + 60, in[0].y);
    int full = party.enemy[0].hp;
    use_good(0, G_KEGBOMB);
    assert(v->rewards[0].cast == CAST_GOOD + G_KEGBOMB);
    tick(40);
    assert(party.enemy[0].hp < full);
    party_add_mob(&party, 0, MOB_WOLF, 10, in[0].x + 60, in[0].y);
    use_good(0, G_FLASHBANG);
    tick(30);
    assert(party.enemy[0].statuses[STATUS_STUN].frames_left);
    party_add_mob(&party, 0, MOB_WOLF, 10, in[0].x + 90, in[0].y);
    use_good(0, G_TURRET);
    bool shot = false; // A legközelebbire lő, az egy odaérő tábor lakója is lehet
    for (int f = 0; f < 160; f++)
    {
        tick(1);
        for (int m = 0; m < BOSS; m++)
            shot |= party.enemy[m].hp && party.enemy[m].hp < v->mobs[m].max_hp;
    }
    assert(shot);
    for (int m = 0; m < BOSS; m++) party_remove_mob(&party, m); // Ne más lépjen bele előbb
    use_good(0, G_TRAP);
    assert(v->craft.seats[0].gadget == G_TRAP);
    party_add_mob(&party, 0, MOB_WOLF, 10, in[0].x + 5, in[0].y);
    tick(2);
    assert(party.enemy[0].statuses[STATUS_STUN].frames_left && !v->craft.seats[0].gadget);
    party_remove_mob(&party, 0);

    // Tetem: aki előbb ér oda, azé. A saját mesterség anyagából több jár, és az sosem hiányzik.
    memset(v->corpses, 0, sizeof(v->corpses));
    in[1].craft = PROF_TAILOR;
    tick(2);
    collect(1, MAT_FEATHER);
    collect(0, MAT_FEATHER);
    int feathers = 0;
    for (int k = 0; k < 6; k++)
    {
        party_add_mob(&party, 0, MOB_GOOSE, 10, in[1].x + 10, in[1].y);
        corpse_add(&party, 0);
        party_remove_mob(&party, 0);
        int c = corpse_near(v->corpses, in[1].x, in[1].y), serial = v->corpses[c].serial;
        assert(c >= 0 && v->corpses[c].kind == MOB_GOOSE);
        in[1].arg = c;
        in[1].arg2 = 3 | serial << 2;
        press(1, SKIN);
        assert(!v->corpses[c].kind);
        feathers += collect(1, MAT_FEATHER);
        in[0].arg = c;
        in[0].arg2 = 3 | serial << 2;
        press(0, SKIN); // Ő már lekésett róla
        assert(collect(0, MAT_FEATHER) == 0);
    }
    assert(feathers == 18);
    corpse_tick(&party);
    party_add_mob(&party, 0, MOB_GOOSE, 10, in[1].x + 10, in[1].y);
    corpse_add(&party, 0);
    party_remove_mob(&party, 0);
    tick(CORPSE_STAY + 1);
    assert(corpse_near(v->corpses, in[1].x, in[1].y) < 0);
    // Limlom ára
    v->rewards[0].garas = 30;
    in[0].arg = 300 & 255;
    in[0].arg2 = 300 >> 8;
    press(0, SELL);
    assert(v->rewards[0].garas == 330);

    // A mester küldetése: XP, garas, és a sor végén a mesterség jutalma.
    uint32_t xp = v->rewards[0].progress.xp;
    int level = v->rewards[0].progress.level;
    in[0].arg = PROF_SMITH;
    in[0].arg2 = 0;
    press(0, DUTY);
    assert(v->rewards[0].garas == 330 + duty_garas(0));
    assert(v->rewards[0].progress.xp > xp || v->rewards[0].progress.level > level);
    in[0].arg2 = DUTY_STEPS - 1;
    press(0, DUTY);
    tick(30);
    assert(v->rewards[0].last_drop.base_id == ITEM_IRON_RING);
    // A kaszt történetének vége: a saját kaszt legendás tárgya. Más kaszté semmit sem ad.
    int coins = v->rewards[0].garas, cls = v->rewards[0].progress.class_id;
    const Quest *last = quest_def(QUEST_CLASSES + cls * CLASS_STEPS - 1);
    in[0].arg = last->id & 255;
    in[0].arg2 = last->id >> 8;
    press(0, QUEST);
    tick(30);
    assert(v->rewards[0].garas == coins + prize_garas(last));
    assert(v->rewards[0].last_drop.base_id == ITEM_CALL_WARRIOR + cls - 1);
    assert(v->rewards[0].last_drop.rarity == RARITY_LEGENDARY && item_valid(&v->rewards[0].last_drop));
    // Napi küldetés: garas a hírnév foka szerint, tárgy nélkül. Kész vidék: garas és tárgy.
    uint16_t gifts = v->rewards[0].drops;
    coins = v->rewards[0].garas;
    in[0].arg = 1;
    in[0].arg2 = PRIZE_DAILY | 2 << 1;
    press(0, QUEST);
    tick(30);
    assert(v->rewards[0].garas == coins + prize_daily_garas(2) && v->rewards[0].drops == gifts);
    coins = v->rewards[0].garas;
    in[0].arg = REGIO_ASHTRAY;
    in[0].arg2 = PRIZE_LAND;
    press(0, QUEST);
    tick(30);
    assert(v->rewards[0].garas == coins + prize_land_garas(REGIO_ASHTRAY) && v->rewards[0].drops == (uint16_t)(gifts + 1));
    coins = v->rewards[0].garas;
    in[0].arg = REGIO_HALLS;
    press(0, QUEST);
    assert(v->rewards[0].garas == coins);
    // A városi megrendelés bére.
    coins = v->rewards[0].garas;
    in[0].arg = 10;
    press(0, ORDER);
    assert(v->rewards[0].garas == coins + order_garas(100));
    v->rewards[0].progress.level = level;
    in[0].arg = PROF_SMITH;
    int before = v->rewards[0].garas;
    in[0].arg2 = DUTY_STEPS;
    press(0, DUTY);
    assert(v->rewards[0].garas == before);
    // A legyőzött szörny híre: a nevesített a saját nevén jön, a küldetés a fajára fordítja.
    int kills = v->craft.seats[0].hauls;
    party_add_mob(&party, 0, MOB_OLD_WOLF, 10, in[0].x + 10, in[0].y);
    party.enemy[0].hp = 0;
    tick(1);
    party_remove_mob(&party, 0);
    assert(collect(0, HAUL_KILL) == MOB_OLD_WOLF && mob_base(MOB_OLD_WOLF) == MOB_WOLF && v->craft.seats[0].hauls != kills);

    // Ajándék és fizetés
    in[0].arg = MAT_IRON;
    in[0].arg2 = 2 | 7 << 2;
    press(0, GIFT);
    assert(collect(2, MAT_IRON) == 7);
    Rng rng;
    rng_init(&rng, 3);
    Item gift, weapon = in[0].hand;
    item_make(&rng, ITEM_RING, RARITY_RARE, 12, &gift);
    assert(craft_enchant(&gift, G_GEM_RED) && !craft_enchant(&gift, G_RUNE_BARK));
    int drops = v->rewards[1].drops;
    in[0].hand = gift;
    in[0].arg2 = 1;
    press(0, GIVE);
    tick(30);
    in[0].hand = weapon;
    assert(v->rewards[1].drops == drops + 1 && !memcmp(&v->rewards[1].last_drop, &gift, sizeof(Item)));
    v->rewards[0].garas = 300;
    in[0].arg = 280 & 255;
    in[0].arg2 = 280 >> 8;
    press(0, PAY);
    assert(v->rewards[0].garas == 20);

    // A negyedik csomagrész is átér, és a sorrendben minden rész szerepel.
    static HostPacket other;
    int seen = 0;
    for (int t = 0; t < WIRE_ROUND; t++)
    {
        WirePacket wire;
        wire_pack(v, wire_turn(t, false), &wire);
        assert(wire_unpack(&wire, &other));
        seen |= 1 << wire_turn(t, false);
    }
    assert(seen == WIRE_ALL && !memcmp(&other.craft, &v->craft, sizeof(other.craft)));
}

static int hunting(int player)
{
    int n = 0;
    for (int m = 0; m < CAMP_SLOTS; m++)
        n += v->mobs[m].hp && party.minds[m].state == MOB_HUNT && party.target[m] == player;
    return n;
}

static int road_far(int x, int z)
{
    int best = 1000;
    for (int dz = -6; dz <= 6; dz++)
        for (int dx = -6; dx <= 6; dx++)
            if (world_ground(x+dx, z+dz) == GROUND_PATH && dx*dx + dz*dz < best) best = dx*dx + dz*dz;
    return best;
}

// Az úton nyugodtan lehet járni, és harc közben más tábor nem köt bele a játékosba.
static void test_roads(void)
{
    int close = 0;
    for (int c = 0; c < camp_count(); c++) close += road_far(camp_at(c)->x, camp_at(c)->z) < 3*3;
    if (close > camp_count() / 100) printf("Út melletti tábor: %d\n", close);
    assert(close <= camp_count() / 100); // Csak ahol a hely túl szűk
    memset(in, 0, sizeof(in));
    begin(9);
    join(0, CLASS_WARRIOR, ITEM_SWORD, 0, 0);
    // A fővárostól északra, a főút közepén fel és alá.
    int fights = 0, from_x, from_z;
    land_from_plan(68, 28, &from_x, &from_z);
    for (int f = 0; f < 60*60; f++)
    {
        int step = f/8 % 160, z = from_z - (step < 80 ? step : 160 - step), best = from_x;
        for (int x = from_x - 60; x < from_x + 60; x++)
            if (land_road(x, z) < land_road(best, z)) best = x;
        in[0].x = best*16 + 8; in[0].y = z*16 + 8;
        assert(land_road(best, z) <= 3);
        tick(1);
        fights += hunting(0) > 0;
        assert(hunting(0) <= 1);
    }
    assert(!fights);
    // Egy magányos farkassal harcol, közben egy másik tábor lakója mellé kerül.
    int camp = pair_of(MOB_WOLF);
    begin(9);
    int m = visit(camp, 0), other = -1;
    tick(5);
    assert(hunting(0) == 1);
    for (int k = 0; k < CAMP_SLOTS; k++)
        if (v->mobs[k].hp && party.camps.camp[k] >= 0 && party.camps.camp[k] != camp) other = k;
    assert(other >= 0 && party.minds[m].state == MOB_HUNT);
    v->mobs[other].x = in[0].x + 20;
    v->mobs[other].y = in[0].y;
    tick(5);
    assert(hunting(0) == 1 && party.minds[other].state != MOB_HUNT);
    // Akit megüt, az persze visszaüt.
    camps_alert(&party, other, 0);
    assert(hunting(0) == 2);
}

// A küldetések vadja a küldetés szintjéhez igazodik, a vidékénél gyengébb is lehet.
static bool hunted(const Camp *a)
{
    for (int i = 0; i < quest_count; i++)
        if (quest_at(i)->mob == a->kind && a->level == quest_at(i)->level + 1)
            return true;
    return false;
}

static void test_camps(void)
{
    assert(camp_count() > 1000);
    int sizes[PACK_MAX+1] = {0}, kinds[160] = {0};
    for (int c = 0; c < camp_count(); c++)
    {
        const Camp *a = camp_at(c);
        int low, high;
        assert(!sanctuary(a->area) && region_pack(a->area,0) && a->count >= 1 && a->count <= PACK_MAX);
        // A szint a vidéké, nem a játékosé.
        region_levels(a->area, &low, &high);
        assert(a->level >= 1 && (a->level >= low || hunted(a)) && a->level <= high + (a->chief ? 3 : 0));
        sizes[a->count]++;
        kinds[a->kind]++;
        for (int o = 0; o < c; o++)
            assert(far(a->x,a->z,camp_at(o)->x,camp_at(o)->z) >= 7*7);
        if (a->kind == MOB_WOLF || giant_kind(a->kind)) assert(a->count == 1);
    }
    for (int n = 1; n <= PACK_MAX; n++) assert(sizes[n] > 5);
    for (int area = 0; area < FIRST_HALL; area++)
        for (int k = 0; region_pack(area,k); k++)
            assert(!region_pack(area,k)->weight || kinds[region_pack(area,k)->kind]);
    memset(in, 0, sizeof(in));
    begin(9);
    join(0, CLASS_WARRIOR, ITEM_SWORD, 0, 0);
    int camp = pack_of(MOB_GOOSE, 4), n = camp_at(camp)->count, all = (1<<n)-1;
    // Messziről nézve a helyükön maradnak, és járőröznek.
    int m = visit(camp, 9*16), moved = 0, slot[PACK_MAX];
    for (int k = 0; k < n; k++) assert((slot[k] = camp_slot(&party,camp,k)) >= 0);
    ArenaMob first = v->mobs[m];
    assert(first.hp && first.kind == MOB_GOOSE && first.level - camp_at(camp)->level <= 1);
    for (int f = 0; f < 60*120; f++)
    {
        tick(1);
        for (int k = 0; k < n; k++)
        {
            const ArenaMob *a = &v->mobs[slot[k]];
            assert(camp_slot(&party,camp,k) == slot[k] && a->hp);
            assert(far(a->x,a->y,camp_at(camp)->x*16,camp_at(camp)->z*16) < 100*100);
            moved += a->x != first.x;
        }
        assert(v->rewards[0].hp == v->rewards[0].max_hp || f > 600);
        if (party_in_fight(&party, 0)) break; // Arra sétált és észrevett
    }
    assert(moved > 0);
    // Biomhatáron átlépve sem tűnnek el.
    in[0].x += 48; tick(20); in[0].x -= 96; tick(20);
    for (int k = 0; k < n; k++) assert(camp_slot(&party,camp,k) == slot[k]);

    // A többi gép tudja, melyik tábor lakói vannak ébren, és melyik ritkult meg.
    for (int k = 0; k < n; k++)
    {
        assert(v->camps.camp[slot[k]] == camp + 1);
        assert((v->camps.member[slot[k] / 2] >> slot[k] % 2 * 4 & 15) == k);
        int x, y;
        bool elite;
        camp_member(camp, k, &x, &y, &elite);
        assert(far(x, y, camp_at(camp)->x*16, camp_at(camp)->z*16) < 64*64);
    }
    party.camps.dead[camp] = 2;
    bool told = false;
    for (int f = 0; f < 600; f++)
    {
        tick(1);
        told |= v->camps.fallen == camp + 1 && v->camps.mask == 2;
    }
    assert(told);
    party.camps.dead[camp] = 0;

    // Közelről a falkából egyszerre csak ketten támadnak, elfutva hazamennek és meggyógyulnak.
    begin(9);
    visit(camp, 40);
    tick(5);
    assert(hunting(0) == 2);
    for (int k = 0; k < n; k++)
        if (party.minds[camp_slot(&party,camp,k)].state == MOB_HUNT) m = camp_slot(&party,camp,k);
    for (int f = 0; f < 600; f++) { party.heroes[0].hp = 500; tick(1); assert(hunting(0) <= 2); }
    // A többiek csak akkor jönnek, ha ez a kettő már elesett.
    party.enemy[m].hp = 0;
    tick(60);
    assert(hunting(0) == 1);
    begin(9);
    visit(camp, 40);
    tick(5);
    for (int k = 0; k < n; k++)
        if (party.minds[camp_slot(&party,camp,k)].state == MOB_HUNT) m = camp_slot(&party,camp,k);
    assert(party_in_fight(&party, 0));
    party.enemy[m].hp /= 2;
    in[0].x += 10*16;
    tick(3);
    assert(party.minds[m].state == MOB_RETURN);
    tick(60*12);
    // (Ahova futott, ott másik csapat is lehet, ezért csak ezt nézi.)
    for (int k = 0; k < n; k++) assert(camp_slot(&party,camp,k) >= 0 && party.minds[camp_slot(&party,camp,k)].state == MOB_PATROL);
    assert(v->mobs[m].hp == v->mobs[m].max_hp);
    assert(far(v->mobs[m].x,v->mobs[m].y,party.minds[m].home_x,party.minds[m].home_y) < 60*60);

    // Aki közben üti, azt messzire is követi, és amit elvesztett, az úgy marad.
    begin(9);
    visit(camp, 40);
    tick(5);
    for (int k = 0; k < n; k++)
        if (party.minds[camp_slot(&party,camp,k)].state == MOB_HUNT) m = camp_slot(&party,camp,k);
    party.enemy[m].hp /= 2;
    int hurt = party.enemy[m].hp;
    party.minds[m].calm = 0;
    in[0].x += 12*16;
    for (int f = 0; f < 250; f++) { party.heroes[0].hp = 500; tick(1); assert(party.minds[m].state == MOB_HUNT); }
    assert(party.enemy[m].hp <= hurt);
    // Abbahagyva hazaindul, de egy ideig nem gyógyul, és utána menve ott folytatja.
    party.minds[m].calm = 300;
    in[0].x = v->mobs[m].x + 13*16; in[0].y = v->mobs[m].y;
    for (int f = 0; f < 120 && party.minds[m].state != MOB_RETURN; f++) tick(1); // A megkezdett ütést befejezi
    assert(party.minds[m].state == MOB_RETURN);
    tick(100);
    assert(party.enemy[m].hp <= hurt && v->mobs[m].state & MOB_LEAVING);
    in[0].x = v->mobs[m].x + 40; in[0].y = v->mobs[m].y;
    tick(2);
    assert(party.minds[m].state == MOB_HUNT && party.enemy[m].hp <= hurt && !(v->mobs[m].state & MOB_LEAVING));
    begin(9);
    m = visit(camp, 9*16);

    // A legyőzött nem jön vissza a szemünk láttára, csak ha nem látjuk.
    for (int k = 0; k < n; k++) party.enemy[camp_slot(&party,camp,k)].hp = 0;
    tick(2);
    assert(party.camps.dead[camp] == all);
    for (int t = 0; t < CAMP_RESPAWN*60 + 600; t += 60)
    {
        tick(60);
        for (int k = 0; k < n; k++) assert(camp_slot(&party,camp,k) < 0);
    }
    drawn(20, 400, &in[0].x, &in[0].y);
    tick(200);
    m = visit(camp, 9*16);
    assert(v->mobs[m].hp);
    // Ha csak egyet győztünk le és elmentünk, az az egy hiányzik.
    party.enemy[camp_slot(&party,camp,0)].hp = 0;
    tick(2);
    drawn(20, 400, &in[0].x, &in[0].y);
    tick(200);
    visit(camp, 9*16);
    assert(camp_slot(&party,camp,0) < 0 && camp_slot(&party,camp,1) >= 0);

    // A magának élő faj nem kap segítséget.
    camp = pack_of(MOB_SLIME, 3);
    begin(9);
    m = visit(camp, 9*16);
    for (int k = 0; k < BOSS; k++) party.minds[k].state = MOB_PATROL;
    camps_alert(&party, m, 0);
    int angry = 0;
    for (int k = 0; k < BOSS; k++) angry += v->mobs[k].hp && party.minds[k].state == MOB_HUNT;
    assert(angry == 1);
}

// A nevesített szörny ritkán jön, egyedül, és a halála után sokáig nem tér vissza.
static void test_rare(void)
{
    memset(in, 0, sizeof(in));
    begin(3);
    int camp = pack_of(MOB_SHADE, 2), area = camp_at(camp)->area, seen = 0;
    join(0, CLASS_WARRIOR, ITEM_SWORD, 0, 0);
    rares = true;
    for (int go = 0; go < 400 && !seen; go++)
    {
        drawn(20, 20, &in[0].x, &in[0].y);
        tick(20);
        visit(camp, 9*16);
        for (int m = 0; m < BOSS; m++)
            if (v->mobs[m].hp && mob_rare(v->mobs[m].kind))
            {
                assert(v->mobs[m].kind == region_rare(area) && mob_base(v->mobs[m].kind) == MOB_SHADE);
                int home = party.camps.camp[m];
                assert(camp_slot(&party, home, 1) < 0);
                in[0].x = v->mobs[m].x; in[0].y = v->mobs[m].y;
                party.enemy[m].hp = 0;
                tick(1);
                assert(party.camps.rare_rest[area] > RARE_REST - 5);
                seen = go + 1;
                break;
            }
    }
    assert(seen);
    rares = false;
    for (int area = 0; area < FIRST_HALL; area++)
        if (region_rare(area))
        {
            bool lives = false;
            for (int k = 0; region_pack(area,k); k++) lives |= region_pack(area,k)->kind == mob_base(region_rare(area));
            assert(lives && content_mob(region_rare(area)));
        }
}

#include "hall_walk.h"

static void go(int i, int hall)
{
    int x = 200*16, y = 200*16;
    if (hall >= 0) room_place(hall, room_of(hall, DELVE_MAIN), &x, &y);
    in[i].x = x + (hall < 0 ? 0 : 40*i);
    in[i].y = y + (hall < 0 ? 0 : 60);
}

// Bemegy a csarnokba, és rögtön a főellenséghez ugrik.
static ArenaMob *face_boss(int hall, int players, bool group, int level)
{
    memset(in, 0, sizeof(in));
    begin(21 + hall);
    for (int i = 0; i < players; i++)
    {
        party_welcome(&party, i, &(Carry){ .level = level });
        in[i] = (PlayerPacket){ .id = i+1, .class_id = CLASS_WARRIOR, .zone = 2, .weapon = ITEM_SWORD,
                                .pose = group ? POSE_GROUP : 0 };
    }
    for (int i = 0; i < players; i++) go(i, hall);
    tick(1);
    assert(v->trial.mode == (group ? TRIAL_GROUP : TRIAL_STORY));
    clear_way(hall);
    for (int t = 0; t < 300 && v->wave < 2; t++) tick(1);
    assert(v->wave == 2 && v->mobs[0].kind == hall_boss(hall));
    return &v->mobs[0];
}

static void heal(int players)
{
    for (int i = 0; i < players; i++) party.heroes[i].hp = party.heroes[i].stats.value[STAT_HP];
}

static void stand(int players, int x, int y)
{
    for (int i = 0; i < players; i++) { in[i].x = x + 20*i; in[i].y = y; }
}

// Végigvisz egy egész dungeont: csapatok, feladatok, kapuk, kisbossok, láda, fal, főboss.
static void test_delve(int hall, bool pair)
{
    static int lone;
    int n = pair ? 2 : 1, x, y;
    const DelveView *d = &v->live.delve;
    memset(in, 0, sizeof(in));
    begin(111 + hall);
    for (int i = 0; i < n; i++)
    {
        party_welcome(&party, i, &(Carry){ .level = 30 });
        in[i] = (PlayerPacket){ .id = i+1, .class_id = CLASS_MAGE, .zone = 2, .weapon = ITEM_STAFF, .amulet = ITEM_COAL, .ring = ITEM_STAR };
    }
    room_place(hall, 0, &x, &y);
    stand(n, x, y);
    tick(1);
    assert(dungeon(party.area) == hall+1 && d->hall == hall+1 && d->seen == 1 && !d->boss && d->state[hall] == DELVE_BEGUN);
    int minis = 0, packs = 0;
    for (int i = 1; delve_room(hall, i); i++)
    {
        const DelveRoom *r = delve_room(hall, i);
        if (r->kind == DELVE_SECRET)
        {
            bool across;
            delve_gate(hall, i, &x, &y, &across);
            assert(delve_shut(x, y));
            stand(n, x*16 + (across ? 0 : 24), y*16 + (across ? 24 : 0));
            in[0].arg = DELVE_BREAK; in[0].arg2 = i;
            press(0, DELVE);
            assert(d->open >> i & 1 && !delve_shut(x, y));
        }
        assert(!r->key || d->open >> i & 1); // A sorrend mindig járható
        room_place(hall, i, &x, &y);
        // Őrcsapatok: felállnak, meghalnak, és halottak is maradnak.
        for (int t = 0; delve_packs(r) && t < 1200; t++)
        {
            stand(n, x, y);
            heal(n);
            for (int m = 0; m < DELVE_SLOTS; m++)
                if (m && delve_mob(&party, m) && v->mobs[m].hp) party.enemy[m].hp = 0;
            tick(1);
        }
        for (int pack = 0; pack < delve_packs(r); pack++, packs++)
            assert(party.delve.runs[hall].dead[i] >> pack*4 & 15);
        if (r->kind == DELVE_GOAL)
        {
            for (int t = 0; t < 4000 && !(d->done >> i & 1); t++)
            {
                stand(n, x, y);
                int point = v->hall.goal==GOAL_RUNES ? v->hall.order>>(v->hall.done*2)&3 : t/20%HALL_POINTS;
                for (int k = 0; k < n && v->hall.goal; k++)
                {
                    int dx, dz;
                    hall_point(v->hall.goal, v->hall.goal==GOAL_PLATES ? (pair?k:t/20&1) : point, &dx, &dz);
                    in[k].x = x+dx; in[k].y = y+dz;
                }
                heal(n);
                tick(1);
            }
            assert(d->done >> i & 1 && !d->room);
        }
        if (r->kind == DELVE_MINI || r->kind == DELVE_MAIN)
        {
            bool main = r->kind == DELVE_MAIN;
            for (int t = 0; t < 1500 && d->boss != i+1; t++) { stand(n, x, y+60); heal(n); tick(1); }
            assert(d->boss == i+1 && v->mobs[0].hp && v->wave == (main ? 2 : 0));
            assert(v->mobs[0].kind == (main ? hall_boss(hall) : mini_boss(hall, delve_mini(hall, i))));
            int full = v->mobs[0].max_hp;
            // Aki elesik, annak a boss meggyógyul, de a többi halott marad.
            if (!pair && !minis)
            {
                party.enemy[0].hp = full/2;
                party.heroes[0].hp = 0;
                for (int t = 0; t < 900 && d->boss; t++) tick(1);
                assert(!d->boss && party.delve.runs[hall].dead[1] == party.delve.runs[hall].dead[1]);
                for (int t = 0; t < 1500 && !(d->boss == i+1 && party.heroes[0].hp); t++) { stand(n, x, y+60); tick(1); }
                assert(d->boss == i+1 && v->mobs[0].hp > full*9/10);
            }
            if (main)
            {
                // A Záróra és az alvilág urai egyedül 10 szinttel gyengébbek, a többi a csarnok szintjén áll.
                if (v->trial.mode != TRIAL_GROUP && hall >= hall_index(MOB_CLOSING)) assert(v->mobs[0].level == hall_level(hall)-10);
                else assert(v->mobs[0].level >= hall_level(hall) && v->mobs[0].level <= hall_level(hall)+2);
                if (hall == HALL_COUNT-1) { if (pair) assert(full > lone*3/2); else lone = full; }
                heal(n);
                party.enemy[0].hp = full*3/5 - 1;
                tick(2);
                assert(d->phase == 1);
                if (hall >= 6)
                {
                    assert(v->hall.shield && v->mobs[1].hp && v->mobs[2].hp);
                    party.enemy[1].hp = party.enemy[2].hp = 0;
                    for (int t = 0; t < FUSE_SPAN+4; t++) { heal(n); tick(1); }
                    assert(!v->hall.shield);
                }
                party.enemy[0].hp = full/4;
                bool rain = false;
                for (int t = 0; t < 420; t++)
                {
                    heal(n);
                    party.enemy[0].hp = full/4;
                    tick(1);
                    for (int k = 0; k < ZONES; k++) rain |= v->live.zones[k].kind == ZONE_FUSE;
                }
                assert(d->phase == 2 && rain);
            }
            int garas = v->rewards[0].garas;
            stand(n, x, y+60);
            heal(n);
            for (int m = 1; m < WAVE_COUNT; m++) party.enemy[m].hp = 0;
            party.enemy[0].hp = 0;
            tick(2);
            assert(d->done >> i & 1 && d->check == i && !d->boss && !d->room);
            tick(118);
            assert(!v->mobs[0].hp || v->mobs[0].kind != (main ? hall_boss(hall) : mini_boss(hall, delve_mini(hall, i))));
            if (main)
            {
                assert(v->wave == 3 && d->state[hall] & DELVE_WON);
                assert(v->rewards[0].garas >= garas + 12*hall_level(hall));
            }
            else assert((d->state[hall] & DELVE_BOSSES) == ++minis);
            assert(item_plain(v->rewards[0].last_drop.base_id) && item_valid(&v->rewards[0].last_drop));
        }
        if (delve_has_chest(r) && (r->kind == DELVE_SECRET || minis))
        {
            int cx, cz, garas = v->rewards[0].garas;
            delve_chest(hall, i, &cx, &cz);
            stand(n, cx*16, cz*16 + 20);
            in[0].arg = DELVE_CHEST; in[0].arg2 = i;
            press(0, DELVE);
            assert(d->looted >> i & 1 && v->rewards[0].garas > garas);
            garas = v->rewards[0].garas;
            press(0, DELVE);
            assert(v->rewards[0].garas == garas); // Kétszer nem nyílik
        }
    }
    assert(minis == delve_minis(hall) && minis == mini_count(hall) && packs > 1);
    // Kimegy, visszajön: minden marad. Új menetet csak kintről, a kapunál lehet kérni.
    in[0].arg = DELVE_NEW; in[0].arg2 = hall;
    press(0, DELVE);
    assert(d->state[hall] & DELVE_WON);
    for (int i = 0; i < n; i++) { in[i].x = gates[HALL_GATE+2*hall].x*16; in[i].y = gates[HALL_GATE+2*hall].z*16; }
    tick(1);
    assert(party.area < 0 && !d->hall && d->state[hall] & DELVE_WON && !v->wave && v->hall.goal == GOAL_NONE);
    press(0, DELVE);
    assert(!d->state[hall]);
}

// Egyszerre egy dungeon él: a második csapat vár, de senki alól nem tűnik el a csata.
static void test_two_halls(void)
{
    face_boss(3, 1, false, 30);
    in[2] = in[0]; in[2].id = 3;
    party_welcome(&party, 2, &(Carry){ .level = 30 });
    go(2, 3); go(0, -1); // A főellenséggel már csak a harmadik játékos harcol
    tick(5);
    assert(v->wave == 2 && v->mobs[0].kind == hall_boss(3));
    go(0, 5);
    tick(5);
    assert(v->wave == 2 && v->mobs[0].kind == hall_boss(3));
    assert(hall_elsewhere(v, HALL_PITCH*5+40, HALL_TOP+40) && !hall_elsewhere(v, HALL_PITCH*3+40, HALL_TOP+40) && !hall_elsewhere(v, 200, 200));
    // Aki végzett, az hiába álldogál még bent: a másik csapat sorra kerül.
    party.enemy[0].hp = 0;
    tick(2);
    assert(v->live.delve.state[3] & DELVE_WON);
    for (int t = 0; t < 600 && dungeon(party.area) == 4; t++) tick(1);
    assert(dungeon(party.area) == 6 && v->wave == 0);
    // Visszatérve a megölt főellenség halott marad, amíg új menetet nem kérnek.
    go(0, -1); go(2, -1); tick(3); go(2, 3); tick(60);
    assert(dungeon(party.area) == 4 && v->wave == 3 && !v->mobs[0].hp);
}

// Aki a boss halálakor a dungeon másik végében jár, az is megkapja, aki kint van, az nem.
static void test_far_mate(void)
{
    int x, y;
    face_boss(3, 2, false, 30);
    room_place(3, 0, &x, &y);
    in[1].x = x; in[1].y = y;
    in[2] = in[0]; in[2].id = 3;
    party_welcome(&party, 2, &(Carry){ .level = 30 });
    go(2, -1);
    tick(5);
    assert(v->wave == 2 && fx_span2(x, y, v->mobs[0].x, v->mobs[0].y) > 400 * 400);
    unsigned was[3];
    for (int i = 0; i < 3; i++) was[i] = v->rewards[i].garas;
    party.enemy[0].hp = 0;
    tick(2);
    assert(v->live.delve.state[3] & DELVE_WON);
    for (int i = 0; i < 3; i++)
        assert((v->rewards[i].garas > was[i]) == (i < 2));
}

static void test_trial(void)
{
    const TrialView *t = &v->trial;
    // A történet változata gyengébb, és nincsenek benne próbák.
    int story = face_boss(6, 1, false, 20)->max_hp;
    for (int k = 0; k < 60*40; k++) { party.heroes[0].hp = 500; tick(1); assert(!t->fight && !t->captive && !t->cast); }
    int one = face_boss(6, 1, true, 20)->max_hp, two = face_boss(6, 2, true, 20)->max_hp;
    int three = face_boss(6, 3, true, 20)->max_hp;
    assert(story < one && one == two && two < three);

    // Egyedül a fogságból nincs kiút.
    face_boss(1, 1, true, 20);
    bool caught = false;
    int k = 0;
    for (; k < 60*40 && party.heroes[0].hp; k++)
    {
        if (!t->captive) party.heroes[0].hp = party.heroes[0].stats.value[STAT_HP];
        else caught = true;
        tick(1);
    }
    assert(caught && !party.heroes[0].hp);

    // Ketten: aki a fogoly mellé áll, az kiszabadítja.
    face_boss(1, 2, true, 20);
    int freed = 0, broke = 0;
    for (k = 0; k < 60*60; k++)
    {
        for (int i = 0; i < 2; i++) party.heroes[i].hp = party.heroes[i].stats.value[STAT_HP];
        party.enemy[0].hp = party.enemy[0].stats.value[STAT_HP];
        int was = t->captive;
        if (was)
        {
            assert(!t->cast);
            in[2-was].x = in[was-1].x + 10; in[2-was].y = in[was-1].y;
        }
        // Ugyanaz a játékos kétszer kevés, két különböző megtöri.
        if (t->cast && t->cast < TRIAL_CAST*4 - 4)
        {
            trial_struck(&party, 0); trial_struck(&party, 0);
            assert(t->cast && t->hands == 1);
            trial_struck(&party, 1);
            assert(!t->cast);
            broke++;
        }
        tick(1);
        if (was && !t->captive) { freed++; in[2-was].x += 60; }
    }
    assert(freed >= 2 && broke >= 1);

    // Ha senki nem töri meg, mindenki elesik.
    face_boss(1, 3, true, 20);
    for (k = 0; k < 60*60; k++)
    {
        int was = t->cast;
        party.trial.grab = 600;
        for (int i = 0; i < 3; i++) party.heroes[i].hp = party.heroes[i].stats.value[STAT_HP];
        tick(1);
        if (was && !t->cast) break;
    }
    assert(k < 60*60 && !party.heroes[0].hp && !party.heroes[1].hp && !party.heroes[2].hp);

    // Négy perc után háromszorosát üti.
    face_boss(0, 2, true, 20);
    int calm = party.enemy[0].stats.value[STAT_ATTACK];
    for (k = 0; k < (TRIAL_RAGE + 5)*60; k++)
    {
        party.trial.grab = party.trial.chant = 600;
        for (int i = 0; i < 2; i++) party.heroes[i].hp = party.heroes[i].stats.value[STAT_HP];
        party.enemy[0].hp = party.enemy[0].stats.value[STAT_HP];
        tick(1);
    }
    assert(!t->rage && party.enemy[0].stats.value[STAT_ATTACK] == calm*3);
}

// A táblázat: minden szörnynek van, minden sora érvényes, és a főellenség
// nevesített tárgyai csak csapatban esnek.
static void test_loot(void)
{
    Rng rng;
    rng_init(&rng, 77);
    int set_pieces = 0, uniques = 0;
    for (int m = 0; m < content_mob_count; m++)
    {
        int id = content_mobs[m].id, n, junk = 0, skin = 0;
        const Drop *d = drop_rows(id, &n);
        assert(d && n >= (mob_peaceful(id) ? 2 : 5) && n <= 12);
        for (int k = 0; k < n; k++)
        {
            char text[48];
            Item item;
            drop_name(&d[k], text, sizeof(text));
            assert(text[0] && d[k].pct >= 1 && d[k].pct <= 100);
            junk += d[k].type == DROP_JUNK;
            skin += d[k].type == DROP_SKIN;
            if (d[k].type == DROP_JUNK) assert(junk_def(d[k].what));
            else if (d[k].type <= DROP_MAT) assert(craft_material(d[k].what));
            else for (int c = 0; c < content_class_count; c++)
            {
                int own = 0;
                const ClassDef *cls = &content_classes[c];
                for (int t = 0; t < 200; t++)
                {
                assert(drop_item(&rng, &d[k], RARITY_COMMON, 20, cls->id, &item) && item_valid(&item));
                    own += class_can_use(cls, content_item(item.base_id));
                }
                assert(d[k].type == DROP_ITEM || own > 130);
            }
            if (d[k].type == DROP_ITEM)
            {
                assert(content_item(d[k].what));
                if (set_of(d[k].what)) set_pieces |= 1 << (d[k].what - ITEM_BOUNCER_HEAD);
                if (item_unique(d[k].what)) uniques |= 1 << (d[k].what <= ITEM_STAMP ? d[k].what - ITEM_STOOL : 12 + d[k].what - ITEM_SUNEDGE);
            }
        }
        assert((junk || mob_peaceful(id)) && (skin || lord_kind(id) || id == MOB_MINE_BRUTE));
        for (int o = m + 1; o < content_mob_count; o++) assert(content_mobs[o].id != id);
    }
    assert(set_pieces == 0xffff && uniques == 0xffffff); // Mindegyik megszerezhető

    int named[2] = {0}, plain = 0;
    for (int go = 0; go < 60; go++)
    {
        bool group = go & 1;
        face_boss(6, 2, group, 20);
        party.rng.state += go * 7919;
        for (int i = 0; i < 2; i++) memset(party.gifts[i], 0, sizeof(party.gifts[i]));
        party.enemy[0].hp = 0;
        tick(1);
        for (int i = 0; i < 2; i++)
            for (int k = 0; k < GIFTS; k++)
            {
                int id = party.gifts[i][k].base_id;
                named[group] += id && !item_plain(id);
                plain += item_plain(id);
            }
    }
    assert(!named[0] && named[1] > 8 && plain > 100);

    // Készlet: két darab jellemzőt ad, négy darab hatást.
    Item worn[SLOT_COUNT] = {{0}};
    static const int slots[] = { SLOT_HEAD, SLOT_BODY, SLOT_HANDS, SLOT_LEGS };
    for (int k = 0; k < 4; k++)
    {
        Stats sum = {{0}};
        item_make(&rng, ITEM_BOUNCER_HEAD + k, RARITY_HEROIC, 20, &worn[slots[k]]);
        assert((int)content_item(ITEM_BOUNCER_HEAD + k)->slot == slots[k]);
        sets_add(worn, &sum);
        assert((sum.value[STAT_HP] > 0) == (k >= 1) && set_full(worn) == (k == 3 ? SET_PLATE : 0));
    }
}

static int quiet_mob(void)
{
    // Egyetlen, mozdulatlan célpont a méréshez.
    int m = visit(pack_of(MOB_BONES, 2), 20);
    for (int k = 0; k < BOSS; k++) if (k != m) party_remove_mob(&party, k);
    party.enemy[m].stats.value[STAT_HP] = party.enemy[m].hp = 30000;
    v->mobs[m].hp = v->mobs[m].max_hp = 30000;
    fighter_add_status(&party.enemy[m], STATUS_STUN, 0, 30000);
    in[0].x = v->mobs[m].x; in[0].y = v->mobs[m].y;
    return m;
}

static int damage(int m, int action, int wait)
{
    int hp = party.enemy[m].hp;
    party.since[0] = 200;
    party.cooldown[0] = 0;
    memset(party.bars[0].cooldown, 0, sizeof(party.bars[0].cooldown));
    party.heroes[0].mana = party.heroes[0].stats.value[STAT_MANA];
    press(0, action);
    tick(wait);
    return hp - party.enemy[m].hp;
}

static void test_combat(void)
{
    memset(in, 0, sizeof(in));
    begin(21);
    join(0, CLASS_MAGE, ITEM_STAFF, 0, 0);
    int m = quiet_mob();
    // A Tűz ág három képessége a gombokon
    static const uint8_t fire[] = { SPOT_S1, SPOT_S2, SPOT_S3 };
    for (int k = 0; k < 3; k++)
    {
        tree_set(&party.books[0], fire[k], 1);
        party.bars[0].id[k] = tree_skill(CLASS_MAGE, fire[k])->id;
    }

    // Az időzítés számít: gyenge, nagy, tökéletes.
    int sum[3] = {0};
    for (int i = 0; i < 40; i++)
    {
        sum[0] += damage(m, BASIC, 14);
        sum[1] += damage(m, HEAVY, 14);
        sum[2] += damage(m, PERFECT, 14);
    }
    assert(sum[1] > sum[0]*2 && sum[2] > sum[1]*5/4);
    // Töltés nélkül nincs nagy ütés.
    int casts = v->rewards[0].casts;
    party.cooldown[0] = 0; party.since[0] = 0;
    press(0, PERFECT);
    assert(v->rewards[0].casts == casts);

    // A lövedék odaér, és csak akkor sebez.
    in[0].x += 90;
    party.cooldown[0] = 0;
    int hp = party.enemy[m].hp;
    press(0, BASIC);
    assert(v->rewards[0].fly > 3 && v->rewards[0].aim == m+1 && party.enemy[m].hp == hp);
    tick(v->rewards[0].fly);
    assert(party.enemy[m].hp < hp);

    // Ráépülés: a meteor a lassított célponton nagyobbat robban, és elhasználja.
    in[0].aim_x = v->mobs[m].x; in[0].aim_y = v->mobs[m].y;
    int plain = 0, combo = 0;
    for (int i = 0; i < 20; i++)
    {
        plain += damage(m, L_SKILL, 40); // Meteor
        fighter_add_status(&party.enemy[m], STATUS_SLOW, 50, 600);
        party.owner[m][STATUS_SLOW] = 0;
        int events = v->rewards[0].events;
        combo += damage(m, L_SKILL, 40);
        assert(v->rewards[0].events != events && v->rewards[0].event == EVENT_COMBO);
        assert(!party.enemy[m].statuses[STATUS_SLOW].frames_left);
    }
    assert(combo > plain*3/2);
    // A térképen máshova célozva nem találja el.
    in[0].aim_x = in[0].x + 100; in[0].aim_y = in[0].y;
    assert(damage(m, L_SKILL, 40) == 0 && v->rewards[0].aim == 0);

    // Csapatkombó: a társ hatására építve mindketten füstöt kapnak.
    join(1, CLASS_HUNTER, ITEM_BOW, in[0].x, in[0].y);
    tick(1);
    fighter_add_status(&party.enemy[m], STATUS_SLOW, 50, 600);
    party.owner[m][STATUS_SLOW] = 1;
    party.heroes[1].mana = 0;
    in[0].aim_x = v->mobs[m].x; in[0].aim_y = v->mobs[m].y;
    damage(m, L_SKILL, 40);
    assert(v->rewards[0].event == EVENT_TEAM && v->rewards[1].event == EVENT_TEAM);
    assert(party.heroes[1].mana > 0);
    in[1] = (PlayerPacket){0};

    // A befogott célpontot üti, akkor is, ha más közelebb van.
    party_add_mob(&party, m+1, MOB_SLIME, 5, in[0].x, in[0].y);
    fighter_add_status(&party.enemy[m+1], STATUS_STUN, 0, 30000);
    in[0].lock = m+1;
    int near_hp = party.enemy[m+1].hp;
    assert(damage(m, BASIC, 14) > 0 && party.enemy[m+1].hp == near_hp);
    in[0].lock = 0;
    assert(damage(m, BASIC, 14) == 0 && party.enemy[m+1].hp < near_hp);
    party_remove_mob(&party, m+1);

    // Tökéletes kitérés és félbeszakítás.
    party.enemy[m].statuses[STATUS_STUN] = (StatusEffect){0};
    in[0].x = v->mobs[m].x; in[0].y = v->mobs[m].y;
    for (int f = 0; f < 600 && v->mobs[m].warning != 5; f++) tick(1);
    assert(v->mobs[m].warning == 5);
    party.heroes[0].mana = 0;
    hp = party.heroes[0].hp;
    press(0, EVADE);
    tick(6);
    assert(party.heroes[0].hp == hp && v->rewards[0].event == EVENT_DODGE && party.heroes[0].mana > 0);
    for (int f = 0; f < 900 && v->mobs[m].warning != 20; f++) { party.heroes[0].hp = hp; tick(1); }
    in[0].lock = m+1; // A megszakítást a figyelmeztető ellenfélen mérjük.
    in[0].x += 60; // Még hatótávon belül lő
    party.cooldown[0] = 0; party.since[0] = 60;
    press(0, PERFECT);
    tick(9);
    assert(v->rewards[0].event == EVENT_BREAK && !v->mobs[m].warning);
}

// Egyetlen ellenfél a semmi közepén, a játékos mellette dx egységgel.
static ArenaMob *duel(int kind, int level, int dx)
{
    memset(in, 0, sizeof(in));
    begin(31);
    join(0, CLASS_WARRIOR, ITEM_SWORD, 0, 0);
    int home = 0;
    for (int dry = 0; !dry; home += !dry) // Száraz hely kell, ahol ugrani és kerülgetni is lehet
    {
        const Camp *c = camp_at(home);
        assert(c);
        dry = c->kind == MOB_WOLF;
        for (int x = -5; x <= 5; x++)
            for (int z = -1; z <= 1; z++)
                dry &= world_ground(c->x + x, c->z + z) != GROUND_WATER && world_prop(c->x + x, c->z + z) == PROP_NONE;
    }
    int slot = visit(home, 40);
    for (int k = 0; k < BOSS; k++) party_remove_mob(&party, k);
    party_add_mob(&party, slot, kind, level, camp_at(home)->x*16, camp_at(home)->z*16);
    party.minds[slot].leashed = true;
    ArenaMob *m = &v->mobs[slot];
    in[0].x = m->x + dx; in[0].y = m->y;
    camps_alert(&party, slot, 0); // Van, amelyik magától alig vesz észre
    return m;
}

// Akit folyó választ el a játékostól, az feladja és hazamegy: ne legyen céltábla, és a
// harc is érjen véget. Akit csak egy fa, az megkerüli.
static void test_shore(void)
{
    int tried = 0;
    for (int z = 100; z < 2200 && tried < 12; z += 5)
        for (int x = 100; x < 3900 && tried < 12; x++)
        {
            // A két part közt mindenhol víz, az ellenfél partja egyenes.
            bool river = world_ground(x, z) != GROUND_WATER && world_ground(x + 1, z) == GROUND_WATER
                         && world_ground(x + 7, z) != GROUND_WATER;
            for (int k = -4; k <= 4 && river; k++)
                for (int d = -2; d <= 4 && river; d++)
                    river = (world_ground(x + d, z + k) == GROUND_WATER) == (d >= 1);
            if (!river || !region_pack(habitat(x, z), 0))
                continue;
            tried++;
            ArenaMob *m = duel(MOB_BONES, 10, 40);
            int slot = m - v->mobs;
            in[0].x = (x + 7) * 16;
            in[0].y = z * 16;
            party_add_mob(&party, slot, MOB_BONES, 10, (x - 1) * 16, z * 16);
            party.camps.camp[slot] = CAMP_LENT;
            party.minds[slot].leashed = true;
            camps_alert(&party, slot, 0);
            int f = 0;
            for (; f < 900 && party.minds[slot].state == MOB_HUNT; f++)
                tick(1);
            assert(f > 1 && f < 900);
        }
    assert(tried);
}

static void until_warning(ArenaMob *m)
{
    for (int f = 0; f < 900 && !m->warning; f++) tick(1);
    assert(m->warning);
}

static void test_feats(void)
{
    // A nyálka oda ugrik, ahol álltunk: aki ellép, azt nem éri el.
    for (int step = 0; step < 2; step++)
    {
        ArenaMob *m = duel(MOB_SLIME, 5, 50);
        until_warning(m);
        assert(m->span == LEAP_SPAN && far(m->x,m->y,in[0].x,in[0].y) <= 4);
        party.heroes[0].hp = 100;
        if (step) in[0].x += 40;
        int hp = party.heroes[0].hp;
        tick(LEAP_SPAN);
        assert(step ? party.heroes[0].hp >= hp : party.heroes[0].hp < hp);
    }
    // A farkas félholtan egy elesett társa helyére hív másikat, de csak egyszer.
    ArenaMob *m = duel(MOB_WOLF, 8, 30);
    int slot = m - v->mobs, others = 0;
    party.enemy[slot].hp = m->max_hp / 3;
    tick(2);
    for (int f = 0; f < 300 && !feat_howling(m); f++) { party.heroes[0].hp = 100; tick(1); }
    assert(feat_howling(m));
    for (int f = 0; f < 1200; f++) { party.heroes[0].hp = 100; tick(1); }
    for (int k = 0; k < BOSS; k++) others += v->mobs[k].hp && party.camps.member[k] == CAMP_CALLED;
    assert(others == 1 && !feat_howling(m));
    // A páncél elölről fog, hátulról nem.
    int sum[2] = {0};
    for (int side = 0; side < 2; side++)
        for (int n = 0; n < 12; n++)
        {
            m = duel(MOB_SCARAB, 13, 20);
            slot = m - v->mobs;
            until_warning(m);
            if (side) in[0].x = m->x - 20;
            int hp = party.enemy[slot].hp;
            press(0, BASIC);
            sum[side] += hp - party.enemy[slot].hp;
            assert(v->rewards[0].event == (side ? EVENT_BEHIND : EVENT_SHELL));
        }
    assert(sum[1] > sum[0] * 3);
    // A pöfeteg halála után robban, és csak utána számít legyőzöttnek.
    m = duel(MOB_PUFFER, 16, 20);
    slot = m - v->mobs;
    tick(2);
    uint32_t xp = v->rewards[0].progress.xp;
    party.enemy[slot].hp = 0;
    tick(1);
    assert(m->hp && m->span == FUSE_SPAN && v->rewards[0].progress.xp == xp);
    party.heroes[0].hp = 100;
    party.enemy[slot].hp = 0; // Az utolsó pillanatban sem lehet eloltani
    tick(FUSE_SPAN + 1);
    assert(!m->hp && party.heroes[0].hp < 100);
    assert(v->rewards[0].progress.xp != xp || v->rewards[0].progress.level > 10);
    // A liba lop, és ha legyőzik, visszaadja.
    m = duel(MOB_GOOSE, 10, 15);
    slot = m - v->mobs;
    v->rewards[0].garas = 200;
    for (int f = 0; f < 900 && v->rewards[0].garas == 200; f++) { party.heroes[0].hp = 100; tick(1); }
    assert(v->rewards[0].garas < 200 && v->rewards[0].event == EVENT_ROB);
    party.enemy[slot].hp = 0;
    tick(1);
    assert(v->rewards[0].garas >= 200);
    // A homokjós egyszer elillan, aztán egy ideig nem.
    m = duel(MOB_SANDMAGE, 15, 60);
    until_warning(m);
    in[0].x = m->x + 10;
    for (int f = 0; f < 200 && far(m->x,m->y,in[0].x,in[0].y) < 48*48; f++) { party.heroes[0].hp = 100; tick(1); }
    assert(far(m->x,m->y,in[0].x,in[0].y) >= 48*48);
    in[0].x = m->x + 10; in[0].y = m->y;
    int old = m->x;
    for (int f = 0; f < 200; f++) { party.heroes[0].hp = 100; tick(1); }
    assert(abs(m->x - old) < 40);
    // Elit: több élet, a szintje ugyanaz marad.
    m = duel(MOB_WOLF, 8, 30);
    int hp = m->max_hp;
    party_elite(&party, m - v->mobs);
    assert(mob_elite(m) && mob_level(m) == 8 && m->max_hp > hp * 2);
    party_elite(&party, m - v->mobs);
    assert(m->max_hp < hp * 3);
    // A kincses vakond menekül, de utol lehet érni.
    m = duel(MOB_MOLE, 10, 30);
    int x = m->x;
    tick(120);
    assert(far(m->x,m->y,in[0].x,in[0].y) > 60*60 && abs(m->x - x) < 120*4/3);
}

static void test_search(void)
{
    // Közönséges ellenfél után nincs mit átkutatni, elit után tárgy jár.
    ArenaMob *m = duel(MOB_WOLF, 8, 20);
    int slot = m - v->mobs;
    const CraftSeat *seat = &v->craft.seats[0];
    party.enemy[slot].hp = 0;
    tick(1);
    assert(!seat->body);
    party_add_mob(&party, slot, MOB_WOLF, 8, in[0].x, in[0].y);
    party_elite(&party, slot);
    party.enemy[slot].hp = 0;
    tick(120);
    assert(seat->body == MOB_WOLF && seat->body_level & MOB_ELITE);
    int drops = v->rewards[0].drops, garas = v->rewards[0].garas;
    in[0].arg = SEARCH_BODY;
    in[0].arg2 = SEARCH_PASS - 1; // Nem sikerült, újra lehet próbálni
    press(0, SEARCH);
    assert(seat->body);
    in[0].x += 100;
    in[0].arg2 = 90;
    press(0, SEARCH); // Messziről nem
    assert(seat->body);
    in[0].x -= 100;
    press(0, SEARCH);
    tick(60);
    assert(v->rewards[0].drops == (uint16_t)(drops + 1) && v->rewards[0].garas > garas && !seat->body);
    press(0, SEARCH);
    tick(60);
    assert(v->rewards[0].drops == (uint16_t)(drops + 1));
}

// A küldetés jutalma: a leadóé egészben, a segítő társé egy kis rész, a hamis kérés semmi.
static void test_prizes(void)
{
    memset(in, 0, sizeof(in));
    begin(12);
    uint16_t x, y;
    drawn(70, 47, &x, &y);
    for (int i = 0; i < 2; i++) join(i, CLASS_WARRIOR, ITEM_SWORD, x + i * 20, y);
    tick(1);
    const Quest *big = NULL, *drink = NULL;
    for (int i = 0; i < quest_count; i++)
    {
        const Quest *q = quest_at(i);
        if (q->prize == PRIZE_CHOICE) big = q;
        if (q->prize == PRIZE_DRINKS) drink = q;
        for (int c = 0; c < content_class_count; c++)
            for (int k = 0; k < PRIZE_ITEMS; k++)
            {
                Item a, b;
                bool any = prize_item(q, content_classes[c].id, k, &a);
                bool gift = q->prize == PRIZE_GIFT && !k && quest_class(q->id) == content_classes[c].id;
                assert(any == (q->prize == PRIZE_CHOICE || gift));
                if (!any) continue;
                assert(prize_item(q, content_classes[c].id, k, &b) && !memcmp(&a, &b, sizeof(a)) && item_valid(&a));
                assert(content_item(a.base_id)->min_level <= q->level + 1);
                assert(class_can_use(&content_classes[c], content_item(a.base_id)));
            }
    }
    assert(big && drink);
    NetReward *r = &v->rewards[0];
    int garas = r->garas, drops = r->drops;
    uint32_t xp = r->progress.xp, level = r->progress.level;
    in[0].arg = big->id & 255;
    in[0].arg2 = big->id >> 8 | 1 << 1;
    press(0, QUEST);
    Item want;
    assert(prize_item(big, CLASS_WARRIOR, 1, &want));
    assert(r->garas == garas + prize_garas(big) && (r->progress.xp > xp || r->progress.level > level));
    tick(2);
    assert(r->drops == (uint16_t)(drops + 1) && r->last_drop.base_id == want.base_id);
    r->potions = 0;
    in[0].arg = drink->id & 255;
    in[0].arg2 = drink->id >> 8;
    press(0, QUEST);
    assert(r->potions == prize_drinks(drink));
    garas = v->rewards[1].garas;
    in[1].arg = big->id & 255;
    in[1].arg2 = big->id >> 8 | PRIZE_HELP;
    press(1, QUEST);
    assert(v->rewards[1].garas > garas && v->rewards[1].garas < garas + prize_garas(big));
    garas = r->garas;
    in[0].arg = 255;
    in[0].arg2 = 1;
    press(0, QUEST);
    assert(r->garas == garas);
}

// A küldetések támadói: kölcsönzött helyekre jönnek, a játékos szintjén, és ha
// mind elesett vagy mindenki elment, a tábor visszakapja a helyét.
static void test_swarm(void)
{
    memset(in, 0, sizeof(in));
    begin(12);
    uint16_t x, y;
    drawn(57, 158, &x, &y);
    join(0, CLASS_WARRIOR, ITEM_SWORD, x, y);
    tick(20);
    for (int run = 0; run < 2; run++)
    {
        for (int m = 0; m < BOSS; m++) party_remove_mob(&party, m);
        camps_reset(&party);
        in[0].x = x; in[0].y = y;
        in[0].arg = MOB_WOLF;
        in[0].arg2 = run ? 1 | WAVE_ELITE : 3;
        press(0, SWARM);
        const WaveBrain *w = &party.waves;
        assert(w->count == (run ? 1 : 3) && w->first >= WAVE_COUNT);
        int first = w->first, count = w->count;
        for (int m = first; m < first + count; m++)
            assert(v->mobs[m].hp && mob_base(v->mobs[m].kind) == MOB_WOLF && !!mob_elite(&v->mobs[m]) == run
                   && mob_level(&v->mobs[m]) == v->rewards[0].progress.level && party.camps.camp[m] == CAMP_LENT);
        press(0, SWARM); // Egyszerre csak egy csapat
        assert(party.waves.first == first && party.waves.count == count);
        for (int m = first; !run && m < first + count; m++) party.enemy[m].hp = 0;
        if (run) in[0].x += 60 * 16;
        for (int f = 0; f < 200 && party.waves.count; f++) { party.heroes[0].hp = 100; tick(1); }
        assert(!party.waves.count && party.camps.camp[first] != CAMP_LENT);
    }
    in[0].arg = MOB_MINE_BRUTE; // Főellenséget nem lehet hívni
    in[0].arg2 = 1;
    if (boss_kind(MOB_MINE_BRUTE)) { press(0, SWARM); assert(!party.waves.count); }
}

static void test_study(void)
{
    memset(in, 0, sizeof(in));
    begin(4);
    join(0, CLASS_WARRIOR, ITEM_SWORD, 0, 0);
    drawn(70, 47, &in[0].x, &in[0].y);
    tick(1);
    NetReward *r = &v->rewards[0];
    #define RANK(node) tree_rank(&party.books[0], node)
    enum { BASH = TREE_SPOTS + SPOT_S1, CHARGE = TREE_SPOTS + SPOT_S2, SUNDER = 2 * TREE_SPOTS + SPOT_S1 };
    // A három ág első képessége megvan, hét pont szabad.
    assert(r->bar[0] && r->bar[2] && !r->bar[3] && RANK(BASH) == 1);
    press(0, LEARN+CHARGE);
    assert(!RANK(CHARGE)); // Kevés pont van az ágban
    for (int k = 0; k < 4; k++)
        press(0, LEARN+SUNDER);
    assert(RANK(SUNDER) == 3); // Teljes rang
    for (int k = 0; k < 9; k++)
        press(0, LEARN+2*TREE_SPOTS + (k < 3 ? SPOT_P1 : SPOT_P2));
    assert(RANK(2*TREE_SPOTS+SPOT_P1) == 3 && RANK(2*TREE_SPOTS+SPOT_P2) == 2); // Elfogyott a pont
    press(0, EQUIP + 0*SKILL_NODES + 6);
    assert(r->bar[0] == SKILL_SUNDER);
    press(0, RESPEC);
    assert(!r->bar[0] && !RANK(BASH));
    press(0, LEARN+SUNDER);
    assert(RANK(SUNDER) == 1 && r->bar[0] == SKILL_SUNDER);
    // Harcban nem lehet.
    visit(pack_of(MOB_BONES, 2), 30);
    tick(5);
    press(0, RESPEC);
    assert(RANK(SUNDER) == 1);
}

// A készített holmi fogásai: aki viseli, annál működik, másnál semmi sem változik.
static void test_knacks(void)
{
    begin(31);
    memset(in, 0, sizeof(in));
    join(0, CLASS_WARRIOR, ITEM_SWORD, 500, 500);
    tick(1);
    NetParty *p = &party;
    PlayerPacket *a = &p->view.players[0];
    Fighter *mob = &p->enemy[1], *hero = &p->heroes[0];
    ArenaMob *m = &p->view.mobs[1];
    int twice = 0;
#define ONLY(knack) (a->knacks = KNACK_BIT(KNACK_##knack))
    a->knacks = 0;
    p->boons.rolled[0] = 90;
    assert(knacks_before(p, 0) == 100 && knacks_coins(p, 0, 50) == 50 && knacks_haul(p, 0, 2) == 2);
    ONLY(SPRING);
    assert(knacks_before(p, 0) == 130);
    p->boons.rolled[0] = 0;
    assert(knacks_before(p, 0) == 100);
    ONLY(TWIN);
    for (int k = 0; k < 600; k++)
        twice += knacks_before(p, 0) == 200;
    assert(twice > 60 && twice < 150);
    ONLY(GREED);
    assert(knacks_coins(p, 0, 50) == 60 && knacks_coins(p, 0, 0) == 0);
    ONLY(HARVEST);
    int more = 0;
    for (int k = 0; k < 200; k++)
        more += knacks_haul(p, 0, 2) - 2;
    assert(more > 60 && more < 140);

    *m = (ArenaMob){ .kind = MOB_SLIME, .level = 5, .x = 510, .y = 500, .hp = 900, .max_hp = 900 };
    *mob = (Fighter){ .hp = 900 };
    mob->stats.value[STAT_HP] = 900;
    ONLY(FROST);
    knacks_after(p, 0, 1, false);
    assert(mob->statuses[STATUS_SLOW].frames_left && p->elements.kind[1] != EL_ICE);
    p->elements.pause[0] = 9; // Esőben a jég rögtön reagálna
    knacks_after(p, 0, 1, true);
    assert(p->elements.kind[1] == EL_ICE);
    memset(mob->statuses, 0, sizeof(mob->statuses));
    ONLY(VENOM);
    knacks_after(p, 0, 1, true);
    assert(mob->statuses[STATUS_POISON].frames_left);
    ONLY(SHELL);
    knacks_evade(p, 0);
    assert(hero->statuses[STATUS_GUARD].frames_left);
    a->knacks = 0;
    int hp = mob->hp;
    knacks_struck(p, 0, 1);
    assert(mob->hp == hp);
    ONLY(THORN);
    for (int k = 0; k < 9; k++)
        knacks_struck(p, 0, 1);
    assert(mob->hp < hp);
    memset(mob->statuses, 0, sizeof(mob->statuses));
    ONLY(BURP);
    knacks_drink(p, 0);
    assert(mob->statuses[STATUS_SLOW].frames_left);
#undef ONLY
    memset(in, 0, sizeof(in));
}

static void test_wire(void)
{
    HostPacket a, b;
    memset(&b, 0, sizeof(b));
    for (unsigned i = 0; i < sizeof(a); i++) ((uint8_t *)&a)[i] = rand();
    WirePacket w;
    assert(sizeof(w) <= WIRE_LIMIT);
    for (int part = WIRE_PARTS-1; part >= 0; part--)
    {
        wire_pack(&a, part, &w);
        assert(wire_unpack(&w, &b) && b.sequence == a.sequence);
    }
    // A kitöltő bájtok nem utaznak, ezért mezőnként nézi.
    for (int part = 0; part < WIRE_PARTS; part++)
    {
        WirePacket again;
        wire_pack(&a, part, &w);
        wire_pack(&b, part, &again);
        assert(!memcmp(&w, &again, sizeof(w)));
    }
    assert(!memcmp(&a.players[3], &b.players[3], offsetof(PlayerPacket, attack)) && a.rewards[3].hp == b.rewards[3].hp);
    assert(!memcmp(&a.hall, &b.hall, sizeof(a.hall)) && a.bond == b.bond);
    // Bármelyik bájtja sérül, kimarad.
    for (unsigned i = 0; i < sizeof(w); i++)
    {
        ((uint8_t *)&w)[i] ^= 1 + rand() % 255;
        assert(!wire_unpack(&w, &b));
        wire_pack(&a, WIRE_PARTS - 1, &w);
    }
    w.part = WIRE_PARTS;
    w.sum = wire_sum(&w, offsetof(WirePacket, sum));
    assert(!wire_unpack(&w, &b));
}

int main(void)
{
    world_init();
    nodes_init();
    assert(world_width()==REGION_WIDTH);
    for(int i=0;i<gate_count;i++)
    {
        const Passage *gate=&gates[i];
        int32_t x=gate->tx*FX_ONE+FX_ONE/2, z=gate->tz*FX_ONE+FX_ONE/2;
        assert(world_stream(x,z,WORLD_ALL)==0);
        world_push_out(&x,&z,FX(0.25));
        assert(near_gate(x>>12,z>>12)==&gates[i^1]);
        GroundId ground=world_ground(x>>12,z>>12);
        assert(ground!=GROUND_WATER && ground!=GROUND_LAVA);
        assert(fx_length(x-gate->tx*FX_ONE-FX_ONE/2,z-gate->tz*FX_ONE-FX_ONE/2)<FX(1.2));
    }
    static const struct { int x,z,mood,area; } isles[3]={{100,166,MOOD_GOLD,HARTWOOD},{112,240,MOOD_DESERT,AMBER},{112,280,MOOD_ICE,STORMPEAK}};
    for(int i=0;i<3;i++) {
        int x,z;
        land_from_plan(isles[i].x,isles[i].z,&x,&z);
        assert(mood(x,z)==isles[i].mood && habitat(x,z)==isles[i].area);
    }
    assert(sanctuary(habitat(TAVERN_X,TAVERN_Z)));
    for(int i=0;i<settlement_count;i++)
        assert(sanctuary(habitat(settlements[i].x+settlements[i].w/2-1,settlements[i].z+settlements[i].h/2-1)));
    // A világok közt nincs gyalogút, és a szobák fala is megállít.
    for(int k=0;k<ROOM_COUNT;k++) {
        Area a=area_at(ROOM_LEFT(k)+1,ROOM_NORTH(k)+1);
        int32_t x=(a.x+a.w+3)*FX_ONE,z=(a.z+a.h/2)*FX_ONE;
        world_push_out(&x,&z,FX(0.25));
        assert(x<(a.x+a.w)*FX_ONE);
    }
    int32_t edge_x=REALM_X*FX_ONE-FX(2),edge_z=FX(80);
    world_push_out(&edge_x,&edge_z,FX(0.25));
    assert(edge_x<REALM_X*FX_ONE);
    for(int z=0;z<OUTDOOR_DEPTH;z+=8*17) // Minden tizenhetedik darab
        for(int x=0;x<REGION_WIDTH;x+=8*13)
        {
            assert(!world_stream(x*FX_ONE,z*FX_ONE,WORLD_ALL));
            assert(world_chunk(x/8,z/8));
            for(int j=0;j<8;j++)
                for(int k=0;k<8;k++)
                    assert(world_ground(x+k,z+j)<=GROUND_BRIDGE);
        }
    assert(party_newer(0, 65535) && !party_newer(65535, 0));
    assert(!party_newer(7, 7) && party_newer(10, 7));
    assert(party_smooth(10, 11) == 11 && party_smooth(10, 9) == 9);
    assert(party_smooth(0, 8) == 4 && party_smooth(0, 100) == 100);
    // A két szomszédos csarnok pontjai szabadok, és a feladat körei elérhetők.
    for(int k=0;k<HALL_COUNT;k++)
        for(int goal=GOAL_RUNES;goal<=GOAL_PLATES;goal++)
            for(int i=0;i<HALL_POINTS;i++) {
                int dx,dz;
                hall_point(goal,i,&dx,&dz);
                for(int room=0;delve_room(k,room);room++) {
                    int cx,cz;
                    if(delve_room(k,room)->kind!=DELVE_GOAL) continue;
                    room_place(k,room,&cx,&cz);
                    int32_t x=(cx+dx)*256,z=(cz+dz)*256,a=x,b=z;
                    world_push_out(&a,&b,FX(0.25));
                    assert(fx_length(a-x,b-z)<FX(0.6));
                }
            }
    test_crafts();
    test_camps();
    test_roads();
    test_rare();
    test_two_halls();
    test_far_mate();
    test_trial();
    test_loot();
    test_combat();
    test_shore();
    test_feats();
    test_search();
    test_study();
    test_prizes();
    test_swarm();
    test_knacks();
    test_wire();
    // Három játékos: közös harc, külön jutalom.
    memset(in, 0, sizeof(in));
    begin(42);
    int camp = pack_of(MOB_SPORE, 3);
    for (int i=0;i<3;i++) join(i, CLASS_WARRIOR, ITEM_SWORD, camp_at(camp)->x*16, camp_at(camp)->z*16);
    drawn(20, 180, &in[2].x, &in[2].y); // Messze van
    tick(8);
    for (int kill=0; kill<30; kill++)
    {
        visit(camp,0);
        int xp=v->rewards[0].progress.xp, level=v->rewards[0].progress.level;
        for (int k=0;k<BOSS;k++) if (party.camps.camp[k]==camp) party.enemy[k].hp=0;
        tick(1);
        assert(v->rewards[0].progress.xp!=(uint32_t)xp || v->rewards[0].progress.level!=level);
        assert(v->rewards[0].progress.xp==v->rewards[1].progress.xp);
        party.camps.dead[camp]=party.camps.timer[camp]=0;
    }
    assert(v->rewards[1].kills>=3 && !v->rewards[2].kills && !v->rewards[2].progress.xp);
    for (int i=0;i<2;++i)
        assert(v->rewards[i].drops && item_valid(&v->rewards[i].last_drop));
    in[1].id = 4;
    tick(1);
    assert(!v->rewards[1].kills && !v->rewards[1].drops);
    in[1].class_id = 255;
    tick(1);
    assert(!v->players[1].id);
    // Minden képesség elsüthető, és mind sebez vagy segít.
    PlayerPacket *solo = in;
    for (int n=0;n<content_skill_count;n++)
    {
        const SkillDef *s=&content_skills[n];
        memset(in,0,sizeof(in));
        begin(42);
        join(0,s->class_id,arena_weapon(s->class_id,n%2),0,0);
        assert(in[0].weapon);
        int m=quiet_mob();
        party.bars[0].id[0]=s->id;
        for(int k=0;k<TREE_NODES;k++) if(tree_skill(s->class_id,k)==s) tree_set(&party.books[0],k,1);
        in[0].aim_x=in[0].x; in[0].aim_y=in[0].y;
        party.heroes[0].hp=1;
        int hp=party.enemy[m].hp, mana=party.heroes[0].mana;
        press(0,X_SKILL);
        assert(party.heroes[0].mana<mana && v->rewards[0].cooldown[0] && v->rewards[0].cast==s->id);
        tick(40);
        assert(s->target>=TARGET_SELF || party.enemy[m].hp<hp);
        assert(s->heal_pct==0 || party.heroes[0].hp>1);
    }
    memset(in,0,sizeof(in));
    begin(42);
    join(0,CLASS_MAGE,ITEM_AXE,832,744);
    tick(1);
    assert(!v->players[0].id);
    in[0].weapon = ITEM_STAFF;
    drawn(52, 44, &in[0].x, &in[0].y);
    tick(1);
    int mana = v->rewards[0].mana;
    press(0,X_SKILL); // Nincs célpont: nem fogy a füst
    assert(v->rewards[0].mana==mana && !v->rewards[0].cooldown[0]);
    // A harmadik találat visszhangja minden fegyverrel működik.
    for (int w=ITEM_SWORD;w<=ITEM_MACE;w++)
    {
        int cls = w<=ITEM_AXE ? CLASS_WARRIOR : w<=ITEM_DAGGER ? CLASS_HUNTER :
                  w<=ITEM_WAND ? CLASS_MAGE : CLASS_WARDEN;
        memset(in,0,sizeof(in));
        begin(123+w);
        join(0,cls,w,0,0);
        int m=quiet_mob(), pulses=0, hp=party.enemy[m].hp;
        for (int f=0;f<600;f++)
        {
            in[0].x=v->mobs[m].x; in[0].y=v->mobs[m].y;
            press(0,BASIC);
            pulses+=v->rewards[0].pulse==10;
        }
        assert(pulses>3 && party.enemy[m].hp<hp);
    }
    // Rajzbeli helyről rajzbeli célhoz: melyik átjáróhoz küld.
    static const struct { int16_t x,z,tx,tz,gx,gz; } trips[]={
        {52,44,0,0,94,56}, {134,44,0,0,198,44}, {230,44,0,0,244,43}, // A csillagvizsgálóba, révvel
        // Túlfüstbe a közeli portál visz, onnan haza az, amelyik közelebb ér ki.
        {68,48,348,82,44,85}, {360,72,50,236,451,34}, {68,48,348,242,94,56},
    };
    for(unsigned i=0;i<sizeof(trips)/sizeof(trips[0]);i++) {
        int x,z,tx=OBSERVATORY_X,tz=OBSERVATORY_Z-1,gx,gz;
        land_from_plan(trips[i].x,trips[i].z,&x,&z);
        if(trips[i].tx) land_from_plan(trips[i].tx,trips[i].tz,&tx,&tz);
        land_from_plan(trips[i].gx,trips[i].gz,&gx,&gz);
        const char *name=waypoint(x,z,&tx,&tz);
        if(far(tx,tz,gx,gz)>8*8) printf("%u: %s %d,%d, nem %d,%d\n",i,name,tx,tz,gx,gz);
        assert(far(tx,tz,gx,gz)<=8*8);
    }
    for(int run=0;run<=HALL_COUNT;run++) test_delve(run<HALL_COUNT?run:HALL_COUNT-1,run==HALL_COUNT);
    memset(in,0,sizeof(in));
    // Új fegyverek: hatótáv, harmadik ütés és mellékhatás.
    for(int w=ITEM_SPEAR;w<=ITEM_QUAKE;w++) {
        if(w>ITEM_HAMMER && w<ITEM_RIME) continue;
        int cls=CLASS_WARRIOR;
        while(cls<=CLASS_WARDEN && !class_can_use(content_class(cls),content_item(w))) cls++;
        assert(cls<=CLASS_WARDEN);
        int range=w==ITEM_SPEAR?40:w==ITEM_HAMMER || w>=ITEM_RIME?20:70;
        begin(77+w);
        if(w>=ITEM_RIME) party_welcome(&party,0,&(Carry){.level=20,.class_id=cls,.potions=5});
        solo[0]=(PlayerPacket){.id=1,.class_id=cls,.zone=2,.weapon=w,.x=(ROOM_LEFT(ROOM_MINE)+7)*16,.y=(ROOM_NORTH(ROOM_MINE)+9)*16};
        for(int t=0;t<20;t++) party_tick(&party,solo);
        int e=0; // A Harmadik Műszak csapata
        while(e<CAMP_SLOTS && (party.camps.camp[e]<0 || room_index(camp_at(party.camps.camp[e])->x,camp_at(party.camps.camp[e])->z)!=ROOM_MINE)) e++;
        assert(e<CAMP_SLOTS);
        assert(v->players[0].id && weapon_family(w)<=ITEM_MACE);
        party.enemy[e+1].hp=party.enemy[e+2].hp=0;
        party.enemy[e].stats.value[STAT_HP]=party.enemy[e].hp=v->mobs[e].max_hp=30000;
        party.heroes[0].hp=party.heroes[0].stats.value[STAT_HP]/2;
        party.heroes[0].mana=0;
        party_tick(&party,solo);
        int half=party.heroes[0].hp;
        for(int hit=0;hit<3;hit++) {
            solo[0].x=v->mobs[e].x;
            solo[0].y=v->mobs[e].y+range;
            ++solo[0].attack;
            int before=party.enemy[e].hp;
            for(int t=0;t<14;t++) party_tick(&party,solo); // Odaér a lövedék
            assert(party.enemy[e].hp<before);
            for(int t=0;t<12;t++) { party.enemy[e].statuses[STATUS_STUN]=(StatusEffect){0,2}; party_tick(&party,solo); }
        }
        if(weapon_perk(w)->perk==PERK_BRAND) assert(party.enemy[e].statuses[STATUS_MARK].frames_left);
        if(weapon_perk(w)->perk==PERK_CHILL) assert(party.enemy[e].statuses[STATUS_SLOW].frames_left);
        if(weapon_perk(w)->perk==PERK_DRAIN) assert(party.heroes[0].hp>half && party.heroes[0].mana>=weapon_perk(w)->value);
        if(w==ITEM_ORB) assert(party.heroes[0].mana>=14);
        if(w==ITEM_TOTEM) assert(party.heroes[0].hp>half);
        if(w==ITEM_CHAKRAM) assert(party.enemy[e].statuses[STATUS_POISON].frames_left);
        if(w==ITEM_HAMMER) assert(party.heroes[0].statuses[STATUS_GUARD].frames_left);
    }
    HallView belt={.blow=BLOW_BELT};
    assert(!blow_hits(&belt,0,0,39,0) && blow_hits(&belt,0,0,40,0));
    assert(blow_hits(&belt,0,0,0,88) && !blow_hits(&belt,0,0,0,89));
    // Minden csapásnál van biztos hely, és nem mindenhol az.
    for(int k=0;k<HALL_COUNT;k++) {
        begin(9+k);
        int cx, cz, main=room_of(k,DELVE_MAIN);
        room_place(k,main,&cx,&cz);
        for(int i=0;i<2;i++)
            solo[i]=(PlayerPacket){.id=1+i,.class_id=CLASS_WARRIOR,.zone=2,.weapon=ITEM_SWORD,.x=cx,.y=cz+40};
        party_tick(&party,solo);
        assert(party.area>=0);
        v->live.delve.room=v->live.delve.boss=main+1;
        int seen=0;
        for(int t=0;t<24;t++) {
            v->wave=2;
            v->live.delve.phase=t<8?0:1;
            v->mobs[0]=(ArenaMob){.hp=t<8?300:100,.max_hp=300,.x=cx,.y=cz-40,.kind=hall_boss(k)};
            assert(hall_windup(&party)>30);
            int safe=0,bad=0;
            for(int z=-170;z<=170;z+=10)
                for(int x=-170;x<=170;x+=10)
                    if(blow_hits(&v->hall,0,-40,x,z)) ++bad; else ++safe;
            assert(safe>20 && bad>20);
            seen|=1<<v->hall.blow;
            if(v->hall.blow==BLOW_SOAK) {
                // Egy ember kevés: mindkettőt elüti. Ketten együtt túlélik.
                for(int both=0;both<2;both++) {
                    HallView keep=v->hall;
                    for(int i=0;i<2;i++) party.heroes[i].hp=party.heroes[i].stats.value[STAT_HP]=5000;
                    v->players[0].x=cx+v->hall.spots[0][0]*2; v->players[0].y=cz+v->hall.spots[0][1]*2;
                    v->players[1].x=both?v->players[0].x:cx; v->players[1].y=both?v->players[0].y:cz+100;
                    party.enemy[0].stats.value[STAT_ATTACK]=500; party.enemy[0].level=10;
                    hall_strike(&party);
                    int lost=5000-party.heroes[1].hp;
                    static int alone;
                    if(both) assert(lost<alone/2); else alone=lost;
                    v->hall=keep;
                }
            }
        }
        assert(__builtin_popcount(seen)>=3);
    }
    // Csapat: közös XP-előny, kötelék, felsegítés, bolt és kovács.
    begin(5);
    memset(in,0,sizeof(in));
    for(int i=0;i<2;i++)
        solo[i]=(PlayerPacket){.id=1+i,.class_id=CLASS_WARRIOR,.zone=2,.weapon=ITEM_SWORD,.x=832,.y=744};
    int pack=visit(camp,0);
    solo[1].x=solo[0].x; solo[1].y=solo[0].y;
    party_tick(&party,solo);
    party.enemy[pack].hp=0;
    party_tick(&party,solo);
    assert(v->bond==1 && bond_level(9)==0 && bond_level(10)==1 && bond_level(999)==BOND_LEVELS);
    party.heroes[1].hp=0;
    for(int t=0;t<LIFT_FRAMES+2;t++) { for(int m=0;m<BOSS;m++) party.enemy[m].hp=0; party_tick(&party,solo); }
    assert(party.heroes[1].hp>0 && party.heroes[1].hp<party.heroes[1].stats.value[STAT_HP]/2);
    v->rewards[0].garas=UPGRADE_PRICE(0)+DRINK_PRICE+3;
    int rank=v->rewards[0].rarity;
    if(rank==0) {
        solo[0].action=UPGRADE; ++solo[0].attack; party_tick(&party,solo);
        assert(v->rewards[0].rarity==1 && v->rewards[0].garas<UPGRADE_PRICE(0));
        solo[0].action=BUY_DRINK;
        for(int t=0;t<3;t++) { ++solo[0].attack; party_tick(&party,solo); }
        assert(v->rewards[0].potions==6);
    }
    // Bolt: csak elég garasból és a tárgy szintjétől, egyszeri levonással.
    {
        for(int t=0;t<90;t++) party_tick(&party,solo); // Az eddigi zsákmány előbb átmegy
        Item ware=shop_item(0,5);
        int price=shop_price(&ware),drops=v->rewards[0].drops;
        assert(ware.base_id && price>0);
        solo[0].action=BUY; solo[0].arg=0; solo[0].arg2=5;
        v->rewards[0].progress.level=ware.level;
        v->rewards[0].garas=price-1; ++solo[0].attack; party_tick(&party,solo);
        assert(v->rewards[0].garas==price-1 && v->rewards[0].drops==drops);
        v->rewards[0].garas=price+7; ++solo[0].attack; party_tick(&party,solo); party_tick(&party,solo);
        assert(v->rewards[0].garas==7 && v->rewards[0].drops!=drops && v->rewards[0].last_drop.base_id==ware.base_id);
        v->rewards[0].progress.level=ware.level-1;
        v->rewards[0].garas=price+7; ++solo[0].attack; party_tick(&party,solo);
        assert(v->rewards[0].garas==price+7);
        v->rewards[0].progress.level=ware.level;
        solo[0].action=ADOPT; solo[0].arg=PET_BYTE(1,0);
        v->rewards[0].garas=mount_def(1)->price+5; ++solo[0].attack; party_tick(&party,solo);
        assert(v->rewards[0].garas==5);
        solo[0].action=solo[0].arg=0;
    }
    for(int i=0;i<content_item_count;i++)
        if(content_items[i].slot==SLOT_WEAPON && content_items[i].id>ITEM_MACE)
            assert(weapon_perk(content_items[i].id)->perk && weapon_perk(content_items[i].id)->text);
    puts("A négy játékos hálózati szabálypróbája sikerült.");
}
