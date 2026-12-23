#include "talents.h"

#include "fx.h"
#include <stdio.h>
#include <string.h>

#include "net_party.h"

_Static_assert(MOB_COUNT <= TALENT_MOBS, "Több ellenfél van, növeld a TALENT_MOBS értékét");

const Talent content_talents[] = {
#define TALENT(cls, branch, spot, name, effect, value, arg) \
    { CLASS_##cls, branch, SPOT_##spot, name, TALENT_##effect, value, arg },
#include "talents.def"
#undef TALENT
};
const int content_talent_count = sizeof(content_talents) / sizeof(content_talents[0]);

#define PER_BRANCH 10

const Talent *talent_at(int class_id, int node)
{
    static const int8_t place[TREE_SPOTS] = {
        [SPOT_S1] = -1, [SPOT_S2] = -1, [SPOT_S3] = -1,
        [SPOT_P1] = 0, [SPOT_P2] = 1, [SPOT_A1] = 2, [SPOT_B1] = 3, [SPOT_P3] = 4,
        [SPOT_P4] = 5, [SPOT_A2] = 6, [SPOT_B2] = 7, [SPOT_P5] = 8, [SPOT_M] = 9,
    };
    if (class_id < CLASS_WARRIOR || class_id > CLASS_WARDEN || node < 0 || node >= TREE_NODES
        || place[node % TREE_SPOTS] < 0)
        return NULL;
    return &content_talents[((class_id - 1) * SKILL_BRANCHES + node / TREE_SPOTS) * PER_BRANCH
                            + place[node % TREE_SPOTS]];
}

const SkillDef *talent_skill(const Talent *t)
{
    bool one = t->effect == TALENT_SKILL || t->effect == TALENT_COOL || t->effect == TALENT_TIME;
    return one ? skill_at(t->class_id, t->branch * SKILL_TIERS + t->arg) : NULL;
}

void talent_text(const Talent *t, int rank, const char *skill, char *out, int size)
{
    static const char *const versus[STATUS_COUNT] = {
        [STATUS_STUN] = "Kábult", [STATUS_SLOW] = "Lassított", [STATUS_POISON] = "Mérgezett",
        [STATUS_MARK] = "Megjelölt",
    };
    static const char *const third[STATUS_COUNT] = {
        [STATUS_SLOW] = "lassít", [STATUS_POISON] = "mérgez", [STATUS_MARK] = "megjelöl",
    };
    static const char *const texts[TALENT_COUNT] = {
        [TALENT_ATTACK] = "+%d%% támadás", [TALENT_LIFE] = "+%d%% élet", [TALENT_ARMOR] = "+%d%% páncél",
        [TALENT_CRIT] = "+%d%% esély kritikus ütésre", [TALENT_SMOKE] = "+%d%% füst",
        [TALENT_SKILL] = "+%d%% erő", [TALENT_COOL] = "%d%%-kal hamarabb tölt",
        [TALENT_TIME] = "+%d%% hatásidő", [TALENT_COST] = "A képességek %d%%-kal kevesebb füstbe kerülnek",
        [TALENT_HEALING] = "+%d%% gyógyítás",
        [TALENT_SINGLE] = "Egy célpontra ható képesség: +%d%% sebzés",
        [TALENT_AREA] = "Területre ható képesség: +%d%% sebzés",
        [TALENT_COMBO] = "Ráépülő képesség: +%d%% sebzés",
        [TALENT_VERSUS] = "ellenfélre +%d%% sebzés", [TALENT_EXECUTE] = "Fél élet alatti ellenfélre +%d%% sebzés",
        [TALENT_BASIC] = "Sima ütés: +%d%% sebzés", [TALENT_HEAVY] = "Feltöltött ütés: +%d%% sebzés",
        [TALENT_OPENER] = "Gurulás után az első találat +%d%%", [TALENT_THIRD] = "Minden harmadik ütés",
        [TALENT_CRIT_MANA] = "Kritikus ütés után +%d%% füst", [TALENT_CRIT_HEAL] = "Kritikus ütés után +%d%% élet",
        [TALENT_KILL_MANA] = "Legyőzött ellenfélért +%d%% füst", [TALENT_KILL_HEAL] = "Legyőzött ellenfélért +%d%% élet",
        [TALENT_DODGE_SLOW] = "Szép kitérés %d%%-kal lassítja a közelieket",
        [TALENT_DODGE_HEAL] = "Szép kitérés után +%d%% élet",
        [TALENT_HEAVY_GUARD] = "Feltöltött ütés után 2 mp-ig %d%% védelem",
        [TALENT_LOW_GUARD] = "30%% élet alatt 4 mp-ig %d%% védelem, 45 mp-enként",
        [TALENT_AURA_ATTACK] = "Te és a közeli társak: +%d%% támadás",
        [TALENT_AURA_GUARD] = "Te és a közeli társak: %d%% védelem",
        [TALENT_AURA_LIFE] = "Te és a közeli társak: 5 mp-enként +%d%% élet",
        [TALENT_AURA_SMOKE] = "Te és a közeli társak: 5 mp-enként +%d%% füst",
        [TALENT_M_RUSH] = "Legyőzött ellenfél után minden képesség %d mp-cel előbb tölt",
        [TALENT_M_UNDYING] = "Halálos ütésnél talpon maradsz %d%% élettel, 90 mp-enként",
        [TALENT_M_CHEER] = "A csapatra adott képességeid %d%% életet is adnak",
        [TALENT_M_BOUNCE] = "A kritikus ütés egy közeli ellenfélre is átpattan, %d%% erővel",
        [TALENT_M_PREY] = "Lassított ellenfélen minden találatod kritikus",
        [TALENT_M_KEEP] = "A ráépülő képesség nem használja el a hatást",
        [TALENT_M_BLAZE] = "Aki mérgezve hal meg, felrobban (%d%%), és megmérgezi a közelieket",
        [TALENT_M_FREEZE] = "Képességed 1 mp-re megfagyasztja a lassítottat, %d mp-enként",
        [TALENT_M_GIFT] = "Minden %d. képesség ingyen van, és feleannyi ideig tölt",
        [TALENT_M_THUNDER] = "Minden harmadik ütésbe villám csap: %d%% mindenkire a közelben",
        [TALENT_M_SPILL] = "A Gyógyítás mindenkinek jut a közelben, még %d%% erővel",
        [TALENT_M_ECHO] = "Sebző képességeid egy pillanat múlva újra ütnek, %d%% erővel",
        [TALENT_M_SIP] = "Mérgezett ellenfelet ütve +%d%% élet, mp-enként egyszer",
        [TALENT_M_VANISH] = "Szép kitérés után %d mp-ig minden találatod kritikus",
        [TALENT_M_RAGE] = "Fél élet alatt +%d%% sebzés",
        [TALENT_M_SIGN] = "A feltöltött ütés 5 mp-re megjelöl: +%d%% kapott sebzés",
        [TALENT_M_THORNS] = "Ha megütnek, a közeliek %d%% sebzést kapnak, mp-enként egyszer",
        [TALENT_M_QUAKE] = "A feltöltött ütés megrengeti a földet, és kábít, %d mp-enként",
    };
    int value = t->value * (rank < 1 ? 1 : rank), used = 0;
    if (skill)
        used = snprintf(out, size, "%s: ", skill);
    else if (t->effect == TALENT_VERSUS)
        used = snprintf(out, size, "%s ", versus[t->arg]);
    if (used < size)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
#pragma GCC diagnostic ignored "-Wformat-extra-args"
        used += snprintf(out + used, size - used, texts[t->effect], value);
#pragma GCC diagnostic pop
    if (t->effect == TALENT_THIRD && used < size)
        snprintf(out + used, size - used, " %s: %d%%", third[t->arg], value);
}

int talent_sum(const SkillBook *book, int class_id, int branch, TalentId effect, int arg)
{
    int sum = 0;
    for (int b = 0; b < SKILL_BRANCHES; b++)
    {
        if ((branch >= 0 && b != branch) || !tree_spent(book, b))
            continue;
        const Talent *t = talent_at(class_id, b * TREE_SPOTS + SPOT_P1);
        for (int k = 0; t && k < PER_BRANCH; k++, t++)
            if (t->effect == effect && (arg < 0 || t->arg == arg))
                sum += t->value * tree_rank(book, b * TREE_SPOTS + t->spot);
    }
    return sum;
}

void talents_stats(const SkillBook *book, int class_id, Stats *stats)
{
    static const uint8_t scaled[][2] = {
        { TALENT_ATTACK, STAT_ATTACK }, { TALENT_LIFE, STAT_HP }, { TALENT_ARMOR, STAT_ARMOR },
        { TALENT_SMOKE, STAT_MANA },
    };
    int *v = stats->value;
    for (unsigned k = 0; k < sizeof(scaled) / sizeof(scaled[0]); k++)
        v[scaled[k][1]] += v[scaled[k][1]] * talent_sum(book, class_id, -1, scaled[k][0], -1) / 100;
    v[STAT_CRIT] += 10 * talent_sum(book, class_id, -1, TALENT_CRIT, -1);
    if (v[STAT_CRIT] > CRIT_MAX)
        v[STAT_CRIT] = CRIT_MAX;
}

// --- Harc --------------------------------------------------------------------

#define HEAVY_POWER 220 // A strike() feltöltött ütése ennyinél kezdődik

static int has(const NetParty *p, int i, TalentId effect)
{
    return talent_sum(&p->books[i], p->view.rewards[i].progress.class_id, -1, effect, -1);
}

// Az értéke lehet nulla is, ezért a mesterfoknál a rang számít.
static bool master(const NetParty *p, int i, TalentId effect)
{
    for (int b = 0; b < SKILL_BRANCHES; b++)
        if (tree_rank(&p->books[i], b * TREE_SPOTS + SPOT_M))
            return talent_at(p->view.rewards[i].progress.class_id, b * TREE_SPOTS + SPOT_M)->effect == effect;
    return false;
}

static void smoke(Fighter *hero, int pct)
{
    int max = hero->stats.value[STAT_MANA];
    hero->mana += max * pct / 100;
    if (hero->mana > max)
        hero->mana = max;
}

static void life(Fighter *hero, int pct)
{
    if (pct)
        fighter_heal(hero, hero->stats.value[STAT_HP] * pct / 100);
}

static int far(int x, int y, int a, int b) { return fx_span2(x, y, a, b); }

static bool near(const NetParty *p, int i, int k, int range)
{
    const PlayerPacket *a = &p->view.players[i], *b = &p->view.players[k];
    return b->id && b->zone == p->view.zone && fighter_alive(&p->heroes[k])
           && far(a->x, a->y, b->x, b->y) <= range * range;
}

void talents_reset(NetParty *p, int i) { p->talents.hero[i] = (TalentState){ .hp = p->heroes[i].hp }; }

bool talents_keep(const NetParty *p, int i) { return master(p, i, TALENT_M_KEEP); }

void talents_shape(const NetParty *p, int i, SkillDef *s)
{
    const SkillBook *book = &p->books[i];
    int cls = s->class_id, power = 100 + talent_sum(book, cls, s->branch, TALENT_SKILL, s->tier);
    int healing = power + talent_sum(book, cls, -1, TALENT_HEALING, -1);
    s->damage_pct = s->damage_pct * power / 100;
    s->heal_pct = s->heal_pct * healing / 100;
    if (s->status == STATUS_POISON)
        s->status_value = s->status_value * power / 100;
    if (s->status == STATUS_REGEN)
        s->status_value = s->status_value * healing / 100;
    s->status_time = s->status_time * (100 + talent_sum(book, cls, s->branch, TALENT_TIME, s->tier)) / 100;
}

int talents_before(NetParty *p, int i, int j, const SkillDef *s, int power)
{
    TalentState *t = &p->talents.hero[i];
    const SkillBook *book = &p->books[i];
    Fighter *hero = &p->heroes[i];
    const StatusEffect *on = p->enemy[j].statuses;
    int cls = p->view.rewards[i].progress.class_id, pct = 100;
    t->slowed = on[STATUS_SLOW].frames_left;
    t->poisoned = on[STATUS_POISON].frames_left;
    if (s)
    {
        pct += has(p, i, s->target == TARGET_ENEMY ? TALENT_SINGLE : TALENT_AREA);
        if (s->combo != STATUS_NONE && (s->combo == STATUS_STUN ? p->combo[j] : on[s->combo].frames_left))
            pct += has(p, i, TALENT_COMBO);
    }
    else
        pct += has(p, i, power >= HEAVY_POWER ? TALENT_HEAVY : TALENT_BASIC);
    for (int status = STATUS_NONE + 1; status < STATUS_COUNT; status++)
        if (status == STATUS_STUN ? p->combo[j] : on[status].frames_left)
            pct += talent_sum(book, cls, -1, TALENT_VERSUS, status);
    if (p->enemy[j].hp < p->view.mobs[j].max_hp / 2)
        pct += has(p, i, TALENT_EXECUTE);
    if (t->opener)
        pct += has(p, i, TALENT_OPENER);
    t->opener = 0;
    if (hero->hp < hero->stats.value[STAT_HP] / 2)
        pct += has(p, i, TALENT_M_RAGE);
    t->crit = hero->stats.value[STAT_CRIT];
    if (t->vanish || (t->slowed && master(p, i, TALENT_M_PREY)))
        hero->stats.value[STAT_CRIT] = 1000;
    return pct;
}

static void lay(NetParty *p, int i, int j, StatusId status, int value, int frames)
{
    if (!value)
        return;
    fighter_add_status(&p->enemy[j], status, value, frames);
    p->owner[j][status] = i;
}

void talents_after(NetParty *p, int i, int j, const SkillDef *s, int power, bool third, bool crit,
                   TalentBlast blast)
{
    TalentState *t = &p->talents.hero[i];
    const SkillBook *book = &p->books[i];
    Fighter *hero = &p->heroes[i];
    const ArenaMob *m = &p->view.mobs[j];
    int cls = p->view.rewards[i].progress.class_id;
    hero->stats.value[STAT_CRIT] = t->crit;
    p->talents.by[j] = i + 1;

    if (crit)
    {
        smoke(hero, has(p, i, TALENT_CRIT_MANA));
        life(hero, has(p, i, TALENT_CRIT_HEAL));
        int bounce = has(p, i, TALENT_M_BOUNCE), best = 80 * 80, other = -1;
        for (int k = 0; bounce && k < MOB_COUNT; k++)
        {
            int d = far(m->x, m->y, p->view.mobs[k].x, p->view.mobs[k].y);
            if (k != j && fighter_alive(&p->enemy[k]) && !mafia_peace(&p->view.live.mafia, k) && d < best)
            {
                best = d;
                other = k;
            }
        }
        if (other >= 0)
            blast(p, i, p->view.mobs[other].x, p->view.mobs[other].y, 0, bounce, STATUS_NONE, 0, 0);
    }
    if (t->poisoned && !t->sip && master(p, i, TALENT_M_SIP))
    {
        life(hero, has(p, i, TALENT_M_SIP));
        t->sip = COMBAT_FPS;
    }
    if (s)
    {
        if (t->slowed && !t->freeze && master(p, i, TALENT_M_FREEZE))
        {
            t->freeze = has(p, i, TALENT_M_FREEZE) * COMBAT_FPS;
            blast(p, i, m->x, m->y, 0, 10, STATUS_STUN, 0, COMBAT_FPS);
        }
        int echo = has(p, i, TALENT_M_ECHO);
        if (echo && s->damage_pct && !t->echo)
        {
            t->echo = 45;
            t->echo_mob = j;
            t->echo_radius = s->radius;
            t->echo_power = s->damage_pct * echo / 100;
        }
        return;
    }
    if (third)
    {
        lay(p, i, j, STATUS_SLOW, talent_sum(book, cls, -1, TALENT_THIRD, STATUS_SLOW), 120);
        lay(p, i, j, STATUS_MARK, talent_sum(book, cls, -1, TALENT_THIRD, STATUS_MARK), 180);
        int poison = talent_sum(book, cls, -1, TALENT_THIRD, STATUS_POISON);
        if (poison)
            lay(p, i, j, STATUS_POISON, 1 + fighter_attack(hero) * poison / 100, 240);
        int thunder = has(p, i, TALENT_M_THUNDER);
        if (thunder)
            blast(p, i, m->x, m->y, 60, thunder, STATUS_NONE, 0, 0);
    }
    if (power < HEAVY_POWER)
        return;
    int guard = has(p, i, TALENT_HEAVY_GUARD);
    if (guard)
        fighter_add_status(hero, STATUS_GUARD, guard, 120);
    lay(p, i, j, STATUS_MARK, has(p, i, TALENT_M_SIGN), 300);
    if (!t->quake && master(p, i, TALENT_M_QUAKE))
    {
        t->quake = has(p, i, TALENT_M_QUAKE) * COMBAT_FPS;
        blast(p, i, m->x, m->y, 48, 40, STATUS_STUN, 0, 45);
    }
}

void talents_cast(NetParty *p, int i, int slot, const SkillDef *s)
{
    TalentState *t = &p->talents.hero[i];
    Fighter *hero = &p->heroes[i];
    uint16_t *cooldown = &p->bars[i].cooldown[slot];
    int cost = skill_mana_cost(s, hero), back = has(p, i, TALENT_COST);
    *cooldown -= *cooldown * talent_sum(&p->books[i], s->class_id, s->branch, TALENT_COOL, s->tier) / 100;
    if (master(p, i, TALENT_M_GIFT) && ++t->casts >= has(p, i, TALENT_M_GIFT))
    {
        t->casts = 0;
        back = 100;
        *cooldown /= 2;
    }
    hero->mana += cost * back / 100;
    if (hero->mana > hero->stats.value[STAT_MANA])
        hero->mana = hero->stats.value[STAT_MANA];

    int cheer = s->target == TARGET_PARTY ? has(p, i, TALENT_M_CHEER) : 0;
    int spill = s->target == TARGET_ALLY ? has(p, i, TALENT_M_SPILL) : 0;
    for (int k = 0; (cheer || spill) && k < NET_MAX_PLAYERS; k++)
        if (near(p, i, k, cheer ? s->radius : s->range))
        {
            life(&p->heroes[k], cheer);
            if (spill)
                fighter_heal(&p->heroes[k], fighter_attack(hero) * s->heal_pct / 100 * spill / 100);
        }
}

void talents_dodge(NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    int slow = has(p, i, TALENT_DODGE_SLOW);
    life(&p->heroes[i], has(p, i, TALENT_DODGE_HEAL));
    p->talents.hero[i].vanish = has(p, i, TALENT_M_VANISH) * COMBAT_FPS;
    for (int j = 0; slow && j < MOB_COUNT; j++)
        if (fighter_alive(&p->enemy[j]) && !mafia_peace(&p->view.live.mafia, j) && far(a->x, a->y, p->view.mobs[j].x, p->view.mobs[j].y) <= 56 * 56)
            lay(p, i, j, STATUS_SLOW, slow, 120);
}

void talents_kill(NetParty *p, int j, TalentBlast blast)
{
    int i = p->talents.by[j] - 1;
    p->talents.by[j] = 0;
    if (i < 0 || !p->view.players[i].id || !fighter_alive(&p->heroes[i]))
        return;
    const ArenaMob *m = &p->view.mobs[j];
    smoke(&p->heroes[i], has(p, i, TALENT_KILL_MANA));
    life(&p->heroes[i], has(p, i, TALENT_KILL_HEAL));
    int rush = has(p, i, TALENT_M_RUSH) * COMBAT_FPS;
    for (int k = 0; rush && k < SKILL_SLOTS; k++)
    {
        uint16_t *left = &p->bars[i].cooldown[k];
        *left = *left > rush ? *left - rush : 0;
    }
    // A hatásai a halállal eltűntek, a látható állapota még az előző képkockáé.
    int blaze = m->state & MOB_POISONED ? has(p, i, TALENT_M_BLAZE) : 0;
    if (blaze)
        blast(p, i, m->x, m->y, 48, blaze, STATUS_POISON, 1 + fighter_attack(&p->heroes[i]) / 5, 240);
}

static void auras(NetParty *p, int i)
{
    int attack = has(p, i, TALENT_AURA_ATTACK), guard = has(p, i, TALENT_AURA_GUARD);
    bool fifth = p->view.sequence % (5 * COMBAT_FPS) < COMBAT_FPS;
    int heal = fifth ? has(p, i, TALENT_AURA_LIFE) : 0, mana = fifth ? has(p, i, TALENT_AURA_SMOKE) : 0;
    if (!attack && !guard && !heal && !mana)
        return;
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
    {
        if (!near(p, i, k, MATE_RANGE))
            continue;
        Fighter *hero = &p->heroes[k];
        if (attack)
            fighter_add_status(hero, STATUS_ATTACK_UP, attack, 90);
        if (guard)
            fighter_add_status(hero, STATUS_GUARD, guard, 90);
        life(hero, heal);
        smoke(hero, mana);
    }
}

void talents_tick(NetParty *p, TalentBlast blast)
{
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        TalentState *t = &p->talents.hero[i];
        const PlayerPacket *a = &p->view.players[i];
        Fighter *hero = &p->heroes[i];
        if (!a->id || a->zone != p->view.zone)
        {
            t->hp = 0;
            continue;
        }
        uint16_t *timers[] = { &t->undying, &t->low, &t->freeze, &t->quake, &t->thorns, &t->sip };
        for (unsigned k = 0; k < sizeof(timers) / sizeof(timers[0]); k++)
            if (*timers[k])
                --*timers[k];
        if (t->opener) --t->opener;
        if (t->vanish) --t->vanish;
        int evade = p->view.rewards[i].evade;
        if (evade > t->evade)
            t->opener = 120;
        t->evade = evade;

        if (!fighter_alive(hero) && t->hp > 0 && !t->undying && master(p, i, TALENT_M_UNDYING))
        {
            hero->hp = 1 + hero->stats.value[STAT_HP] * has(p, i, TALENT_M_UNDYING) / 100;
            t->undying = 90 * COMBAT_FPS;
        }
        if (fighter_alive(hero))
        {
            int max = hero->stats.value[STAT_HP];
            int low = !t->low && hero->hp * 10 < max * 3 ? has(p, i, TALENT_LOW_GUARD) : 0;
            if (low)
            {
                fighter_add_status(hero, STATUS_GUARD, low, 240);
                t->low = 45 * COMBAT_FPS;
            }
            int thorns = !t->thorns && hero->hp < t->hp ? has(p, i, TALENT_M_THORNS) : 0;
            if (thorns)
            {
                blast(p, i, a->x, a->y, 44, thorns, STATUS_NONE, 0, 0);
                t->thorns = COMBAT_FPS;
            }
            if (t->echo && --t->echo == 0)
            {
                const ArenaMob *m = &p->view.mobs[t->echo_mob];
                blast(p, i, m->x, m->y, t->echo_radius, t->echo_power, STATUS_NONE, 0, 0);
            }
            if (p->view.sequence % COMBAT_FPS == i)
                auras(p, i);
        }
        t->hp = hero->hp > INT16_MAX ? INT16_MAX : hero->hp;
    }
}
