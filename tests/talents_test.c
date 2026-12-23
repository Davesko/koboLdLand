// A képességfa szabályai, tartalma és harci hatásai.

#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "journal.h"
#include "nodes.h"
#include "carry.h"
#include "net_party.h"
#include "skill_text.h"
#include "talents.h"
#include "world.h"

static int spent_all(const SkillBook *b) { return tree_spent(b, 0) + tree_spent(b, 1) + tree_spent(b, 2); }

// Az ágat a megadott pontig tölti. b: a választásoknál a jobb oldalit veszi.
static void fill(SkillBook *book, const Progress *p, int branch, int points, bool b)
{
    static const uint8_t order[TREE_SPOTS] = { SPOT_S1, SPOT_P1, SPOT_P2, SPOT_S2, SPOT_A1, SPOT_B1, SPOT_P3,
                                               SPOT_S3, SPOT_P4, SPOT_A2, SPOT_B2, SPOT_P5, SPOT_M };
    for (int k = 0; k < TREE_SPOTS; k++)
    {
        if (tree_twin(order[k]) >= 0 && (tree_twin(order[k]) < order[k]) != b)
            continue;
        while (tree_spent(book, branch) < points && skill_learn(book, p, branch * TREE_SPOTS + order[k]))
            ;
    }
}

static void test_rules(void)
{
    Progress p = { CLASS_MAGE, 30, 0 };
    SkillBook book = { 0 };
    assert(tree_main(&book) < 0 && tree_valid(&book, &p));
    // A 30. szinten pontosan kijön egy teljes ág, előbb nem.
    fill(&book, &p, 0, BRANCH_MAX, false);
    assert(tree_spent(&book, 0) == BRANCH_MAX && tree_rank(&book, SPOT_M) == 1 && tree_main(&book) == 0);
    assert(skill_points_left(&p, &book) == 0 && tree_valid(&book, &p));
    p.level = 29;
    assert(!tree_valid(&book, &p));
    SkillBook early = { 0 };
    fill(&early, &p, 0, BRANCH_MAX, false);
    assert(tree_spent(&early, 0) == 29 && !tree_rank(&early, SPOT_M));

    // 50. szinten a mellékágak 15-nél megállnak, és a nagy képességük zárva marad.
    p.level = 50;
    fill(&book, &p, 1, BRANCH_MAX, true);
    fill(&book, &p, 2, BRANCH_MAX, false);
    assert(tree_spent(&book, 1) == SIDE_MAX && tree_spent(&book, 2) == 5 && skill_points_left(&p, &book) == 0);
    assert(!skill_rank(&book, skill_at(CLASS_MAGE, 5)) && tree_valid(&book, &p));

    // A nagy képesség legkorábban a 15. szinten jön, és kijelöli a fő ágat.
    p.level = 14;
    book = (SkillBook){ 0 };
    fill(&book, &p, 1, 14, false);
    assert(!skill_can_learn(&book, &p, TREE_SPOTS + SPOT_S3) && tree_main(&book) < 0);
    p.level = 15;
    assert(skill_learn(&book, &p, TREE_SPOTS + SPOT_S3) && tree_main(&book) == 1);
    // Elágazás: csak az egyik.
    assert(tree_rank(&book, TREE_SPOTS + SPOT_A1) && !skill_can_learn(&book, &p, TREE_SPOTS + SPOT_B1));
    p.level = 16;
    assert(!skill_can_learn(&book, &p, TREE_SPOTS + SPOT_B1) && !skill_can_learn(&book, &p, -1)
           && !skill_can_learn(&book, &p, TREE_NODES));
    // Akinek 15 pontja van egy ágban, annak az a fő, akkor is, ha a nagy képesség még nincs meg.
    p.level = 50;
    book = (SkillBook){ 0 };
    for (int k = 0; k < 3; k++) skill_learn(&book, &p, SPOT_S1), skill_learn(&book, &p, SPOT_P1), skill_learn(&book, &p, SPOT_P2);
    for (int k = 0; k < 3; k++) skill_learn(&book, &p, SPOT_S2), skill_learn(&book, &p, SPOT_P3);
    while (skill_learn(&book, &p, SPOT_A1)) ;
    while (skill_learn(&book, &p, SPOT_P3)) ;
    assert(tree_main(&book) == 0);
    fill(&book, &p, 1, 14, false);
    assert(!skill_can_learn(&book, &p, TREE_SPOTS + SPOT_S3));

    // Véletlen fák: ami megtanulható, az mindig érvényes, és oda-vissza épségben csomagolódik.
    srand(3);
    for (int n = 0; n < 3000; n++)
    {
        int want[TREE_NODES] = { 0 };
        p = (Progress){ 1 + rand() % 6, 1 + rand() % LEVEL_MAX, 0 };
        book = (SkillBook){ 0 };
        for (int k = 0; k < 400; k++)
        {
            int node = rand() % TREE_NODES;
            want[node] += skill_learn(&book, &p, node);
        }
        for (int k = 0; k < TREE_NODES; k++)
            assert(tree_rank(&book, k) == want[k] && want[k] <= tree_rank_max(k));
        assert(tree_valid(&book, &p) && spent_all(&book) <= p.level);
    }
    // Bármilyen szemét érkezik, nem dől el tőle, és a javított fa érvényes.
    for (int n = 0; n < 20000; n++)
    {
        Carry c = carry_new(1 + rand() % 6, 1 + rand() % LEVEL_MAX);
        for (int k = 0; k < SKILL_NODES; k++) c.rank[k] = rand();
        for (int k = 0; k < SKILL_SLOTS; k++) c.bar[k] = rand();
        carry_clean(&c, c.class_id);
        memcpy(book.rank, c.rank, sizeof(book.rank));
        assert(tree_valid(&book, &(Progress){ c.class_id, c.level, 0 }));
    }
    // A régi fa (helyenként 1-5 rang) pontjai visszajárnak.
    Carry old = carry_new(CLASS_WARRIOR, 20);
    static const uint8_t ranks[SKILL_NODES] = { 5, 2, 1, 1, 1, 0, 1, 0, 0 };
    memcpy(old.rank, ranks, sizeof(ranks));
    carry_clean(&old, CLASS_WARRIOR);
    memcpy(book.rank, old.rank, sizeof(book.rank));
    assert(old.level == 20 && spent_all(&book) == 3 && old.bar[0] && old.bar[2]);
}

static void test_content(void)
{
    assert(content_talent_count == 6 * SKILL_BRANCHES * 10);
    int masters[TALENT_COUNT] = { 0 }, longest = 0;
    for (int cls = 1; cls <= 6; cls++)
    {
        int auras = 0;
        for (int node = 0; node < TREE_NODES; node++)
        {
            const Talent *t = talent_at(cls, node);
            const SkillDef *s = tree_skill(cls, node);
            assert(!t != !s);
            if (s)
            {
                assert(s->level == tree_gate(node) + 1);
                char lesson[LESSON_SIZE];
                skill_lesson(s, 3, 999, lesson, sizeof(lesson));
                assert(strlen(lesson) < LESSON_SIZE - 1 && strchr(lesson, '.') && !strncmp(skill_sort(s), "Els", 3));
                continue;
            }
            assert(t->class_id == cls && t->branch == node / TREE_SPOTS && t->spot == node % TREE_SPOTS);
            char text[160];
            const SkillDef *on = talent_skill(t);
            talent_text(t, tree_rank_max(node), on ? on->name : NULL, text, sizeof(text));
            assert(talent_lesson(t)[0]);
            assert(text[0] && !strstr(text, "(null)") && !strstr(text, "%d"));
            if ((int)strlen(text) > longest) longest = strlen(text);
            assert((t->spot == SPOT_M) == (t->effect >= TALENT_M_RUSH));
            if (t->effect >= TALENT_M_RUSH) masters[t->effect]++;
            auras += t->effect >= TALENT_AURA_ATTACK && t->effect <= TALENT_AURA_SMOKE;
            // Olyan képességet erősít, amin van mit.
            if (t->effect == TALENT_TIME) assert(on->status != STATUS_NONE);
            if (t->effect == TALENT_SKILL)
                assert(on->damage_pct || on->heal_pct || on->status == STATUS_POISON || on->status == STATUS_REGEN);
        }
        assert(auras == 1);
    }
    for (int k = TALENT_M_RUSH; k < TALENT_COUNT; k++)
        assert(masters[k] == 1); // Minden ágé más
    assert(longest < 128);       // Ekkora a képernyő szövege
}

// Becslés: a feltételes hatások annyit érnek, amennyi ideig egy átlagos harcban élnek.
static double worth(const Talent *t, bool tough)
{
    switch (t->effect)
    {
        case TALENT_ATTACK: case TALENT_AURA_ATTACK: return tough ? 0 : 1;
        case TALENT_CRIT: return tough ? 0 : .5;
        case TALENT_SKILL: return tough ? 0 : .25;
        case TALENT_COOL: case TALENT_TIME: case TALENT_COMBO: return tough ? 0 : .2;
        case TALENT_SINGLE: case TALENT_AREA: case TALENT_VERSUS: case TALENT_HEAVY: return tough ? 0 : .35;
        case TALENT_EXECUTE: return tough ? 0 : .45;
        case TALENT_BASIC: case TALENT_OPENER: return tough ? 0 : .3;
        case TALENT_THIRD: case TALENT_COST: case TALENT_SMOKE: return tough ? 0 : .2;
        case TALENT_CRIT_MANA: case TALENT_KILL_MANA: case TALENT_AURA_SMOKE: return tough ? 0 : .8;
        case TALENT_LIFE: case TALENT_AURA_GUARD: return tough ? 1 : 0;
        case TALENT_ARMOR: return tough ? .4 : 0;
        case TALENT_HEAVY_GUARD: return tough ? .4 : 0;
        case TALENT_LOW_GUARD: case TALENT_HEALING: return tough ? .2 : 0;
        case TALENT_DODGE_HEAL: case TALENT_KILL_HEAL: case TALENT_CRIT_HEAL: case TALENT_AURA_LIFE: return tough ? 1 : 0;
        case TALENT_DODGE_SLOW: return tough ? .1 : 0;
    }
    return 0;
}

static void test_strength(void)
{
    double least = 9, most = 0, sum = 0;
    for (int n = 0; n < 6 * 3 * 2 * 2; n++)
    {
        Progress p = { 1 + n / 12, LEVEL_MAX, 0 };
        SkillBook book = { 0 };
        int best = n / 4 % 3, side = (best + 1 + n / 2 % 2) % 3;
        fill(&book, &p, best, BRANCH_MAX, n % 2);
        fill(&book, &p, side, SIDE_MAX, n % 2);
        fill(&book, &p, 3 - best - side, 5, false);
        assert(!skill_points_left(&p, &book));
        double hit = 12, live = 0; // A mesterfok kb. ennyit ér
        for (int node = 0; node < TREE_NODES; node++)
        {
            const Talent *t = talent_at(p.class_id, node);
            if (!t) continue;
            hit += tree_rank(&book, node) * t->value * worth(t, false);
            live += tree_rank(&book, node) * t->value * worth(t, true);
        }
        double all = (1 + hit / 100) * (1 + live / 100);
        sum += all / 72;
        if (all < least) least = all;
        if (all > most) most = all;
    }
    printf("Becsült erő passzívokkal: %.2f-%.2f-szoros, átlag %.2f\n", least, most, sum);
    assert(least > 1.3 && most < 1.75 && sum > 1.4 && sum < 1.55);
}

// --- Harc --------------------------------------------------------------------

static NetParty party;
static HostPacket *v;
static PlayerPacket in[NET_MAX_PLAYERS];

static void tick(int n) { while (n--) party_tick(&party, in); }

static void place(int j, int x, int y)
{
    party_add_mob(&party, j, MOB_SLIME, 20, x, y);
    party.enemy[j].stats.value[STAT_HP] = party.enemy[j].hp = 9000;
    party.enemy[j].stats.value[STAT_CRIT] = 0;
    v->mobs[j].x = x; v->mobs[j].y = y;
    v->mobs[j].hp = v->mobs[j].max_hp = 9000;
}

static int arena_x, arena_y;

// Egy ág teljesen, a gombokon a három képessége.
static void begin(int cls, int branch, int count)
{
    memset(in, 0, sizeof(in));
    party_init(&party, 7);
    v = &party.view;
    Carry c = carry_new(cls, 30);
    Progress p = { cls, 30, 0 };
    SkillBook book = { 0 };
    fill(&book, &p, branch, BRANCH_MAX, false);
    memcpy(c.rank, book.rank, sizeof(c.rank));
    for (int k = 0; k < SKILL_TIERS; k++)
        c.bar[k] = skill_at(cls, branch * SKILL_TIERS + k)->id;
    for (int i = 0; i < count; i++)
    {
        party_welcome(&party, i, &c);
        in[i] = (PlayerPacket){ .id = i + 1, .class_id = cls, .weapon = arena_weapon(cls, 0), .zone = 1,
                                .x = 70 * 16 + i * 8, .y = 47 * 16 };
    }
    tick(1);
    assert(v->players[0].id && tree_rank(&party.books[0], branch * TREE_SPOTS + SPOT_M));
    for (int j = 0; j < MOB_COUNT; j++) party_remove_mob(&party, j);
    arena_x = in[0].x;
    arena_y = in[0].y + 16;
}

// Egy ütés a harci függvényeken át, a repülési idő nélkül.
static Hit struck(int j, const SkillDef *s, int power, bool third, bool crit)
{
    int before = party.enemy[j].hp;
    talents_before(&party, 0, j, s, power);
    talents_after(&party, 0, j, s, power, third, crit, party_blast);
    return (Hit){ before - party.enemy[j].hp, crit };
}

static void test_masters(void)
{
    Fighter *hero = &party.heroes[0];
    // Pusztítás: halál után hamarabb tölt.
    begin(CLASS_WARRIOR, 0, 1);
    place(0, arena_x, arena_y);
    struck(0, NULL, 80, false, false);
    party.bars[0].cooldown[2] = 1000;
    party.enemy[0].hp = 0;
    tick(1);
    assert(party.bars[0].cooldown[2] <= 1000 - 180 && !party.talents.by[0]);
    // Pajzs: egyszer nem hal meg, másodszor igen.
    begin(CLASS_WARRIOR, 1, 1);
    hero->hp = 0;
    tick(1);
    assert(hero->hp > hero->stats.value[STAT_HP] / 4);
    hero->hp = 0;
    tick(1);
    assert(hero->hp == 0);
    // Hadikürt: a csapatra adott képesség gyógyít, és a hatás a társra is jut.
    begin(CLASS_WARRIOR, 2, 2);
    hero->hp = party.heroes[1].hp = 100;
    talents_cast(&party, 0, 1, content_skill(SKILL_BATTLE_CRY));
    assert(hero->hp > 100 && party.heroes[1].hp > 100);
    tick(60);
    assert(party.heroes[1].statuses[STATUS_ATTACK_UP].value >= 6);
    // Íjászat: a kritikus átpattan.
    begin(CLASS_HUNTER, 0, 1);
    place(0, arena_x, arena_y); place(1, arena_x + 40, arena_y);
    struck(0, NULL, 80, false, false);
    assert(party.enemy[1].hp == 9000);
    struck(0, NULL, 80, false, true);
    assert(party.enemy[1].hp < 9000 && party.enemy[0].hp == 9000);
    // Csapdák: lassítottra biztos kritikus, utána visszaáll az esély.
    begin(CLASS_HUNTER, 1, 1);
    place(0, arena_x, arena_y);
    int crit = hero->stats.value[STAT_CRIT];
    fighter_add_status(&party.enemy[0], STATUS_SLOW, 30, 100);
    talents_before(&party, 0, 0, NULL, 80);
    assert(hero->stats.value[STAT_CRIT] == 1000);
    talents_after(&party, 0, 0, NULL, 80, false, true, party_blast);
    assert(hero->stats.value[STAT_CRIT] == crit);
    // Vadászat: a jel megmarad.
    begin(CLASS_HUNTER, 2, 1);
    assert(talents_keep(&party, 0));
    // Tűz: aki mérgezve hal meg, felrobban és továbbadja.
    begin(CLASS_MAGE, 0, 1);
    place(0, arena_x, arena_y); place(1, arena_x + 30, arena_y);
    struck(0, NULL, 80, false, false);
    fighter_add_status(&party.enemy[0], STATUS_POISON, 5, 500);
    tick(1);
    party.enemy[0].hp = 0;
    tick(1);
    assert(party.enemy[1].hp < 9000 && party.enemy[1].statuses[STATUS_POISON].frames_left);
    // Jég: a lassított megfagy, de csak időnként.
    begin(CLASS_MAGE, 1, 1);
    place(0, arena_x, arena_y);
    fighter_add_status(&party.enemy[0], STATUS_SLOW, 30, 900);
    struck(0, content_skill(SKILL_ICE_LANCE), 130, false, false);
    assert(party.enemy[0].statuses[STATUS_STUN].frames_left == 60 && party.talents.hero[0].freeze);
    // Arkán: minden harmadik ingyen van.
    begin(CLASS_MAGE, 2, 1);
    for (int n = 1; n <= 3; n++)
    {
        const SkillDef *s = content_skill(SKILL_VORTEX);
        int cost = skill_mana_cost(s, hero);
        hero->mana = hero->stats.value[STAT_MANA] - cost;
        party.bars[0].cooldown[2] = 1000;
        talents_cast(&party, 0, 2, s);
        assert((hero->mana == hero->stats.value[STAT_MANA]) == (n == 3));
        assert((party.bars[0].cooldown[2] <= 500) == (n == 3));
    }
    // Vihar: a harmadik ütés villáma a körülállókat is éri.
    begin(CLASS_SHAMAN, 0, 1);
    place(0, arena_x, arena_y); place(1, arena_x + 40, arena_y);
    struck(0, NULL, 80, true, false);
    assert(party.enemy[0].hp < 9000 && party.enemy[1].hp < 9000);
    // Víz: a társ is kap belőle.
    begin(CLASS_SHAMAN, 1, 2);
    hero->hp = party.heroes[1].hp = 50;
    talents_cast(&party, 0, 0, content_skill(SKILL_HEAL));
    assert(hero->hp > 50 && party.heroes[1].hp > 50);
    // Ősök: később újra üt.
    begin(CLASS_SHAMAN, 2, 1);
    place(0, arena_x, arena_y);
    struck(0, content_skill(SKILL_FIRE_TOTEM), 60, false, false);
    assert(party.enemy[0].hp == 9000);
    tick(46);
    assert(party.enemy[0].hp < 9000);
    // Méreg: gyógyít, mp-enként egyszer.
    begin(CLASS_ROGUE, 0, 1);
    place(0, arena_x, arena_y);
    fighter_add_status(&party.enemy[0], STATUS_POISON, 1, 900);
    hero->hp = 100;
    struck(0, NULL, 80, false, false);
    int hp = hero->hp;
    assert(hp > 100);
    struck(0, NULL, 80, false, false);
    assert(hero->hp == hp);
    // Árnyék: szép kitérés után kritikus.
    begin(CLASS_ROGUE, 1, 1);
    place(0, arena_x, arena_y);
    party_event(&party, 0, EVENT_DODGE);
    talents_before(&party, 0, 0, NULL, 80);
    assert(hero->stats.value[STAT_CRIT] == 1000);
    talents_after(&party, 0, 0, NULL, 80, false, false, party_blast);
    // Pengék: fél élet alatt erősebb.
    begin(CLASS_ROGUE, 2, 1);
    place(0, arena_x, arena_y);
    int calm = talents_before(&party, 0, 0, NULL, 80);
    hero->hp = 10;
    assert(talents_before(&party, 0, 0, NULL, 80) == calm + 30);
    // Rúna: a nagy ütés megjelöl.
    begin(CLASS_WARDEN, 0, 1);
    place(0, arena_x, arena_y);
    struck(0, NULL, 80, false, false);
    assert(!party.enemy[0].statuses[STATUS_MARK].frames_left);
    struck(0, NULL, 220, false, false);
    assert(party.enemy[0].statuses[STATUS_MARK].value == 25);
    // Bástya: aki megüti, visszakapja.
    begin(CLASS_WARDEN, 1, 1);
    tick(1);
    place(0, arena_x, arena_y);
    hero->hp -= 20;
    talents_tick(&party, party_blast);
    assert(party.enemy[0].hp < 9000);
    // Föld: a nagy ütés kábít.
    begin(CLASS_WARDEN, 2, 1);
    place(0, arena_x, arena_y); place(1, arena_x + 30, arena_y);
    struck(0, NULL, 220, false, false);
    assert(party.enemy[1].statuses[STATUS_STUN].frames_left && party.talents.hero[0].quake);
}

static void press(int action)
{
    in[0].action = action;
    ++in[0].attack;
    tick(1);
}

// A gazdán át, ahogy a játékban: tanulás, gombok, erősebb jellemzők, újraosztás.
static void test_host(void)
{
    begin(CLASS_WARRIOR, 1, 1);
    Fighter *hero = &party.heroes[0];
    int full = hero->stats.value[STAT_HP];
    press(RESPEC);
    int bare = hero->stats.value[STAT_HP];
    assert(bare < full && !v->rewards[0].bar[0] && !spent_all(&party.books[0]));
    press(LEARN + TREE_SPOTS + SPOT_P1);
    assert(!spent_all(&party.books[0])); // Előbb egy pont kell az ágba
    press(LEARN + TREE_SPOTS + SPOT_S1);
    assert(v->rewards[0].bar[0] == SKILL_SHIELD_BASH);
    press(LEARN + TREE_SPOTS + SPOT_P1);
    assert(hero->stats.value[STAT_HP] == bare + bare * 2 / 100 && !v->rewards[0].bar[1]);
    press(LEARN + SPOT_S1);
    press(EQUIP + 3 * SKILL_NODES + 0);
    assert(v->rewards[0].bar[3] == SKILL_HEAVY_STRIKE);
    // Minden teljes ág ezernyi véletlen gombnyomást kibír valódi harcban.
    for (int n = 0; n < 18; n++)
    {
        begin(1 + n / 3, n % 3, 2);
        place(0, arena_x, arena_y); place(1, arena_x + 30, arena_y); place(2, arena_x - 30, arena_y);
        int dealt = 0;
        for (int f = 0; f < 1500; f++)
        {
            static const uint8_t moves[] = { BASIC, X_SKILL, Y_SKILL, L_SKILL, HEAVY, PERFECT, EVADE };
            in[0].aim_x = arena_x; in[0].aim_y = arena_y;
            if (f % 7 == 0) press(moves[rand() % sizeof(moves)]);
            else tick(1);
            for (int j = 0; j < 3; j++)
                dealt += party.enemy[j].hp > 0 && party.enemy[j].hp < 9000;
            for (int k = 0; k < 2; k++)
            {
                const Fighter *h = &party.heroes[k];
                assert(h->hp >= 0 && h->hp <= h->stats.value[STAT_HP] && h->mana >= 0
                       && h->mana <= h->stats.value[STAT_MANA] && h->stats.value[STAT_CRIT] <= CRIT_MAX);
            }
        }
        assert(dealt);
    }
}

int main(void)
{
    world_init();
    nodes_init();
    journal_init();
    test_rules();
    test_content();
    test_strength();
    test_masters();
    test_host();
    printf("A képességfa próbája sikerült (%d passzív hely, 18 mesterfok).\n", content_talent_count);
    return 0;
}
