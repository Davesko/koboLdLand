#include "grades.h"

#include <stddef.h>

#include "fx.h"
#include "maps.h"
#include "net_party.h"
#include "regions.h"

#define GRADE_HP     18 // Fokozatonként ennyi százalékkal több
#define GRADE_ATTACK 9
#define GRADE_GARAS  30
#define GRADE_CAP    60000 // Ennél több élet nem fér a csomagba, lásd spawn_wave
#define RAIN_WAIT    420

void grades_week(NetParty *p, uint32_t week)
{
    uint8_t *rules = p->view.live.grade.rules;
    p->week = week;
    int first = week % (RULE_COUNT - 1);
    // A második mindig más, és a párok is hetente váltanak.
    int second = (first + 1 + week / (RULE_COUNT - 1) % (RULE_COUNT - 2)) % (RULE_COUNT - 1);
    rules[0] = 1 + first;
    rules[1] = 1 + second;
}

static int allowed(const NetParty *p, int i)
{
    const NetReward *r = &p->view.rewards[i];
    if (r->progress.level < GRADE_LEVEL)
        return 0;
    return r->grade < GRADE_MAX ? r->grade + 1 : GRADE_MAX;
}

static void ask(NetParty *p, int grade, int seed)
{
    const GradeView *g = &p->view.live.grade;
    // Ha a kérés a belépés után ér ide, a menet elölről indul. Később már nem váltható.
    if (p->area < 0)
    {
        p->wish = grade;
        p->wish_seed = seed;
        p->fresh = 240; // Ha addig nem lép be, elfelejti
    }
    else if (p->view.wave == 0 && p->fresh && (g->grade != grade || (map_live(g) && g->rules[1] != seed)))
    {
        p->wish = grade;
        p->wish_seed = seed;
        p->regrade = true;
    }
}

void grades_ask(NetParty *p, int i, int grade)
{
    if (grade <= allowed(p, i))
        ask(p, grade, 0);
}

void grades_ask_map(NetParty *p, int i, int level, int seed)
{
    if (map_allowed(p->view.rewards[i].progress.level, level))
        ask(p, MAP_LIVE | level, seed);
}

void grades_enter(NetParty *p)
{
    GradeView *g = &p->view.live.grade;
    if (map_live(g))
        grades_week(p, p->week); // Az előző menet a térképé volt
    g->grade = p->wish;
    p->fresh = 60;
    p->regrade = false;
    if (!map_live(g))
        return;
    // A térkép csak a saját csarnokában él. A mag is a szabályok helyén utazik.
    if (map_hall(p->wish_seed) != dungeon(p->area) - 1)
        g->grade = 0;
    else
    {
        g->rules[0] = map_rule(p->wish_seed);
        g->rules[1] = p->wish_seed;
    }
}

void grades_leave(NetParty *p)
{
    if (map_live(&p->view.live.grade))
        grades_week(p, p->week);
    p->view.live.grade.grade = p->wish = 0;
}

bool grade_rule(const NetParty *p, RuleId rule)
{
    const GradeView *g = &p->view.live.grade;
    return p->area >= 0 && g->grade
           && (g->rules[0] == rule || (!map_live(g) && g->grade >= GRADE_TWICE && g->rules[1] == rule));
}

void grades_mob(NetParty *p, int slot)
{
    const GradeView *g = &p->view.live.grade;
    int grade = map_live(g) ? map_power(g) : g->grade;
    Fighter *f = &p->enemy[slot];
    int hp = f->stats.value[STAT_HP] * (100 + grade * GRADE_HP) / 100;
    if (slot == 0)
        p->tough = 0;
    if (hp > GRADE_CAP)
    {
        // A csomagban 16 bites: ami nem fér bele, annyival kevesebbet sebeznek rajta.
        if (slot == 0)
            p->tough = 100 - 100 * GRADE_CAP / hp;
        hp = GRADE_CAP;
    }
    f->stats.value[STAT_HP] = f->hp = hp;
    f->stats.value[STAT_ATTACK] += f->stats.value[STAT_ATTACK] * grade * GRADE_ATTACK / 100;
    p->view.mobs[slot].hp = p->view.mobs[slot].max_hp = hp;
}

void grades_kill(NetParty *p, int j)
{
    const ArenaMob *m = &p->view.mobs[j];
    if (j < WAVE_COUNT && grade_rule(p, RULE_BURST) && !boss_kind(m->kind))
        zone_add(p, ZONE_FUSE, m->x, m->y, 36, 56, 0);
}

static int worth(const Item *item)
{
    Stats s = { 0 };
    item_add_stats(item, &s);
    return s.value[STAT_ATTACK] * 5 + s.value[STAT_ARMOR] * 4 + s.value[STAT_CRIT] * 3
           + s.value[STAT_MANA] * 2 + s.value[STAT_HP];
}

void grades_reward(NetParty *p, int i, int j)
{
    int grade = p->view.live.grade.grade, level = p->view.mobs[j].level;
    NetReward *r = &p->view.rewards[i];
    if (!grade || p->area < 0 || map_live(&p->view.live.grade)) // A térképé: maps_loot
        return;
    int coins = 12 * hall_level(hall_index(p->view.mobs[j].kind));
    r->garas = fx_clamp(r->garas + coins * grade * GRADE_GARAS / 100, 0, GARAS_MAX);
    if (r->progress.level >= GRADE_LEVEL && r->grade < grade)
        r->grade = grade;
    // Egy ráadás tárgy: a fokozattal nő az esély a legendásra, és több
    // példányból a legjobbat kapja. Legendás csak csapatban jár, ahogy a
    // főellenségek nevesített zsákmánya is.
    Item best;
    if (!loot_roll(&p->rng, content_mob(MOB_MINE_BRUTE), level, r->progress.class_id, &best))
        return;
    bool group = p->view.trial.mode == TRIAL_GROUP;
    int rarity = group && rng_chance(&p->rng, 10 + grade * 7, 100) ? RARITY_LEGENDARY : RARITY_HEROIC;
    int base = best.base_id;
    item_make(&p->rng, base, rarity, level, &best);
    for (int k = 0; k < grade / 2; k++)
    {
        Item other;
        item_make(&p->rng, base, rarity, level, &other);
        if (worth(&other) > worth(&best))
            best = other;
    }
    party_give(p, i, &best);
}

void grades_tick(NetParty *p)
{
    if (p->fresh && --p->fresh == 0 && p->area < 0)
        p->wish = 0;
    if (!grade_rule(p, RULE_RAIN) || p->view.wave > 2 || ++p->rain < RAIN_WAIT)
        return;
    p->rain = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &p->view.players[i];
        if (a->id && a->zone == p->view.zone && habitat(a->x / 16, a->y / 16) == p->area
            && !trial_held(p, i)) // A fogoly nem tud elugrani
            zone_add(p, ZONE_FUSE, a->x, a->y, 30, 64, 0);
    }
}

const char *rule_text(int rule)
{
    static const char *const texts[RULE_COUNT] = {
        "", "Aki elesik, az fel is robban", "Harmad élet alatt megvadulnak", "Az ütésük őket gyógyítja",
        "Mindenki siet", "Hull a mennyezet a talpad alá", "A főnök kétszer annyit trükközik",
    };
    return (unsigned)rule < RULE_COUNT ? texts[rule] : "";
}
