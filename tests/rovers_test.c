// A vándorló kalandorok: véletlen felbukkanás a ködön túl, harc jutalom nélkül, kidőlés
// és felsegítés, az emlékezetük és a szövegeik.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "baked.h"
#include "content.h"
#include "fates.h"
#include "fx.h"
#include "land.h"
#include "net_party.h"
#include "nodes.h"
#include "packs.h"
#include "regions.h"
#include "rover_text.h"
#include "save.h"
#include "wire.h"
#include "world.h"

static NetParty party;
static PlayerPacket in[NET_MAX_PLAYERS];
static RoverView *const rover = party.view.live.rovers;

static void move(int i, int x, int y)
{
    in[i].x = party.view.players[i].x = x;
    in[i].y = party.view.players[i].y = y;
}

static void start(uint32_t seed, int level, int pace)
{
    party_init(&party, seed);
    memset(in, 0, sizeof(in));
    in[0] = (PlayerPacket){ .id = 1, .class_id = CLASS_WARRIOR, .zone = 1, .weapon = ITEM_SWORD };
    party_welcome(&party, 0, &(Carry){ .level = level });
    party.rovers.pace = pace;
}

static int span(int s) { return fx_span2(rover[s].x, rover[s].y, in[0].x, in[0].y); }

// Egy szabad hely, ahol egy közönséges, többfős tábor van.
static int plain_camp(int level, int from)
{
    for (int c = from; c < camp_count(); c++)
    {
        const Camp *k = camp_at(c);
        if (k->count >= 3 && !k->chief && k->level == level && !mob_peaceful(k->kind) && !giant_kind(k->kind) && mob_social(k->kind)
            && k->z < 1000)
        {
            int x, y;
            bool elite;
            camp_member(c, 0, &x, &y, &elite);
            if (!elite)
                return c;
        }
    }
    assert(0);
    return -1;
}

// Órákat sétál: mikor, hol, kivel fut össze, és mit csinál az illető.
static void test_meetings(void)
{
    int met[ROVERS] = { 0 }, acts[ROVE_ACTS] = { 0 }, total = 0, minutes = 0, least = 99, most = 0, first[4];
    for (int run = 0; run < 4; run++)
    {
        start(100 + run * 77, 8, ROVERS_SOME);
        Rng walk;
        rng_init(&walk, 5 + run);
        int camp = plain_camp(6, 40 + run * 400), here = 0, before[ROVER_SLOTS] = { 0 };
        bool close[ROVER_SLOTS] = { false };
        double x = camp_at(camp)->x * 16, y = camp_at(camp)->z * 16, dx = 1, dy = 0;
        first[run] = 0;
        move(0, x, y);
        party_tick(&party, in);
        assert(party.view.players[0].id && party.view.rewards[0].progress.level == 8);
        for (int t = 0; t < 40 * 3600; t++)
        {
            if (t % 1200 == 0) // Húsz másodpercenként másfelé
            {
                dx = rng_range(&walk, -10, 10) / 10.0;
                dy = rng_range(&walk, -10, 10) / 10.0;
            }
            double nx = x + dx, ny = y + dy;
            if (nx > 600 && ny > 600 && nx < 20000 && ny < 20000 && land_ground((int)nx >> 4, (int)ny >> 4) != GROUND_WATER)
                x = nx, y = ny;
            else
                dx = -dx, dy = -dy;
            move(0, x, y);
            party.heroes[0].hp = party.heroes[0].stats.value[STAT_HP]; // Nem ő a lényeg
            int old[ROVER_SLOTS];
            for (int s = 0; s < ROVER_SLOTS; s++)
                old[s] = rover[s].who ? span(s) : 0;
            rovers_tick(&party);
            party.view.sequence++;
            for (int s = 0; s < ROVER_SLOTS; s++)
            {
                if (!rover[s].who)
                {
                    assert(!before[s] || old[s] > 46 * 16 * 46 * 16); // Csak a ködben tűnik el
                    before[s] = 0;
                    continue;
                }
                assert(rover[s].who <= ROVERS && rover[s].act && rover[s].act < ROVE_ACTS);
                if (!before[s])
                {
                    assert(span(s) > 46 * 16 * 46 * 16); // És ott is jelenik meg
                    close[s] = false;
                }
                before[s] = rover[s].who;
                assert(!indoor(rover[s].y >> 4));
                if (!close[s] && span(s) < 16 * 16 * 16 * 16)
                {
                    close[s] = true;
                    here++;
                    met[rover[s].who - 1]++;
                    acts[rover[s].act]++;
                    if (!first[run])
                        first[run] = t / 60;
                }
            }
            assert(!rover[0].who || rover[0].who != rover[1].who);
        }
        minutes += 40;
        total += here;
        least = here < least ? here : least;
        most = here > most ? here : most;
    }
    int people = 0, kinds = 0;
    for (int i = 0; i < ROVERS; i++)
        people += met[i] > 0;
    for (int a = 0; a < ROVE_ACTS; a++)
        kinds += acts[a] > 0;
    printf("  %d találkozás %d perc alatt (%d-%d / 40 perc), %d ember, %d féle dolog, az első: %d %d %d %d mp\n", total, minutes, least, most,
           people, kinds, first[0], first[1], first[2], first[3]);
    assert(total >= 8 && total <= 80 && people >= 6 && kinds >= 4);
    assert(first[0] != first[1] || first[1] != first[2]);
}

static int alive(int camp)
{
    int n = 0;
    for (int m = 0; m < CAMP_SLOTS; m++)
        n += party.camps.camp[m] == camp && party.view.mobs[m].hp;
    return n;
}

// Magától harcol: öl, de nem ürít ki tábort, és nekem nem jár érte semmi.
static void test_fight(void)
{
    int kills = 0, falls = 0, blows = 0;
    for (int run = 0; run < 24; run++)
    {
        start(900 + run, 8, ROVERS_SOME);
        int camp = plain_camp(6, run * 37);
        const Camp *c = camp_at(camp);
        // Annyira állok, hogy ébren legyenek, de ne vegyenek észre.
        move(0, c->x * 16 + 8 + 17 * 16, c->z * 16 + 8);
        party.rovers.wait = 60000;
        for (int t = 0; t < 30; t++)
            party_tick(&party, in);
        int whole = alive(camp);
        if (whole < 2)
            continue;
        uint32_t xp = party.view.rewards[0].progress.xp;
        int garas = party.view.rewards[0].garas, level = party.view.rewards[0].progress.level;
        uint8_t blow = rover[0].blow, hauls = party.view.craft.seats[0].hauls;
        assert(rovers_put(&party, 0, run % ROVERS, ROVE_FIGHT, c->x * 16 + 70, c->z * 16 + 60, 8));
        party.rovers.mind[0].camp = camp;
        bool fell = false;
        for (int t = 0; t < 60 * 60; t++)
        {
            party_tick(&party, in);
            fell |= rover[0].act == ROVE_DOWN;
            for (int m = 0; m < CAMP_SLOTS; m++)
                assert(party.minds[m].state != MOB_HUNT); // Rám nem haragszanak meg miatta
        }
        blows += rover[0].blow != blow;
        assert(alive(camp) >= 1 && whole - alive(camp) <= 2);
        kills += whole - alive(camp);
        falls += fell;
        assert(party.view.rewards[0].progress.xp == xp && party.view.rewards[0].garas == garas && party.view.rewards[0].progress.level == level);
        assert(party.view.craft.seats[0].hauls == hauls && !party.view.craft.seats[0].body);
    }
    printf("  24 harc: %d ölés, %d kidőlés\n", kills, falls);
    assert(blows >= 18 && kills >= 12 && falls >= 1 && falls <= 14);
}

// Amihez a játékos hozzáért, az az övé: a kalandor nem fejezi be, a jutalom teljes.
static void test_shared(void)
{
    int won = 0;
    for (int run = 0; run < 8; run++)
    {
        start(40 + run, 8, ROVERS_SOME);
        int camp = plain_camp(6, run * 53);
        const Camp *c = camp_at(camp);
        move(0, c->x * 16 + 8 + 17 * 16, c->z * 16 + 8);
        party.rovers.wait = 60000;
        for (int t = 0; t < 30; t++)
            party_tick(&party, in);
        int j = -1;
        for (int m = 0; m < CAMP_SLOTS; m++)
            if (party.camps.camp[m] == camp && party.view.mobs[m].hp)
                j = m;
        if (j < 0)
            continue;
        assert(rovers_put(&party, 0, 0, ROVE_FIGHT, party.view.mobs[j].x + 20, party.view.mobs[j].y, 8));
        party.rovers.mind[0].camp = camp;
        rover[0].foe = j + 1;
        move(0, party.view.mobs[j].x + 60, party.view.mobs[j].y);
        camps_alert(&party, j, 0); // Megütöttem
        for (int t = 0; t < 1200 && !rover[0].aided; t++)
        {
            party.heroes[0].hp = party.heroes[0].stats.value[STAT_HP];
            party.minds[j].blocked = 0;
            party_tick(&party, in);
            assert(party.view.mobs[j].hp);
        }
        for (int t = 0; t < 600; t++)
        {
            party.heroes[0].hp = party.heroes[0].stats.value[STAT_HP];
            party_tick(&party, in);
            for (int m = 0; m < CAMP_SLOTS; m++)
                if (party.camps.camp[m] == camp && party.minds[m].state == MOB_HUNT)
                    assert(party.view.mobs[m].hp);
        }
        if (rover[0].aided != 1 || party.minds[j].state != MOB_HUNT || !party.view.mobs[j].hp)
            continue;
        uint32_t xp = party.view.rewards[0].progress.xp;
        party.enemy[j].hp = 0;
        party_tick(&party, in);
        assert(party.view.rewards[0].progress.xp > xp);
        won++;
    }
    assert(won >= 2);
}

static void act(int arg, int arg2)
{
    in[0].action = ROVER;
    in[0].arg = arg;
    in[0].arg2 = arg2;
    in[0].attack++;
    party_tick(&party, in);
}

static void test_acts(void)
{
    start(7, 8, ROVERS_SOME);
    const Camp *c = camp_at(plain_camp(3, 0));
    int x = c->x * 16 + 8, y = c->z * 16 + 8;
    move(0, x, y);
    party.rovers.wait = 60000;
    party_tick(&party, in);
    rovers_put(&party, 1, 4, ROVE_DOWN, x + 20, y, 8);
    assert(!rover[1].hp);
    act(1 | ROVER_LIFT << 2, rover[1].serial + 1); // Más találkozásé
    assert(rover[1].act == ROVE_DOWN);
    act(0 | ROVER_LIFT << 2, rover[1].serial); // Üres hely
    act(3 | ROVER_LIFT << 2, rover[1].serial); // Nincs ilyen hely
    assert(rover[1].act == ROVE_DOWN);
    act(1 | ROVER_LIFT << 2, rover[1].serial);
    assert(rover[1].act == ROVE_SMOKE && rover[1].hp >= 7);
    // Akit megszólítanak, megáll. Messziről nem lehet.
    rovers_put(&party, 1, 4, ROVE_WALK, x + 20, y, 8);
    act(1 | ROVER_HAIL << 2, rover[1].serial);
    int was = rover[1].x * 65536 + rover[1].y;
    for (int t = 0; t < 300; t++)
        party_tick(&party, in);
    assert(was == rover[1].x * 65536 + rover[1].y);
    act(1 | ROVER_SHOO << 2, rover[1].serial);
    for (int t = 0; t < 600; t++)
        party_tick(&party, in);
    assert(was != rover[1].x * 65536 + rover[1].y);
    rovers_put(&party, 1, 4, ROVE_DOWN, x + 400, y, 8);
    act(1 | ROVER_LIFT << 2, rover[1].serial);
    assert(rover[1].act == ROVE_DOWN);
    // A gazda ki is kapcsolhatja, és aki magától tér magához, nem marad fekve örökké.
    for (int t = 0; t < 310 * 60 && rover[1].act == ROVE_DOWN; t++)
        party_tick(&party, in);
    assert(rover[1].who && rover[1].act != ROVE_DOWN);
    party.rovers.pace = ROVERS_OFF;
    party_tick(&party, in);
    assert(!rover[0].who && !rover[1].who);
}

static void test_memory(void)
{
    RoverTies t = { 0 };
    rover_meet(&t, 3, 9);
    assert(t.tie[3].met == 1 && t.tie[3].deed == DEED_MET && t.tie[3].level == 9);
    rover_deed(&t, 3, DEED_LIFTED);
    assert(t.tie[3].bond > 0 && t.tie[3].deed == DEED_LIFTED);
    rover_deed(&t, 3, DEED_LENT);
    rover_deed(&t, 3, DEED_SMOKED); // A tartozás fontosabb, mint egy cigi
    assert(t.tie[3].deed == DEED_LENT);
    rover_deed(&t, 3, DEED_REPAID);
    assert(t.tie[3].deed == DEED_REPAID);
    rover_meet(&t, 3, 7);
    assert(t.tie[3].level == 9 && t.tie[3].met == 2);
    for (int i = 0; i < 20; i++)
        rover_deed(&t, 3, DEED_LOOTED);
    assert(t.tie[3].bond == -100);
    // A jellemem is számít: a Szív a Szívet bírja, a Zseb és a Csel közül az egyik nem.
    int heart = rover_mood(&t, 0, SOUL_HEART), none = rover_mood(&t, 0, FATES_NEW);
    assert(heart > none && (rover_mood(&t, 0, SOUL_PURSE) < none || rover_mood(&t, 0, SOUL_TRICK) < none));
    // Velem együtt fejlődnek, visszafelé sosem.
    for (int who = 0; who < ROVERS; who++)
        for (int level = 1; level < LEVEL_MAX; level++)
            assert(rover_level(who, level) >= 1 && rover_level(who, level) <= rover_level(who, level + 1) && rover_level(who, level) <= LEVEL_MAX);

    char folder[] = "/tmp/kobXXXXXX", file[64];
    assert(mkdtemp(folder) && save_open(folder));
    static SaveHero h;
    KoboldLook look = look_first();
    save_new(&h, "Proba\0\0", CLASS_MAGE, 0, &look);
    for (int i = 0; i < ROVERS; i++)
        assert(!h.rovers.tie[i].met && !h.rovers.tie[i].bond);
    h.rovers = t;
    h.rovers.tie[5] = (RoverTie){ -128, 3, 99, 200 }; // Sérült
    assert(save_write(0, &h) && save_open(folder));
    const SaveHero *back = save_hero(0);
    assert(!memcmp(&back->rovers.tie[3], &t.tie[3], sizeof(RoverTie)));
    assert(back->rovers.tie[5].bond == -100 && !back->rovers.tie[5].deed && back->rovers.tie[5].level <= LEVEL_MAX);
    save_delete(0);
    snprintf(file, sizeof(file), "rm -rf %s", folder);
    assert(!system(file));
}

static int letters(const char *s)
{
    int n = 0;
    for (; *s; s++)
        n += (*s & 0xc0) != 0x80;
    return n;
}

static void test_people(void)
{
    for (int who = 0; who < ROVERS; who++)
    {
        const RoverDef *d = rover_def(who);
        assert(d->name && letters(d->name) <= 16 && content_class(d->class_id) && d->soul < SOULS);
        for (int other = 0; other < who; other++)
            assert(strcmp(d->name, rover_def(other)->name));
        KoboldLook a = rover_look(who), b = rover_look(who);
        assert(!memcmp(&a, &b, sizeof(a)) && look_breed(&a) == d->breed);
        for (int level = 1; level <= LEVEL_MAX; level += 7)
            assert(content_item(rover_weapon(who, level)) && content_item(rover_armor(who, level, SLOT_BODY))
                   && content_item(rover_weapon(who, level))->min_level <= level);
        for (int tone = 0; tone < TONES; tone++)
            for (int k = 0; k < 2; k++)
                assert(rover_greets(who, tone)->line[k] && letters(rover_greets(who, tone)->line[k]) <= 42);
    }
    assert(!rover_def(-1) && !rover_def(ROVERS));
    for (int deed = DEED_AIDED; deed < DEEDS; deed++)
        for (int n = 0; n < 2; n++)
            for (int k = 0; k < 2; k++)
                assert(rover_recalls(deed, n) && letters(rover_recalls(deed, n)->line[k]) <= 45);
    assert(!rover_recalls(DEED_NONE, 0) && !rover_recalls(DEED_MET, 0));
    for (int a = ROVE_FIGHT; a < ROVE_ACTS; a++)
        for (int n = 0; n < 3; n++)
            assert(rover_busy(a, n) && letters(rover_busy(a, n)) <= 20 && strlen(rover_busy(a, n)) < 32);
    for (int n = 0; n < ROVER_NEWS; n++)
        assert(strstr(rover_news(n)->line[0], "%s") && letters(rover_news(n)->line[0]) <= 32 && letters(rover_news(n)->line[1]) <= 42);
}

int main(void)
{
    world_init();
    nodes_init();
    test_people();
    test_memory();
    test_acts();
    test_fight();
    test_shared();
    test_meetings();
    puts("rovers_test: OK");
}
