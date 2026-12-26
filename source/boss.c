#include "boss.h"
#include "fx.h"

#include <string.h>

#include "craft_net.h"
#include "net_party.h"

#define HP_PCT        1200 // A content életének százaléka: ez hosszú harc
#define HP_PER_FRIEND 70   // Társanként ennyi százalékkal több
#define ARMOR_PCT     60   // Álló tartásnál ennyivel kevesebb sebzést kap
#define OPEN_PCT      50   // Kiütve ennyivel többet
#define WAKE          80   // A bánya ajtaja ezen kívül esik
#define LEASH         256
#define MELEE         40
#define THROW         176  // Eddig dob követ, ha nem éri el a célpontot
#define LOCK_FRAMES   16   // Ennyivel az ütés előtt már nem követi a célpontot
#define SLEEP_FRAMES  240
#define GIVE_UP       180  // Ennyi ideig várja vissza az elfutó játékost
#define RESPAWN       (30 * COMBAT_FPS)
#define FOREVER       30000
#define FURY          300  // Ennyi ideig vad, ha valaki elrontotta az éneket

#define YELLOW_PCT    330
#define RED_PCT       620
#define PURPLE_PCT    1700 // Ennyi oszlik meg
#define CART_PCT      300
#define SOLO_HP       520
#define SOLO_PCT      75   // Egyedül nincs, aki gyógyít vagy elvonja a figyelmét
#define PAIR_PCT      80   // Ketten sincs tartalék: egy elesett társ már a fél csapat
#define PAIR_SHARE    1200 // Kettőnek ennyi oszlik meg, hogy egy elrontott lila ne döntse el a harcot

static int distance2(int x, int y, int a, int b) { return fx_span2(x, y, a, b); }

bool boss_fighting(const BossView *boss)
{
    return boss->state != BOSS_SLEEP;
}

int boss_cart_y(int cart)
{
    return CART_BOTTOM - (CART_BOTTOM - CART_TOP) * cart / CART_RUN;
}

// Él, és a harctér közelében van.
static bool fighting(const NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    return a->id && a->zone == p->view.zone && fighter_alive(&p->heroes[i]) && !party_aloft(p, i)
           && distance2(a->x, a->y, BOSS_HOME_X, BOSS_HOME_Y) <= LEASH * LEASH;
}

// A tartás a védelem hatásán keresztül módosítja a sebzést. Kiütve negatív.
static void set_guard(NetParty *p, int value)
{
    p->enemy[BOSS].statuses[STATUS_GUARD] = (StatusEffect){ value, FOREVER };
}

static void enter(NetParty *p, BossState state, int frames)
{
    BossView *b = &p->view.boss;
    b->state = state;
    b->timer = b->span = frames;
    if (state != BOSS_WINDUP)
        b->attack = ATTACK_NONE;
    set_guard(p, state == BOSS_DOWN ? -OPEN_PCT : ARMOR_PCT);
}

// A legerősebb játékoshoz igazodik, a mobs.def határai között.
static int fit(NetParty *p)
{
    const MobDef *mob = content_mob(MOB_MINE_BRUTE);
    int level = mob->min_level;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (p->view.players[i].id && p->view.rewards[i].progress.level > level)
            level = p->view.rewards[i].progress.level;
    if (level > mob->max_level)
        level = mob->max_level;
    Stats stats;
    stats_for_mob(mob, level, &stats);
    stats.value[STAT_HP] = stats.value[STAT_HP] * HP_PCT / 100;
    if (p->foes)
    {
        stats.value[STAT_HP] = stats.value[STAT_HP] * p->foes / 100;
        stats.value[STAT_ATTACK] = stats.value[STAT_ATTACK] * p->foes / 100;
    }
    fighter_init(&p->enemy[BOSS], &stats, level);
    return level;
}

void boss_spawn(NetParty *p)
{
    int level = fit(p);

    BossView *b = &p->view.boss;
    b->phase = 1;
    b->poise = BOSS_POISE;
    b->cart = 0;
    p->combo[BOSS] = 0;
    p->brain = (BossBrain){ .red_wait = 500, .purple_wait = 800, .cart_wait = 120 };
    int hp = p->enemy[BOSS].hp;
    p->view.mobs[BOSS] = (ArenaMob){ hp, hp,
                                     BOSS_HOME_X, BOSS_HOME_Y, MOB_MINE_BRUTE, 0, level, 0, 0 };
    enter(p, BOSS_SLEEP, SLEEP_FRAMES);
}

// Az élete a harc kezdetekor igazodik a csapathoz.
static void wake(NetParty *p)
{
    ArenaMob *m = &p->view.mobs[BOSS];
    m->level = fit(p); // Amióta itt alszik, szintet léphettek
    int hp = p->enemy[BOSS].hp * (100 + HP_PER_FRIEND * (p->brain.players - 1)) / 100;
    p->enemy[BOSS].stats.value[STAT_HP] = p->enemy[BOSS].hp = hp;
    m->hp = m->max_hp = hp;
    enter(p, BOSS_CHASE, 50);
}

static void lose_poise(NetParty *p, int amount)
{
    BossView *b = &p->view.boss;
    if (b->state == BOSS_DOWN || b->state == BOSS_SLEEP)
        return;
    if (b->state == BOSS_RECOVER)
        amount *= 2;
    // Többen gyorsabban fogy, de nem annyiszor gyorsabban, ahányan vannak.
    amount = amount * 10 / (4 + 6 * p->brain.players);
    if (amount < b->poise)
    {
        b->poise -= amount;
        return;
    }
    b->poise = 0;
    b->broken++;
    p->brain.chain = 0;
    enter(p, BOSS_DOWN, BOSS_BROKEN);
}

static void interrupt(NetParty *p)
{
    enter(p, BOSS_RECOVER, 110);
    lose_poise(p, 200);
}

void boss_struck(NetParty *p, int i, bool skill)
{
    BossView *b = &p->view.boss;
    StatusEffect *stun = &p->enemy[BOSS].statuses[STATUS_STUN];
    bool stunned = stun->frames_left > 0;
    *stun = (StatusEffect){ 0 }; // Nem kábul el, csak a tartása bánja

    if (b->state == BOSS_WINDUP && b->attack == ATTACK_RED && skill)
    {
        p->brain.hitters |= 1 << i;
        int hitters = __builtin_popcount(p->brain.hitters);
        int wanted = p->brain.players > 1 ? 2 : 1;
        b->need = hitters < wanted ? wanted - hitters : 0;
        if (stunned || !b->need)
        {
            interrupt(p);
            return;
        }
    }
    lose_poise(p, stunned ? 200 : skill ? 90 : 25);
}

// Igaz, ha talált. A dodgeable ütés elől a jól időzített gurulás kitér.
static bool hurt(NetParty *p, int i, int pct, bool dodgeable)
{
    if (dodgeable && p->view.rewards[i].evade)
    {
        Fighter *hero = &p->heroes[i];
        int max = hero->stats.value[STAT_MANA];
        hero->mana += max * 15 / 100;
        if (hero->mana > max)
            hero->mana = max;
        p->view.boss.dodged[i]++;
        return false;
    }
    if (p->brain.players < 3)
    {
        // A kevés életű kasztnak is ugyanannyi hibája legyen, mint a többinek.
        int hp = p->heroes[i].stats.value[STAT_HP];
        pct = pct * (p->brain.players < 2 ? SOLO_PCT : PAIR_PCT) / 100 * (hp < SOLO_HP ? hp : SOLO_HP) / SOLO_HP;
    }
    fighter_hit(&p->rng, &p->enemy[BOSS], &p->heroes[i], pct);
    return true;
}

static void land(NetParty *p)
{
    HostPacket *v = &p->view;
    BossView *b = &v->boss;
    int radius = b->attack == ATTACK_YELLOW ? BOSS_HIT_R
                 : b->attack == ATTACK_PURPLE ? BOSS_SHARE_R : LEASH * 2;
    int inside = 0, mask = 0, share = p->brain.players < 3 ? PAIR_SHARE : PURPLE_PCT;
    bool dodged = false;

    b->landed++;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (fighting(p, i) && distance2(v->players[i].x, v->players[i].y, b->mark_x, b->mark_y)
                                  <= radius * radius)
        {
            mask |= 1 << i;
            inside++;
        }
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        if (!(mask & 1 << i))
            continue;
        if (b->attack == ATTACK_YELLOW)
            dodged |= !hurt(p, i, YELLOW_PCT, true);
        else
            hurt(p, i, b->attack == ATTACK_RED ? RED_PCT : share / inside, false);
    }

    if (b->attack == ATTACK_YELLOW && p->brain.chain)
    {
        p->brain.chain--;
        enter(p, BOSS_WINDUP, 34);
        b->attack = ATTACK_YELLOW;
    }
    else
        // A sorozat után kell összeszorítania: ilyenkor a legsebezhetőbb.
        enter(p, BOSS_RECOVER, b->phase == 3 ? 100 : 65);
    if (dodged)
        lose_poise(p, 40);
}

static void start_attack(NetParty *p, BossAttack attack)
{
    BossView *b = &p->view.boss;
    BossBrain *brain = &p->brain;
    static const uint8_t yellow[] = { 54, 46, 40 };

    brain->idle = 0;
    enter(p, BOSS_WINDUP, attack == ATTACK_YELLOW ? yellow[b->phase - 1] : 120);
    b->attack = attack;
    if (attack == ATTACK_YELLOW)
        brain->chain = b->phase - 1;
    else if (attack == ATTACK_RED)
    {
        brain->hitters = 0;
        b->need = brain->players > 1 ? 2 : 1;
        brain->red_wait = b->phase == 3 ? 780 : 960;
        b->mark_x = p->view.mobs[BOSS].x;
        b->mark_y = p->view.mobs[BOSS].y;
    }
    else
        brain->purple_wait = 1080;
}

static void chase(NetParty *p, int target, int distance)
{
    HostPacket *v = &p->view;
    BossView *b = &v->boss;
    ArenaMob *m = &v->mobs[BOSS];
    const PlayerPacket *a = &v->players[target];

    if (distance > 22 * 22 && (b->phase == 3 || v->sequence % 3 != 0))
    {
        m->x += (a->x > m->x) - (a->x < m->x);
        m->y += (a->y > m->y) - (a->y < m->y);
    }
    if (b->timer)
    {
        b->timer--;
        return;
    }
    p->brain.idle++;
    if (!p->brain.red_wait)
        start_attack(p, ATTACK_RED);
    else if (!p->brain.purple_wait && p->brain.players > 1)
        start_attack(p, ATTACK_PURPLE);
    else if (distance <= MELEE * MELEE
             || (p->brain.idle > 60 && distance <= THROW * THROW))
        start_attack(p, ATTACK_YELLOW);
}

static void run_cart(NetParty *p)
{
    HostPacket *v = &p->view;
    BossView *b = &v->boss;
    BossBrain *brain = &p->brain;
    if (!b->cart)
    {
        if (b->phase > 1 && !brain->cart_wait)
        {
            b->cart = CART_RUN + CART_WARNING;
            brain->cart_wait = b->phase == 3 ? 600 : 780;
            brain->cart_hit = 0;
        }
        return;
    }
    if (--b->cart >= CART_RUN)
        return;

    int y = boss_cart_y(b->cart);
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &v->players[i];
        if (brain->cart_hit & 1 << i || !fighting(p, i)
            || a->x < BOSS_HOME_X - CART_HALF || a->x > BOSS_HOME_X + CART_HALF
            || a->y < y - 12 || a->y > y + 12)
            continue;
        brain->cart_hit |= 1 << i;
        hurt(p, i, CART_PCT, true);
    }
    ArenaMob *m = &v->mobs[BOSS];
    if (!(brain->cart_hit & CART_BOSS) && m->x >= BOSS_HOME_X - CART_HALF - 6
        && m->x <= BOSS_HOME_X + CART_HALF + 6 && m->y >= y - 12 && m->y <= y + 12)
    {
        // A sínre csalva a saját csilléje üti el.
        brain->cart_hit |= CART_BOSS;
        if (b->state == BOSS_WINDUP)
            enter(p, BOSS_RECOVER, 110);
        lose_poise(p, 300 * p->brain.players);
    }
}

// Igaz, ha valaki szépen énekel neki. A rontás rontásonként egyszer vadítja meg.
static bool listen(NetParty *p)
{
    BossBrain *brain = &p->brain;
    bool sung = false;
    if (brain->fury)
        brain->fury--;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        int work = p->view.players[i].work & WORK_MASK;
        bool bad = work == WORK_SING_BAD && fighting(p, i);
        if (p->view.boss.phase == 3 && bad && !(brain->ashamed & 1 << i))
            brain->fury = FURY;
        brain->ashamed = bad ? brain->ashamed | 1 << i : brain->ashamed & ~(1 << i);
        sung |= work == WORK_SING && fighting(p, i);
    }
    return sung && p->view.boss.phase == 3 && !brain->fury;
}

void boss_tick(NetParty *p)
{
    HostPacket *v = &p->view;
    BossView *b = &v->boss;
    BossBrain *brain = &p->brain;
    ArenaMob *m = &v->mobs[BOSS];

    if (!m->kind || !m->hp)
    {
        b->state = BOSS_SLEEP;
        b->attack = ATTACK_NONE;
        b->cart = 0;
        if (brain->respawn == 0)
            brain->respawn = RESPAWN;
        if (--brain->respawn == 0)
            boss_spawn(p);
        return;
    }

    int target = -1, best = 1 << 30;
    brain->players = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        if (!fighting(p, i))
            continue;
        brain->players++;
        int d = distance2(v->players[i].x, v->players[i].y, m->x, m->y);
        if (d < best)
        {
            best = d;
            target = i;
        }
    }

    if (b->state == BOSS_SLEEP)
    {
        if (b->timer)
            b->timer--;
        else if (target >= 0 && best <= WAKE * WAKE)
            wake(p);
        return;
    }
    if (target < 0)
    {
        // Mindenki elesett vagy elfutott: elölről kell kezdeni.
        if (++brain->alone >= GIVE_UP)
            boss_spawn(p);
        return;
    }
    brain->alone = 0;

    if (brain->red_wait)
        brain->red_wait--;
    if (brain->purple_wait)
        brain->purple_wait--;
    if (brain->cart_wait)
        brain->cart_wait--;
    b->phase = m->hp * 4 <= m->max_hp ? 3 : m->hp * 5 <= m->max_hp * 3 ? 2 : 1;
    run_cart(p);
    // Énekre minden negyedik pillanatot elrévedezi.
    if (listen(p) && v->sequence % 4 == 0)
        return;
    // Vadul kétszer olyan gyorsan szedi össze magát, de az ütései jelzése marad.
    if (brain->fury && b->timer > 1 && (b->state == BOSS_CHASE || b->state == BOSS_RECOVER))
        b->timer--;

    if (b->state == BOSS_CHASE)
    {
        b->target = target;
        chase(p, target, best);
        return;
    }
    if (b->state == BOSS_WINDUP && b->attack != ATTACK_RED && b->timer > LOCK_FRAMES)
    {
        // Ha a célpont közben kiesett, marad a jel, ahol volt.
        if (fighting(p, b->target))
        {
            b->mark_x = v->players[b->target].x;
            b->mark_y = v->players[b->target].y;
        }
    }
    if (b->timer && --b->timer)
        return;

    if (b->state == BOSS_WINDUP)
        land(p);
    else
    {
        if (b->state == BOSS_DOWN)
            b->poise = BOSS_POISE;
        enter(p, BOSS_CHASE, rng_range(&p->rng, 15, 40));
    }
}
