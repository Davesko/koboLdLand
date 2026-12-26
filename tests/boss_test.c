// A Bányarém szabályainak próbája és a nehézség mérése gépi játékosokkal.
#include "journal.h"
#include "nodes.h"
#include "net_party.h"
#include "sing.h"
#include "sfx.h"
#include "world.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void sfx_play(SfxId id, int32_t distance) { (void)id; (void)distance; }
void sfx_sing(int beat) { (void)beat; }

static NetParty party;
static PlayerPacket in[NET_MAX_PLAYERS];
static HostPacket *const v = &party.view;
static BossView *const b = &party.view.boss;

// Olyan felszerelés, mint a játék kezdetén: vegyes ritkaság, közönséges fegyver.
static void join(int i, int cls, int x, int y)
{
    Stats gear = { 0 };
    Rng rng;
    rng_init(&rng, 5 + i);
    for (int slot = SLOT_OFFHAND; slot < SLOT_COUNT; slot++)
        for (int k = 0; k < content_item_count; k++)
            if ((int)content_items[k].slot == slot
                && class_can_use(content_class(cls), &content_items[k]))
            {
                Item item;
                item_make(&rng, content_items[k].id, (slot + cls) % 5, 10, &item);
                item_add_stats(&item, &gear);
                break;
            }
    in[i] = (PlayerPacket){ .id = i + 1, .class_id = cls, .zone = 2,
                            .weapon = arena_weapon(cls, 0), .x = x, .y = y };
    for (int k = 0; k < STAT_COUNT; k++)
        in[i].gear[k] = gear.value[k];
}

static void begin(int players, const int *classes, int seed)
{
    memset(in, 0, sizeof(in));
    party_init(&party, seed);
    for (int i = 0; i < players; i++)
        party_welcome(&party, i, &(Carry){ .level = 10, .potions = 5, .garas = 30 });
    for (int i = 0; i < players; i++)
        join(i, classes[i], BOSS_HOME_X - 24 + 24 * i, BOSS_HOME_Y + 70);
}

static void tick(void)
{
    party_tick(&party, in);
}

static void press(int i, int action)
{
    in[i].action = action;
    in[i].attack++;
}

static void wait_for(int state, int attack)
{
    for (int f = 0; f < 6000; f++)
    {
        if (b->state == state && b->attack == attack)
            return;
        for (int i = 0; i < NET_MAX_PLAYERS; i++)
            party.heroes[i].hp = party.heroes[i].stats.value[STAT_HP];
        tick();
    }
    assert(!"Nem jött el a várt állapot");
}

static void test_rules(void)
{
    // Aki messze van, azt nem bántja. Aki közel megy, arra felébred.
    begin(1, (int[]){ CLASS_WARRIOR }, 1);
    in[0].y = 744;
    for (int f = 0; f < 600; f++)
        tick();
    assert(b->state == BOSS_SLEEP && v->mobs[BOSS].hp == v->mobs[BOSS].max_hp);
    in[0].y = BOSS_HOME_Y + 30;
    wait_for(BOSS_WINDUP, ATTACK_YELLOW);

    // Aki áll, azt eltalálja.
    int hp = party.heroes[0].hp;
    while (b->state == BOSS_WINDUP)
        tick();
    assert(party.heroes[0].hp < hp && !b->dodged[0]);

    // Az időzített gurulás kitér, és füstöt ad.
    wait_for(BOSS_WINDUP, ATTACK_YELLOW);
    while (b->timer > 8)
        tick();
    hp = party.heroes[0].hp;
    party.heroes[0].mana = 0;
    press(0, EVADE);
    while (b->state == BOSS_WINDUP)
        tick();
    assert(party.heroes[0].hp == hp && b->dodged[0] == 1 && party.heroes[0].mana > 0);

    // A pirost a gurulás nem oldja meg, a képesség félbeszakítja.
    wait_for(BOSS_WINDUP, ATTACK_RED);
    while (b->timer > 8)
        tick();
    hp = party.heroes[0].hp;
    press(0, EVADE);
    while (b->state == BOSS_WINDUP)
        tick();
    assert(party.heroes[0].hp < hp);
    wait_for(BOSS_WINDUP, ATTACK_RED);
    party.heroes[0].mana = party.heroes[0].stats.value[STAT_MANA];
    in[0].x = v->mobs[BOSS].x;
    in[0].y = v->mobs[BOSS].y;
    int poise = b->poise;
    press(0, X_SKILL);
    tick();
    assert(b->state != BOSS_WINDUP && (b->poise < poise || b->state == BOSS_DOWN));

    // Elég ütéstől megtörik a tartása, és ilyenkor jobban sebezhető.
    wait_for(BOSS_CHASE, ATTACK_NONE);
    b->poise = 1;
    boss_struck(&party, 0, false);
    assert(b->state == BOSS_DOWN && b->broken);
    assert(party.enemy[BOSS].statuses[STATUS_GUARD].value < 0);
    wait_for(BOSS_CHASE, ATTACK_NONE);
    assert(b->poise == BOSS_POISE && party.enemy[BOSS].statuses[STATUS_GUARD].value > 0);

    // Fél élet alatt jön a csille. Kit talál el, ha mindketten a sínen állnak?
    party.enemy[BOSS].hp = v->mobs[BOSS].hp = v->mobs[BOSS].max_hp / 2;
    for (int f = 0; f < 3000 && !b->cart; f++)
    {
        party.heroes[0].hp = party.heroes[0].stats.value[STAT_HP];
        tick();
    }
    assert(b->phase == 2 && b->cart);
    in[0].x = BOSS_HOME_X + 60;
    in[0].y = BOSS_HOME_Y + 40;
    while (b->cart > CART_RUN)
        tick();
    v->mobs[BOSS].x = BOSS_HOME_X;
    v->mobs[BOSS].y = BOSS_HOME_Y + 40;
    poise = b->state == BOSS_DOWN ? BOSS_POISE + 1 : b->poise;
    int broken = b->broken;
    while (b->cart)
        tick();
    assert(b->poise < poise || b->broken != broken);

    // Ha mindenki elfut, teli élettel újrakezdi.
    in[0].y = BOSS_HOME_Y + 840;
    tick();
    assert(b->state != BOSS_SLEEP);
    for (int f = 0; f < 200; f++)
        tick();
    assert(b->state == BOSS_SLEEP && v->mobs[BOSS].hp == v->mobs[BOSS].max_hp);

    // Hárman a piroshoz két különböző játékos kell.
    begin(3, (int[]){ CLASS_HUNTER, CLASS_HUNTER, CLASS_MAGE }, 3);
    wait_for(BOSS_WINDUP, ATTACK_RED);
    for (int i = 0; i < 3; i++)
    {
        in[i].x = v->mobs[BOSS].x + 10;
        in[i].y = v->mobs[BOSS].y;
        party.heroes[i].mana = party.heroes[i].stats.value[STAT_MANA];
    }
    assert(b->need == 2);
    press(0, X_SKILL);
    tick();
    assert(b->state == BOSS_WINDUP && b->need == 1);
    press(0, Y_SKILL);
    for (int f = 0; f < 12; f++)
        tick();
    assert(b->state == BOSS_WINDUP && b->need == 1);
    press(1, X_SKILL);
    tick();
    assert(b->state != BOSS_WINDUP);

    // A lila ütés megoszlik, ha összeállnak, és kiüti azt, aki egyedül kapja.
    for (int together = 0; together < 2; together++)
    {
        wait_for(BOSS_WINDUP, ATTACK_PURPLE);
        int alone = b->target;
        for (int i = 0; i < 3; i++)
        {
            in[i].x = v->mobs[BOSS].x + (together || i == alone ? 20 : 120);
            in[i].y = v->mobs[BOSS].y;
            party.heroes[i].hp = party.heroes[i].stats.value[STAT_HP];
        }
        while (b->state == BOSS_WINDUP)
            tick();
        for (int i = 0; i < 3; i++)
            assert(together ? party.heroes[i].hp > 0 : (party.heroes[i].hp == 0) == (i == alone));
    }

    // A győzelem mindenkinek egy fegyverfokozat, és később újraéled.
    party.enemy[BOSS].hp = 1;
    party.enemy[BOSS].statuses[STATUS_POISON] = (StatusEffect){ 50, 61 };
    for (int f = 0; f < 70; f++)
        tick();
    assert(!v->mobs[BOSS].hp && !b->cart);
    for (int f = 0; f < 32 * COMBAT_FPS; f++)
        tick();
    assert(v->mobs[BOSS].hp && v->mobs[BOSS].hp <= v->mobs[BOSS].max_hp);
}

// --- Gépi játékosok a nehézség méréséhez ---------------------------------

enum { RUNS = 30 };

typedef struct
{
    int skill_pct; // Az előjelek ekkora részére reagál jól
    int last_landed;
    bool good;
    int rolling; // Hátralévő képkockák a gurulásból
} Bot;

static void go(int i, int x, int y, int speed)
{
    in[i].x += abs(x - in[i].x) <= speed ? x - in[i].x : x > in[i].x ? speed : -speed;
    in[i].y += abs(y - in[i].y) <= speed ? y - in[i].y : y > in[i].y ? speed : -speed;
    if (in[i].y < 8)
        in[i].y = 8;
}

static void play(int i, Bot *bot, int frame)
{
    const ArenaMob *m = &v->mobs[BOSS];
    const Fighter *hero = &party.heroes[i];
    if (!fighter_alive(hero))
        return;
    if (bot->rolling)
    {
        bot->rolling--;
        go(i, in[i].x + (in[i].x < BOSS_HOME_X ? 9 : -9), in[i].y, 2);
        return;
    }
    int id = b->landed * 8 + b->attack;
    if (id != bot->last_landed)
    {
        bot->last_landed = id;
        bot->good = rand() % 100 < bot->skill_pct;
    }
    if (hero->hp * 2 < hero->stats.value[STAT_HP] && v->rewards[i].potions
        && !v->rewards[i].potion_wait)
    {
        press(i, DRINK);
        return;
    }
    if (b->state == BOSS_WINDUP && bot->good)
    {
        // Ha a sebezhetetlenség még töltődik, korábban indul, és kigurul a körből.
        if (b->attack == ATTACK_YELLOW && b->timer == (party.dodge[i] > 6 ? 15 : 9))
        {
            press(i, EVADE);
            bot->rolling = 20;
            return;
        }
        if (b->attack == ATTACK_PURPLE)
        {
            go(i, b->mark_x, b->mark_y, 1);
            return;
        }
    }
    int cart = b->cart && b->cart < CART_RUN ? boss_cart_y(b->cart) : -99;
    if (abs(cart - in[i].y) < 24 && abs(in[i].x - BOSS_HOME_X) < 20 && rand() % 100 < bot->skill_pct)
    {
        press(i, EVADE);
        return;
    }
    int reach = in[i].weapon == ITEM_BOW || in[i].weapon == ITEM_STAFF || in[i].weapon == ITEM_WAND
                    ? 88 : 20;
    if (abs(m->x - in[i].x) + abs(m->y - in[i].y) > reach && frame % 4)
        go(i, m->x, m->y, 1);
    if (frame % 5 != i)
        return;
    // Képességet a pirosra tartogat, ha ügyes. Különben sorban elsüti őket.
    bool red = b->state == BOSS_WINDUP && b->attack == ATTACK_RED;
    in[i].aim_x = m->x;
    in[i].aim_y = m->y;
    in[i].lock = BOSS + 1;
    if ((red && bot->good) || b->state == BOSS_DOWN || rand() % 100 < 4)
        press(i, X_SKILL + rand() % 4);
    else if (party.since[i] >= HOLD_FRAMES)
        press(i, rand() % 100 < bot->skill_pct ? PERFECT : HEAVY);
}

// Ennyi harcot nyer a harmincból.
static int fight(int players, const int *classes, int pct, int *seconds)
{
    int wins = 0;
    *seconds = 0;
    for (int run = 0; run < RUNS; run++)
    {
        Bot bots[NET_MAX_PLAYERS];
        for (int i = 0; i < NET_MAX_PLAYERS; i++)
            bots[i] = (Bot){ pct, -1, false, 0 };
        begin(players, classes, 100 + run);
        srand(run);
        for (int f = 0; f < 300 && b->state == BOSS_SLEEP; f++)
        {
            for (int i = 0; i < players; i++)
                in[i].y = BOSS_HOME_Y + 60;
            tick();
        }
        int f = 0;
        for (; f < 60 * 60 * 8 && v->mobs[BOSS].hp && b->state != BOSS_SLEEP; f++)
        {
            for (int i = 0; i < players; i++)
                play(i, &bots[i], f);
            tick();
        }
        if (!v->mobs[BOSS].hp)
        {
            wins++;
            *seconds += f / 60;
        }
    }
    return wins;
}

static void measure(int players, const int *classes, const char *name)
{
    printf("%-22s", name);
    for (int pct = 30; pct <= 90; pct += 30)
    {
        int seconds, wins = fight(players, classes, pct, &seconds);
        printf("  %3d%% / %3d mp", wins * 100 / RUNS, wins ? seconds / wins : 0);
    }
    puts("");
}

// Ketten sokáig nehezebb volt, mint egyedül. Közepes ügyességgel legyen esélyük, de ne ingyen.
static void test_pairs(void)
{
    static const int pairs[][2] = { { CLASS_WARRIOR, CLASS_MAGE }, { CLASS_HUNTER, CLASS_ROGUE }, { CLASS_MAGE, CLASS_MAGE } };
    for (int i = 0; i < 3; i++)
    {
        int seconds, wins = fight(2, pairs[i], 60, &seconds);
        printf("Páros %d: %d győzelem\n", i, wins);
        assert(wins >= RUNS / 3);
    }
    int seconds, solo = fight(1, pairs[0], 60, &seconds);
    assert(fight(2, pairs[0], 60, &seconds) >= solo * 3 / 4);
}

// Paraméter nélkül a szabályokat próbálja, számmal az annyiadik csapatot méri.
// A harmadik szakaszban ennyi képkocka alatt fut le ötven sárga ütés jelzése és szünete.
static int pace(int work, int seed)
{
    begin(2, (const int[]){ CLASS_WARRIOR, CLASS_MAGE }, seed);
    for (int f = 0; f < 6000 && b->state == BOSS_SLEEP; f++)
    {
        in[0].y = BOSS_HOME_Y + 20;
        tick();
    }
    int hits = b->landed, frames = 0;
    for (; frames < 40000 && (uint8_t)(b->landed - hits) < 50; frames++)
    {
        party.enemy[BOSS].hp = v->mobs[BOSS].hp = v->mobs[BOSS].max_hp / 5;
        for (int i = 0; i < 2; i++)
            party.heroes[i].hp = party.heroes[i].stats.value[STAT_HP];
        in[1].work = work == WORK_SING_BAD && frames % 200 < 100 ? WORK_NONE : work;
        in[0].x = v->mobs[BOSS].x + 20;
        in[0].y = v->mobs[BOSS].y;
        party.brain.red_wait = party.brain.purple_wait = 900;
        tick();
    }
    return frames;
}

static void test_song(void)
{
    int plain = 0, sung = 0, bad = 0; // Egy harc hossza szór, ezért hatot mér
    for (int seed = 10; seed < 16; seed++)
    {
        plain += pace(WORK_NONE, seed);
        sung += pace(WORK_SING, seed);
        bad += pace(WORK_SING_BAD, seed);
    }
    printf("Ének nélkül %d, énekkel %d, rontva %d képkocka\n", plain, sung, bad);
    assert(sung > plain * 11 / 10 && bad < plain * 19 / 20);

    // A dal: a harmadik szakasz előtt nem kezdhető el.
    BossView boss = { .state = BOSS_CHASE, .phase = 2 };
    sing_update(&boss, true);
    assert(!sing_offered());
    boss.phase = 3;
    sing_update(&boss, true);
    assert(sing_offered());
    sing_start();
    assert(sing_shown() && !sing_offered() && sing_work() == WORK_NONE);
    // Végig pontosan, a hibahatár két szélén: nem romlik el, és a hangja sem szakad meg.
    for (int f = 1, heard = 0; f < SING_LEAD + 96 * SING_BEAT; f++)
    {
        sing_update(&boss, true);
        int beat = (f - SING_LEAD + SING_BEAT / 2) / SING_BEAT, late = beat & 1 ? SING_WINDOW - 1 : 1 - SING_WINDOW;
        if (f >= SING_LEAD - SING_WINDOW && sing_note(beat) && f == SING_LEAD + beat * SING_BEAT + late)
            sing_tap(), heard++;
        assert(sing_shown() && !sing_faults() && (!heard || sing_work() == WORK_SING));
    }
    // Abbahagyni baj nélkül lehet, a hallgatás viszont rontás.
    assert(sing_close() && sing_work() == WORK_NONE);
    sing_update(&boss, true);
    sing_start();
    int frames = 0, shame = 0;
    for (; sing_shown() && frames < 1000; frames++)
        sing_update(&boss, true);
    assert(frames < SING_LEAD + 5 * SING_BEAT && sing_work() == WORK_SING_BAD && !sing_offered());
    for (frames = 0; !sing_offered() && frames < 1000; frames++)
    {
        shame += sing_work() == WORK_SING_BAD;
        sing_update(&boss, true);
    }
    assert(shame >= 30 && frames > 300 && frames < 1000);
    // Aki összevissza bök, az is elrontja. A harc végén magától bezárul.
    sing_start();
    for (int f = 0; f < 200; f++)
    {
        sing_update(&boss, true);
        if (f % 5 == 0)
            sing_tap();
    }
    assert(!sing_shown());
}

int main(int argc, char **argv)
{
    world_init();
    nodes_init();
    static const struct { int count, classes[NET_MAX_PLAYERS]; const char *name; } teams[] = {
        { 1, { CLASS_WARRIOR }, "Harcos" },
        { 1, { CLASS_HUNTER }, "Vadász" },
        { 1, { CLASS_MAGE }, "Mágus" },
        { 1, { CLASS_SHAMAN }, "Sámán" },
        { 1, { CLASS_ROGUE }, "Árnyékpenge" },
        { 1, { CLASS_WARDEN }, "Rúnavár" },
        { 2, { CLASS_WARRIOR, CLASS_MAGE }, "Harcos+Mágus" },
        { 3, { CLASS_WARRIOR, CLASS_HUNTER, CLASS_SHAMAN }, "Harcos+Vadász+Sámán" },
        { 3, { CLASS_ROGUE, CLASS_WARDEN, CLASS_MAGE }, "Árnyék+Rúna+Mágus" },
        { 4, { CLASS_WARRIOR, CLASS_HUNTER, CLASS_MAGE, CLASS_SHAMAN }, "Négyen" },
    };
    if (argc > 1)
    {
        // Győzelem és harcidő, ha a jelzések 30, 60 és 90%-ára reagálnak jól.
        int t = atoi(argv[1]);
        if (t >= 0 && t < (int)(sizeof(teams) / sizeof(teams[0])))
            measure(teams[t].count, teams[t].classes, teams[t].name);
        return 0;
    }
    test_rules();
    test_song();
    test_pairs();
    puts("A Bányarém próbája sikerült.");
}
