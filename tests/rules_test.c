// A játékszabályok tesztje. Futtatás: make test

#include <stdio.h>
#include <string.h>

#include "combat.h"
#include "content.h"
#include "loot.h"
#include "rng.h"
#include "skills.h"
#include "stats.h"

static int failures;

#define CHECK(cond) \
    do { if (!(cond)) { failures++; printf("HIBA %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static void test_content(void)
{
    int weights = 0;
    for (int i = 0; i < content_rarity_count; i++)
    {
        CHECK(content_rarities[i].id == i); // A sorrend itt számít
        CHECK(content_rarities[i].affixes <= ITEM_AFFIX_MAX);
        weights += content_rarities[i].weight;
    }
    CHECK(weights == 1000);

    for (int i = 0; i < content_class_count; i++)
        CHECK(content_classes[i].id > 0 && content_classes[i].id <= 255);
    for (int i = 0; i < content_affix_count; i++)
    {
        CHECK(content_affixes[i].id > 0 && content_affixes[i].id <= 65535);
        CHECK(content_affixes[i].min >= 1 && content_affixes[i].min <= content_affixes[i].max);
        CHECK(scale_by_level(content_affixes[i].max, LEVEL_MAX) <= 65535);
    }
    for (int i = 0; i < content_item_count; i++)
    {
        const ItemDef *item = &content_items[i];
        CHECK(item->id > 0 && item->id <= 65535);
        CHECK(item->attack > 0 || item->armor > 0);
        CHECK(content_item(item->id) == item);
        int users = 0;
        for (int c = 0; c < content_class_count; c++)
            users += class_can_use(&content_classes[c], item);
        CHECK(users > 0);
    }
    for (int i = 0; i < content_mob_count; i++)
    {
        const MobDef *mob = &content_mobs[i];
        CHECK(mob->id > 0 && content_rarity(mob->min_rarity));
        CHECK(mob->min_level >= 1 && mob->min_level <= mob->max_level && mob->max_level <= LEVEL_MAX);
    }
    CHECK(!content_item(0) && !content_item(9999));
}

static void test_rng(void)
{
    Rng a, b;
    rng_init(&a, 42);
    rng_init(&b, 42);
    int seen[6] = { 0 };
    for (int i = 0; i < 60000; i++)
    {
        int x = rng_range(&a, 1, 6);
        CHECK(x == rng_range(&b, 1, 6));
        CHECK(x >= 1 && x <= 6);
        seen[x - 1]++;
    }
    for (int i = 0; i < 6; i++)
        CHECK(seen[i] > 9500 && seen[i] < 10500);

    rng_init(&a, 0);
    CHECK(rng_next(&a) != 0);
}

static void test_xp(void)
{
    Progress p;
    progress_init(&p, CLASS_WARRIOR);
    CHECK(progress_add_xp(&p, xp_to_next(1) - 1) == 0 && p.level == 1);
    CHECK(progress_add_xp(&p, 1) == 1 && p.level == 2 && p.xp == 0);
    CHECK(progress_add_xp(&p, xp_to_next(2) + xp_to_next(3) + 7) == 2 && p.level == 4 && p.xp == 7);
    progress_add_xp(&p, 0xFFFFFFFF);
    CHECK(p.level == LEVEL_MAX && p.xp == 0 && progress_skill_points(&p) == LEVEL_MAX);
    CHECK(progress_add_xp(&p, 1000) == 0 && p.xp == 0);

    const MobDef *slime = content_mob(MOB_SLIME);
    CHECK(xp_for_kill(slime, 1, 1) * 10 == xp_to_next(1));
    CHECK(xp_for_kill(slime, 5, 8) == xp_for_kill(slime, 5, 5));
    CHECK(xp_for_kill(slime, 5, 9) < xp_for_kill(slime, 5, 8));
    CHECK(xp_for_kill(slime, 1, 20) == 0);
    CHECK(xp_for_kill(slime, 5, 3) > xp_for_kill(slime, 5, 5));
}

static void test_loot(void)
{
    Rng rng;
    rng_init(&rng, 7);
    // Minden új, nem egyedi darab ténylegesen kisorsolható a saját kasztjának.
    bool seen[ITEM_SUN_SHIELD+1]={0};
    for(int c=0;c<content_class_count;c++)
        for(int i=0;i<5000;i++)
        {
            Item sample;
            CHECK(loot_roll(&rng,content_mob(MOB_MINE_BRUTE),30,content_classes[c].id,&sample));
            CHECK(!item_unique(sample.base_id) && sample.base_id<=ITEM_SUN_SHIELD);
            if(sample.base_id<=ITEM_SUN_SHIELD) seen[sample.base_id]=true;
        }
    for(int i=ITEM_BRASS_HEAD;i<=ITEM_SUN_SHIELD;i++) CHECK(seen[i]!=item_unique(i));
    rng_init(&rng,7);
    const MobDef *wolf = content_mob(MOB_WOLF);
    const MobDef *boss = content_mob(MOB_MINE_BRUTE);

    for (int c = 0; c < content_class_count; c++)
    {
        const ClassDef *cls = &content_classes[c];
        int drops = 0, rarity[5] = { 0 }, slots[SLOT_COUNT] = { 0 };
        for (int i = 0; i < 100000; i++)
        {
            Item item;
            if (!loot_roll(&rng, wolf, 10, cls->id, &item))
            {
                CHECK(item.base_id == 0);
                continue;
            }
            drops++;
            rarity[item.rarity]++;
            slots[content_item(item.base_id)->slot]++;
            CHECK(item_valid(&item));
            CHECK(class_can_use(cls, content_item(item.base_id)));
            for (int a = 0; a < ITEM_AFFIX_MAX; a++)
                for (int b = a + 1; b < ITEM_AFFIX_MAX; b++)
                    CHECK(item.affixes[a].id == 0 || item.affixes[a].id != item.affixes[b].id);
        }
        CHECK(drops > (wolf->drop_pct - 1) * 1000 && drops < (wolf->drop_pct + 1) * 1000);
        CHECK(rarity[RARITY_COMMON] > drops * 58 / 100 && rarity[RARITY_COMMON] < drops * 62 / 100);
        CHECK(rarity[RARITY_LEGENDARY] > 0);
        for (int s = 0; s < SLOT_COUNT; s++)
            CHECK(slots[s] > drops / 10); // 8 hely, mind kb. 12,5%
    }

    for (int i = 0; i < 1000; i++)
    {
        Item item;
        CHECK(loot_roll(&rng, boss, 10, CLASS_MAGE, &item) && item.rarity >= RARITY_RARE);
        CHECK(loot_roll(&rng, boss, 1, CLASS_MAGE, &item) && content_item(item.base_id)->min_level == 1);
    }

    // Hibás vagy ismeretlen tárgy nem adhat semmit.
    Item bad;
    item_make(&rng, ITEM_SWORD, RARITY_RARE, 5, &bad);
    CHECK(item_valid(&bad));
    bad.base_id = 9999;
    Stats stats;
    memset(&stats, 0, sizeof(stats));
    item_add_stats(&bad, &stats);
    CHECK(!item_valid(&bad) && stats.value[STAT_ATTACK] == 0);
    item_make(&rng, ITEM_SWORD, RARITY_RARE, 0, &bad);
    CHECK(bad.base_id == 0);
}

// Szintjéhez illő, adott ritkaságú felszerelés.
static void gear_up(Rng *rng, const ClassDef *cls, int level, int rarity, Stats *gear)
{
    memset(gear, 0, sizeof(*gear));
    for (int s = 0; s < SLOT_COUNT; s++)
        for (int i = 0; i < content_item_count; i++)
        {
            const ItemDef *def = &content_items[i];
            if ((int)def->slot != s || def->min_level > level || !class_can_use(cls, def))
                continue;
            Item item;
            item_make(rng, def->id, rarity, level, &item);
            item_add_stats(&item, gear);
            break;
        }
}

static int hits_to_kill(Rng *rng, const Stats *from, int level, const Stats *to)
{
    int total = 0;
    for (int fight = 0; fight < 200; fight++)
        for (int hp = to->value[STAT_HP]; hp > 0; total++)
            hp -= roll_hit(rng, from, level, to, 100).damage;
    return total / 200;
}

static void test_balance(void)
{
    static const int levels[] = { 1, 10, 25, 50 };
    Rng rng;
    rng_init(&rng, 99);
    const MobDef *wolf = content_mob(MOB_WOLF);

    printf("Farkas ellen, azonos szinten (utes a gyozelemig / a halalig):\n");
    printf("%-8s %5s  %-12s %-12s\n", "Kaszt", "Szint", "Kozonseges", "Legendas");
    for (int c = 0; c < content_class_count; c++)
        for (int l = 0; l < 4; l++)
        {
            int level = levels[l], win[2], lose[2];
            Progress p = { content_classes[c].id, level, 0 };
            Stats mob;
            stats_for_mob(wolf, level, &mob);
            for (int r = 0; r < 2; r++)
            {
                Stats gear, me;
                gear_up(&rng, &content_classes[c], level, r ? RARITY_LEGENDARY : RARITY_COMMON, &gear);
                stats_for_player(&p, &gear, &me);
                win[r] = hits_to_kill(&rng, &me, level, &mob);
                lose[r] = hits_to_kill(&rng, &mob, level, &me);
            }
            printf("%-8s %5d  %3d / %-6d %3d / %-6d\n", content_classes[c].name, level,
                   win[0], lose[0], win[1], lose[1]);
            CHECK(win[0] >= 2 && win[0] <= 7);
            CHECK(lose[0] >= win[0] * 2);              // Egyedül is nyerhető
            CHECK(win[1] <= win[0] && lose[1] > lose[0]); // A jobb loot tényleg jobb
        }
}

static void test_skill_content(void)
{
    for (int c = 0; c < content_class_count; c++)
    {
        int count = 0, starting = 0;
        for (int i = 0; i < content_skill_count; i++)
            if (content_skills[i].class_id == content_classes[c].id)
            {
                count++;
                starting += content_skills[i].level == 1;
                CHECK(skill_at(content_classes[c].id, skill_node(&content_skills[i])) == &content_skills[i]);
            }
        CHECK(count == SKILL_NODES && starting == SKILL_BRANCHES);
    }
    for (int i = 0; i < content_skill_count; i++)
    {
        const SkillDef *s = &content_skills[i];
        CHECK(s->id > 0 && s->id <= 65535 && content_class(s->class_id));
        CHECK(s->level >= 1 && s->level <= LEVEL_MAX);
        CHECK(s->cooldown > 0 && s->cooldown * COMBAT_FPS / 10 <= 65535);
        CHECK(s->mana_pct > 0 && s->mana_pct <= 100);
        CHECK(s->damage_pct || s->heal_pct || s->status != STATUS_NONE);
        CHECK((s->status == STATUS_NONE) == (s->status_time == 0));
        // Ellenséget nem gyógyítunk, társat nem sebzünk.
        CHECK(s->target >= TARGET_SELF ? s->damage_pct == 0 : s->heal_pct == 0);
        CHECK(s->status != STATUS_SLOW || s->status_value < 100);
        CHECK(s->status != STATUS_GUARD || s->status_value < 100);
        CHECK(s->status != STATUS_MARK || s->status_value <= 30);
        CHECK(s->branch >= 0 && s->branch < SKILL_BRANCHES && s->tier >= 0 && s->tier < SKILL_TIERS);
        CHECK((s->combo == STATUS_NONE) == (s->combo_pct == 0)
              && (s->combo == STATUS_NONE || s->combo != s->status));
        // Az a hatás, amelyre ráépül, elérhető ugyanannál a kasztnál.
        if (s->combo != STATUS_NONE)
        {
            bool found = false;
            for (int j = 0; j < content_skill_count; j++)
                found |= content_skills[j].class_id == s->class_id && content_skills[j].status == s->combo;
            CHECK(found);
        }
        // A másodpercenkénti hatás csak egész másodpercekkel pontos.
        if (s->status == STATUS_POISON || s->status == STATUS_REGEN)
            CHECK(s->status_time % 10 == 0);
        // Kábítani ne lehessen folyamatosan, a legmagasabb rangon sem.
        if (s->status == STATUS_STUN)
            CHECK(s->status_time * 14 / 10 * 3 < s->cooldown);
    }
}

static void make_fighter(Rng *rng, int class_id, int level, int rarity, Fighter *out)
{
    Progress p = { class_id, level, 0 };
    Stats gear, stats;
    gear_up(rng, content_class(class_id), level, rarity, &gear);
    stats_for_player(&p, &gear, &stats);
    fighter_init(out, &stats, level);
}

static void run_frames(Fighter *f, int frames)
{
    while (frames-- > 0)
        fighter_update(f);
}

static void test_skills(void)
{
    Rng rng;
    rng_init(&rng, 5);
    Progress p = { CLASS_WARRIOR, 1, 0 };
    SkillBar bar = { 0 };
    SkillBook book = { 0 };

    // Képességfa: a részletes próbája a talents_test.c-ben van
    enum { FIRST = SPOT_S1, SECOND = SPOT_S2, OTHER = TREE_SPOTS + SPOT_S1 };
    // 1. szinten egy pont jár, és a kezdő kobold ezzel egy képességet kap
    skill_defaults(&book, &bar, &p);
    CHECK(bar.id[0] && !bar.id[1] && skill_points_left(&p, &book) == 0);
    bar = (SkillBar){ 0 };
    book = (SkillBook){ 0 };
    CHECK(!skill_learn(&book, &p, SECOND) && !skill_learn(&book, &p, -1) && !skill_learn(&book, &p, TREE_NODES));
    CHECK(skill_learn(&book, &p, FIRST) && skill_points_left(&p, &book) == 0);
    CHECK(!skill_learn(&book, &p, FIRST));
    p.level = 50;
    CHECK(skill_learn(&book, &p, FIRST) && skill_learn(&book, &p, FIRST) && !skill_learn(&book, &p, FIRST));
    CHECK(skill_rank(&book, skill_at(CLASS_WARRIOR, 0)) == 3 && skill_points_left(&p, &book) == 47);

    // Gombok
    int cls = CLASS_WARRIOR;
    CHECK(skillbar_equip(&bar, &book, cls, 0, SKILL_HEAVY_STRIKE));
    CHECK(!skillbar_equip(&bar, &book, cls, 1, SKILL_SHIELD_BASH)); // Nincs megtanulva
    CHECK(!skillbar_equip(&bar, &book, cls, 1, SKILL_FIREBALL));    // Más kaszté
    CHECK(!skillbar_equip(&bar, &book, cls, 4, SKILL_HEAVY_STRIKE) && !skillbar_equip(&bar, &book, cls, 1, 999));
    CHECK(skill_learn(&book, &p, OTHER) && skillbar_equip(&bar, &book, cls, 1, SKILL_SHIELD_BASH));
    CHECK(skillbar_equip(&bar, &book, cls, 0, SKILL_SHIELD_BASH)); // Helyet cserélnek
    CHECK(bar.id[0] == SKILL_SHIELD_BASH && bar.id[1] == SKILL_HEAVY_STRIKE);
    bar = (SkillBar){ { SKILL_HEAVY_STRIKE }, { 0 } };
    p.level = 10;
    SkillBar start;
    skill_defaults(&book, &start, &p);
    for (int i = 0; i < SKILL_BRANCHES; i++)
        CHECK(start.id[i]);
    CHECK(skill_points_left(&p, &book) == 7);

    // Mana és töltési idő
    Fighter me, mob;
    make_fighter(&rng, CLASS_WARRIOR, 10, RARITY_COMMON, &me);
    int mana = me.mana, cost = skill_mana_cost(content_skill(SKILL_HEAVY_STRIKE), &me);
    CHECK(skill_start(&bar, 1, &me) == SKILL_EMPTY);
    CHECK(cost > 0 && skill_start(&bar, 0, &me) == SKILL_OK && me.mana == mana - cost);
    CHECK(skill_start(&bar, 0, &me) == SKILL_COOLDOWN && me.mana == mana - cost);
    CHECK(!skillbar_equip(&bar, &book, cls, 0, 0));
    for (int i = 0; i < 239; i++)
        skillbar_update(&bar);
    CHECK(skill_start(&bar, 0, &me) == SKILL_COOLDOWN);
    skillbar_update(&bar);
    me.mana = 0;
    CHECK(skill_start(&bar, 0, &me) == SKILL_NO_MANA);
    run_frames(&me, 60 * 60);
    CHECK(me.mana == me.stats.value[STAT_MANA]);

    // Kábítás és lassítás
    Stats mob_stats;
    stats_for_mob(content_mob(MOB_MINE_BRUTE), 10, &mob_stats);
    fighter_init(&mob, &mob_stats, 10);
    SkillEffect e = skill_apply(&rng, content_skill(SKILL_SHIELD_BASH), 1, &me, &mob);
    CHECK(e.hit.damage > 0 && mob.hp == mob_stats.value[STAT_HP] - e.hit.damage);
    CHECK(!fighter_can_act(&mob) && fighter_speed_pct(&mob) == 0);
    run_frames(&mob, 89);
    CHECK(!fighter_can_act(&mob));
    run_frames(&mob, 1);
    CHECK(fighter_can_act(&mob) && fighter_speed_pct(&mob) == 100);
    skill_apply(&rng, content_skill(SKILL_FROST_NOVA), 1, &me, &mob);
    CHECK(fighter_speed_pct(&mob) == 40);

    // Erősítés: a gyengébb nem írja felül
    int attack = fighter_attack(&me);
    skill_apply(&rng, content_skill(SKILL_BATTLE_CRY), 1, &me, &me);
    CHECK(fighter_attack(&me) == attack * 120 / 100);
    fighter_add_status(&me, STATUS_ATTACK_UP, 5, 9999);
    CHECK(fighter_attack(&me) == attack * 120 / 100);
    run_frames(&me, 600);
    CHECK(fighter_attack(&me) == attack);

    // Bélyeg: mindenkitől többet kap
    long plain = 0, marked = 0;
    for (int i = 0; i < 4000; i++)
    {
        fighter_init(&mob, &mob_stats, 10);
        plain += fighter_hit(&rng, &me, &mob, 100).damage;
        fighter_init(&mob, &mob_stats, 10);
        fighter_add_status(&mob, STATUS_MARK, 30, 60);
        marked += fighter_hit(&rng, &me, &mob, 100).damage;
    }
    CHECK(marked > plain * 5 / 4 && marked < plain * 7 / 5);

    // Mérgezés: hat ütem, és ölhet is
    fighter_init(&mob, &mob_stats, 10);
    fighter_add_status(&mob, STATUS_POISON, 10, 360);
    run_frames(&mob, 1000);
    CHECK(mob.hp == mob_stats.value[STAT_HP] - 60);
    mob.hp = 5;
    fighter_add_status(&mob, STATUS_POISON, 10, 360);
    run_frames(&mob, 60);
    CHECK(!fighter_alive(&mob) && mob.hp == 0);
    CHECK(fighter_heal(&mob, 100) == 0 && !fighter_alive(&mob));
    e = skill_apply(&rng, content_skill(SKILL_HEAVY_STRIKE), 1, &me, &mob);
    CHECK(e.hit.damage == 0);

    // Gyógyítás: nem mehet a maximum fölé, és a rang számít
    Fighter shaman;
    make_fighter(&rng, CLASS_SHAMAN, 10, RARITY_COMMON, &shaman);
    me.hp = me.stats.value[STAT_HP] - 1;
    CHECK(skill_apply(&rng, content_skill(SKILL_HEAL), 1, &shaman, &me).healed == 1);
    me.hp = 1;
    int low = skill_apply(&rng, content_skill(SKILL_HEAL), 1, &shaman, &me).healed;
    me.hp = 1;
    CHECK(skill_apply(&rng, content_skill(SKILL_HEAL), 5, &shaman, &me).healed > low);

    // Védelem: átlagosan 40%-kal kevesebb sebzés
    long normal = 0, guarded = 0;
    for (int i = 0; i < 5000; i++)
    {
        fighter_init(&mob, &mob_stats, 10);
        normal += fighter_hit(&rng, &me, &mob, 100).damage;
        fighter_init(&mob, &mob_stats, 10);
        fighter_add_status(&mob, STATUS_GUARD, 40, 60);
        guarded += fighter_hit(&rng, &me, &mob, 100).damage;
    }
    CHECK(guarded * 100 / normal >= 57 && guarded * 100 / normal <= 62);
}

// Harc a Bányarémmel. A játékos 0,67 mp-enként, a mob 1,5 mp-enként üt, és ha
// használ képességeket, mindig az elsőt süti el, amelyik kész. Mozgás nincs.
// A harc hosszát adja vissza tizedmásodpercben, a maradék életet %-ban.
static int boss_fight(Rng *rng, int class_id, bool use_skills, int *hp_pct)
{
    enum { FIGHTS = 100 };
    long frames = 0, hp_sum = 0;
    for (int n = 0; n < FIGHTS; n++)
    {
        Fighter me, mob;
        Stats mob_stats;
        SkillBar bar = { 0 };
        make_fighter(rng, class_id, 10, RARITY_FINE, &me);
        stats_for_mob(content_mob(MOB_MINE_BRUTE), 10, &mob_stats);
        fighter_init(&mob, &mob_stats, 10);
        // 10 pontból ennyi telik: a fő ág két képessége és a másik kettő eleje
        static const uint8_t known[SKILL_SLOTS] = { 0, 1, 3, 6 };
        for (int k = 0; k < SKILL_SLOTS; k++)
            bar.id[k] = skill_at(class_id, known[k])->id;

        int t = 0;
        for (; fighter_alive(&me) && fighter_alive(&mob) && t < 60 * 300; t++)
        {
            if (t % 40 == 0)
            {
                int slot = use_skills ? 0 : SKILL_SLOTS;
                for (; slot < SKILL_SLOTS; slot++)
                {
                    const SkillDef *s = content_skill(bar.id[slot]);
                    bool heals = s->heal_pct || s->status == STATUS_REGEN;
                    if (heals && me.hp * 10 > me.stats.value[STAT_HP] * 6)
                        continue;
                    if (skill_start(&bar, slot, &me) != SKILL_OK)
                        continue;
                    skill_apply(rng, s, 1, &me, s->target >= TARGET_SELF ? &me : &mob);
                    break;
                }
                if (slot == SKILL_SLOTS)
                    fighter_hit(rng, &me, &mob, 100);
            }
            if (t % 90 == 45 && fighter_can_act(&mob))
                fighter_hit(rng, &mob, &me, 100);
            fighter_update(&me);
            fighter_update(&mob);
            skillbar_update(&bar);
        }
        frames += t;
        hp_sum += me.hp * 100 / me.stats.value[STAT_HP];
    }
    *hp_pct = hp_sum / FIGHTS;
    return frames / FIGHTS / 6;
}

static void test_skill_balance(void)
{
    Rng rng;
    rng_init(&rng, 123);
    int fastest = 1 << 30, slowest = 0;
    printf("\nBanyarem ellen egyedul, 10. szinten, jo felszerelessel (mp / maradek elet):\n");
    printf("%-8s %-14s %-14s\n", "Kaszt", "Alaptamadas", "Kepessegekkel");
    for (int c = 0; c < content_class_count; c++)
    {
        int plain_hp, skill_hp;
        int plain = boss_fight(&rng, content_classes[c].id, false, &plain_hp);
        int skills = boss_fight(&rng, content_classes[c].id, true, &skill_hp);
        printf("%-8s %3d.%d / %3d%%   %3d.%d / %3d%%\n", content_classes[c].name,
               plain / 10, plain % 10, plain_hp, skills / 10, skills % 10, skill_hp);
        CHECK(skills < plain || skill_hp > plain_hp);
        CHECK(skill_hp > 0);
        if (skills < fastest)
            fastest = skills;
        if (skills > slowest)
            slowest = skills;
    }
    CHECK(slowest * 2 <= fastest * 3); // Egyik kaszt se legyen 1,5x lassabb
    printf("\n");
}

int main(void)
{
    test_content();
    test_rng();
    test_xp();
    test_loot();
    test_balance();
    test_skill_content();
    test_skills();
    test_skill_balance();
    printf(failures ? "%d hiba\n" : "Minden teszt rendben\n", failures);
    return failures != 0;
}
