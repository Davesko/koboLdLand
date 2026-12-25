// A maffiák: járható utak, béke, harag, segítség, és hogy minden munka elvégezhető.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "baked.h"
#include "camps.h"
#include "content.h"
#include "errands.h"
#include "fx.h"
#include "land.h"
#include "net_party.h"
#include "packs.h"
#include "regions.h"
#include "rests.h"
#include "wages.h"
#include "world.h"

static NetParty party;
static PlayerPacket in[NET_MAX_PLAYERS];
static MafiaView *view = &party.view.live.mafia;

static void ticks(int n) { while (n--) party_tick(&party, in); }

static void act(int action, int arg, int arg2)
{
    in[0].action = action;
    in[0].arg = arg;
    in[0].arg2 = arg2;
    in[0].attack++;
    party_tick(&party, in);
}

static void move(int i, int x, int z)
{
    in[i].x = party.view.players[i].x = x * 16 + 8;
    in[i].y = party.view.players[i].y = z * 16 + 8;
}

static void start(void)
{
    party_init(&party, 4242);
    memset(in, 0, sizeof(in));
    in[0] = (PlayerPacket){ .id = 1, .class_id = CLASS_WARRIOR, .zone = 1, .weapon = ITEM_SWORD };
    party_welcome(&party, 0, &(Carry){ .level = 9 });
    move(0, 2000, 40);
    ticks(5);
}

static void test_routes(void)
{
    assert(baked()->route_count == GANGS);
    int most = 0;
    for (int g = 0; g < GANGS; g++)
    {
        const GangRoute *r = mafia_route(g);
        assert(r->family < FAMILIES && r->count >= 2 && r->length > 200 && r->length < 0x7fff);
        most = r->length > most ? r->length : most;
        int px = 0, pz = 0;
        for (int d = 0; d <= r->length; d += 4)
        {
            int x, z;
            mafia_spot(r, d, &x, &z);
            GroundId ground = world_ground(x, z);
            assert(ground != GROUND_WATER && ground != GROUND_LAVA && !indoor(z));
            assert(!d || (abs(x - px) <= 3 && abs(z - pz) <= 3)); // Nem ugrik
            px = x;
            pz = z;
        }
    }
    assert(!mafia_route(-1) && !mafia_route(GANGS));
    printf("%d banda, a leghosszabb út %d mező\n", GANGS, most / 4);
}

static void meet(int gang)
{
    start();
    int x, z;
    mafia_spot(mafia_route(gang), party.mafia.done[gang], &x, &z);
    move(0, x + 9, z);
    ticks(130);
    assert(view->gang == gang + 1 && view->state == GANG_CALM);
}

static int gang_hp(void)
{
    int n = 0;
    for (int m = view->first; m < view->first + GANG_SIZE; m++)
        n += party.view.mobs[m].hp;
    return n;
}

static void test_peace(void)
{
    for (int g = 0; g < GANGS; g++)
    {
        meet(g);
        int family = mafia_route(g)->family;
        for (int m = view->first; m < view->first + GANG_SIZE; m++)
            assert(mafia_family(party.view.mobs[m].kind) == family && mafia_calm(&party, m));
        // Hiába áll köztük és üt a levegőbe: nem esik bajuk, és nem fordulnak ellene.
        int hp = gang_hp();
        move(0, party.view.mobs[view->first].x / 16, party.view.mobs[view->first].y / 16);
        for (int k = 0; k < 6; k++)
        {
            act(BASIC, 0, 0);
            ticks(40);
        }
        party_blast(&party, 0, in[0].x, in[0].y, 200, 300, 0, 0, 0);
        assert(view->state == GANG_CALM && gang_hp() == hp);
    }
}

// Egy küldetés hívott ellenfele mellettük kap ütést: a banda ettől nem szállhat be,
// mert béke idején ütni ütne, de megütni nem lehetne.
static void test_bystanders(void)
{
    meet(1);
    waves_call(&party, 0, MOB_WOLF, 1);
    assert(party.waves.count == 1);
    int wolf = party.waves.first;
    assert(mob_level(&party.view.mobs[wolf]) == party.view.rewards[0].progress.level);
    for (int k = 0; k < GANG_SIZE; k++)
    {
        party.view.mobs[wolf].x = party.view.mobs[view->first + k].x;
        party.view.mobs[wolf].y = party.view.mobs[view->first + k].y;
        camps_alert(&party, wolf, 0);
        assert(view->state == GANG_CALM && party.minds[view->first + k].state != MOB_HUNT);
    }
}

// Egy régi küldetés hulláma a küldetés szintjén jön, nem a miénken.
static void test_easy_wave(void)
{
    meet(1);
    int mine = party.view.rewards[0].progress.level = 30;
    waves_call(&party, 0, MOB_WOLF, 2 | WAVE_WEAKER(14));
    assert(party.waves.count == 2);
    assert(mob_level(&party.view.mobs[party.waves.first]) == mine - 12);
    assert(WAVE_WEAKER(200) + 7 < WAVE_ELITE);
}

static void test_walk(void)
{
    // Végigkíséri mindet: a párja mindig a közelben van, és halad.
    int all = 0, far = 0;
    for (int g = 0; g < GANGS; g++)
    {
    meet(g);
    int from = party.mafia.done[g], moved = 0, worst = 0;
    for (int s = 0; s < 150; s++)
    {
        const ArenaMob *m = &party.view.mobs[view->first];
        move(0, m->x / 16 + (s & 1 ? 9 : -9), m->y / 16);
        ticks(60);
        party.heroes[0].hp = party.heroes[0].stats.value[STAT_HP];
        assert(view->gang == g + 1);
        int x, z;
        mafia_spot(mafia_route(g), party.mafia.done[g], &x, &z);
        int off = fx_length((m->x / 16 - x) * 16, (m->y / 16 - z) * 16) / 16;
        worst = off > worst ? off : worst;
        moved += abs(party.mafia.done[g] - from);
        from = party.mafia.done[g];
    }
    if (moved / 4 <= 40 || worst >= 12)
        printf("%d. banda: %d mező, %d mezőre az úttól\n", g, moved / 4, worst);
    all += moved / 4 > 40 && worst < 12;
    far = worst > far ? worst : far;
    }
    printf("%d banda halad rendesen, legfeljebb %d mezőre az úttól\n", all, far);
    assert(all == GANGS);
}

static void test_feud(void)
{
    // Mind a tizenkettő: a városban béke van, kint támadnak.
    int calm = 0, angry = 0;
    for (int g = 0; g < GANGS; g++)
    {
        meet(g);
        act(TIES, 1 << mafia_route(g)->family, TIES_KNOWN);
        move(0, party.view.mobs[view->first].x / 16 + 7, party.view.mobs[view->first].y / 16);
        bool safe = sanctuary(habitat(in[0].x / 16, in[0].y / 16));
        for (int k = 0; k < 150 && view->state == GANG_CALM; k++)
        {
            party.heroes[0].hp = party.heroes[0].stats.value[STAT_HP];
            ticks(1);
        }
        assert(safe ? view->state == GANG_CALM : view->state == GANG_FIGHT && view->foes == 1);
        calm += safe;
        angry += !safe;
    }
    printf("Haragban: %d támadott kint, %d békén hagyott menedékben\n", angry, calm);
    assert(angry >= 3);
    // Aki megsérti őket, azt helyben megverik. Ez mindenhol igaz.
    meet(1);
    int serial = view->serial;
    act(TIES, 0, TIES_INSULT);
    assert(view->state == GANG_FIGHT && view->foes == 1 && view->serial != serial);
    // Megverve pihennek, és a hely visszajár a táboroknak.
    for (int m = view->first; m < view->first + GANG_SIZE; m++)
        for (int k = 0; k < 400 && party.view.mobs[m].hp; k++)
        {
            party.heroes[0].hp = party.heroes[0].stats.value[STAT_HP];
            party_harm(&party, 0, m, 900);
        }
    ticks(70);
    assert(view->state == GANG_BEATEN && view->foes == 1 && party.mafia.rest[1] > 200);
    ticks(60 * 9);
    assert(view->gang != 2);
}

static void test_help(void)
{
    meet(1);
    int family = mafia_route(1)->family, slot = -1;
    const ArenaMob *lead = &party.view.mobs[view->first];
    act(TIES, 8 << family, TIES_KNOWN);
    for (int j = 0; j < CAMP_SLOTS && slot < 0; j++)
        if (!party.view.mobs[j].hp && (j < view->first || j >= view->first + GANG_SIZE))
            slot = j;
    assert(slot > 0);
    party_place_mob(&party, slot, MOB_BONES, 20, lead->x + 60, lead->y);
    party.minds[slot].state = MOB_HUNT;
    party.target[slot] = 0;
    int hp = party.view.mobs[slot].hp;
    for (int k = 0; k < 200 && party.view.mobs[slot].hp == hp; k++)
    {
        party.minds[slot].state = MOB_HUNT;
        party.target[slot] = 0;
        ticks(1);
    }
    assert(party.view.mobs[slot].hp < hp);
}

static void test_ties(void)
{
    MafiaTies t = { 0 };
    ties_shift(&t, FAMILY_HAND, 20);
    assert(t.trust[FAMILY_HAND] == 20 && t.trust[ties_rival(FAMILY_HAND)] == -10 && !ties_bits(&t));
    for (int k = 0; k < 40; k++)
        ties_shift(&t, FAMILY_HAND, 20);
    assert(t.trust[FAMILY_HAND] == 100 && t.trust[FAMILY_SPOON] > TRUST_FEUD && ties_bits(&t) == 8 << FAMILY_HAND);
    ties_shift(&t, FAMILY_SOCK, -45);
    assert(t.trust[FAMILY_SOCK] <= TRUST_FEUD && ties_bits(&t) >> FAMILY_SOCK & 1);
    assert(ties_peace_price(&t, FAMILY_SOCK, 10) > 0 && !ties_peace_price(&t, FAMILY_HAND, 10));
    t.guard = 5;
    t.guard_of = FAMILY_SOCK;
    assert(!(ties_bits(&t) >> FAMILY_SOCK & 1));
    // A csomagot vivőre a rivális vadászik.
    MafiaTies c = { .job_of = FAMILY_HAND, .job = { .type = JOB_CARRY, .need = 1 } };
    assert(ties_bits(&c) == 1 << ties_rival(FAMILY_HAND));
    MafiaTies bad;
    memset(&bad, 0xee, sizeof(bad));
    ties_clean(&bad);
    assert(!bad.job.type && !bad.guard && bad.trust[0] >= -100);
}

static void test_jobs(void)
{
    Rng rng;
    rng_init(&rng, 5);
    int kinds[JOBS] = { 0 }, dull = 0, all = 0;
    for (int r = 0; r < rest_count(); r++)
        for (int level = 1; level <= 50; level += 7)
        {
            const Rest *at = rest_at(r);
            Errand e = { 0 };
            all++;
            if (!errand_roll(&rng, at->x, at->z, level, &e))
            {
                dull++;
                continue;
            }
            assert(e.steps >= 3 && e.steps <= 5 && errand_who(&e)[0] && errand_plea(&e)[0]);
            for (int guard = 0; e.theme; guard++)
            {
                assert(guard < 6);
                Job *j = &e.job, copy = *j;
                job_clean(&copy);
                assert(!memcmp(&copy, j, sizeof(copy)) && j->x && !indoor(j->z)); // A mentés sem dobja el
                char text[96];
                job_text(j, text, sizeof(text));
                assert(text[0] && strlen(text) < 60 && errand_line(&e)[0]);
                kinds[j->type]++;
                if (j->type == JOB_HUNT)
                {
                    assert(!mob_peaceful(j->target) && !boss_kind(j->target));
                    for (int k = 1; k < j->need; k++)
                        assert(!job_kill(j, j->target));
                    assert(job_kill(j, j->target) && !job_kill(j, j->target));
                }
                else
                {
                    assert(!job_at(j, j->x + 60, j->z) && job_at(j, j->x, j->z));
                }
                errand_next(&rng, j->x, j->z, level, &e);
            }
            assert(e.finished == 1 && errand_end(&(Errand){ .theme = 1 })[0]);
        }
    printf("%d fogadói kérés, %d hely üres; vadászat %d, szállítás %d, felderítés %d\n", all, dull,
           kinds[JOB_HUNT], kinds[JOB_CARRY], kinds[JOB_SCOUT]);
    assert(!dull && kinds[JOB_HUNT] > 100 && kinds[JOB_CARRY] > 100 && kinds[JOB_SCOUT] > 100);
}

static void test_wages(void)
{
    start();
    NetReward *r = &party.view.rewards[0];
    r->garas = 0;
    int xp = r->progress.xp, level = r->progress.level;
    act(ERRAND, wage_arg(WAGE_STEP, 0), 0);
    assert(r->garas == wage_garas(wage_arg(WAGE_STEP, 0), level) && (r->progress.xp > (uint32_t)xp || r->progress.level > level));
    assert(wage_garas(wage_arg(WAGE_FAMILY, 50), 10) > wage_garas(wage_arg(WAGE_FAMILY, 0), 10));
}

int main(void)
{
    world_init();
    test_routes();
    test_ties();
    test_jobs();
    test_peace();
    test_bystanders();
    test_easy_wave();
    test_walk();
    test_feud();
    test_help();
    test_wages();
    puts("mafia_test: OK");
    return 0;
}
