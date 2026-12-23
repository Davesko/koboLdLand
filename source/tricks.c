#include "tricks.h"

#include <stdlib.h>
#include <string.h>

#include "fx.h"
#include "net_party.h"
#include "regions.h"

#define FIRST_WAIT 540
#define WAIT       780

static const uint16_t spans[TRICK_COUNT] = {
    0, 420, 420, HUSH_WARN + 70, 270, 270, 480, 420, GOOSE_WARN + 110, 420, 300, 420, 420
};

TrickId trick_of(int kind)
{
    int hall = hall_index(kind);
    return hall < 0 ? TRICK_NONE : TRICK_EGGS + hall;
}

// Negyed fordulatos pontos szinusz kellene, de ennyi elég: 256 a kör, 64 a sugár.
static int wave(int turn)
{
    int t = turn & 127, v = t * (127 - t) / 63;
    return turn & 128 ? -v : v;
}

void trick_beam(const TrickView *t, int left, int *x, int *z)
{
    int turn = t->turn + (t->span - left) * 2 / 5;
    *x = wave(turn + 64) * 80 / 64;
    *z = wave(turn) * 80 / 64;
}

int trick_shrink(const TrickView *t, int left)
{
    int r = SHRINK_FROM - (t->span - left) * (SHRINK_FROM - SHRINK_TO) / (t->span * 2 / 3);
    return r < SHRINK_TO ? SHRINK_TO : r;
}

int trick_ring(const TrickView *t, int left)
{
    int age = (t->span - left) % 100; // Három gyűrű egymás után
    return age < 10 ? -1 : (age - 10) * RING_SPEED + 12;
}

int trick_goose(const TrickView *t, int left)
{
    int age = t->span - left - GOOSE_WARN;
    return age < 0 ? -999 : -220 + age * 4;
}

int trick_ray(const TrickView *t, int left)
{
    return (t->turn * 128 + (t->span - left) * 90) & 32767;
}

bool trick_push(const TrickView *t, int32_t *x, int32_t *z)
{
    *x = *z = 0;
    if (t->kind != TRICK_CURRENT || !t->left || t->span - t->left < 40)
        return false;
    *x = t->spots[0][0] * 90;
    *z = t->spots[0][1] * 90;
    return true;
}

bool trick_quiet(const TrickView *t) { return t->kind == TRICK_HUSH; }

static int center(const NetParty *p) { return inner_x(p->spawn_x / 16) * 16; }

static bool inside(const NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    return a->id && a->zone == p->view.zone && habitat(a->x / 16, a->y / 16) == p->area
           && fighter_alive(&p->heroes[i]);
}

static void place(const NetParty *p, int i, int *x, int *z)
{
    *x = p->view.players[i].x - center(p);
    *z = p->view.players[i].y - HALL_Z * 16;
}

static bool near(int x, int z, int a, int b, int r)
{
    return (x - a) * (x - a) + (z - b) * (z - b) <= r * r;
}

// Igaz, ha kitért előle.
static bool strike(NetParty *p, int i, int power, bool dodgeable)
{
    if (dodgeable && p->view.rewards[i].evade)
    {
        party_mana(p, i, 12);
        party_event(p, i, EVENT_DODGE);
        return true;
    }
    fighter_hit(&p->rng, &p->enemy[0], &p->heroes[i], power);
    return false;
}

void tricks_reset(NetParty *p)
{
    p->view.live.trick = (TrickView){ 0 };
    p->tricks = (TrickBrain){ .wait = FIRST_WAIT };
}

static void begin(NetParty *p)
{
    TrickView *t = &p->view.live.trick;
    const ArenaMob *m = &p->view.mobs[0];
    static const int8_t far[TRICK_SPOTS][2] = { { -46, -40 }, { 46, -40 }, { 46, 40 }, { -46, 40 } };
    int first = -1, players = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (inside(p, i) && rng_range(&p->rng, 1, ++players) == 1)
            first = i;
    if (first < 0)
        return;
    *t = (TrickView){ .kind = trick_of(m->kind), .turn = rng_range(&p->rng, 0, 255) };
    t->left = t->span = spans[t->kind];
    p->tricks.hit = 0;
    for (int k = 0; k < TRICK_SPOTS; k++)
    {
        t->spots[k][0] = far[k][0] + rng_range(&p->rng, -10, 10);
        t->spots[k][1] = far[k][1] + rng_range(&p->rng, -10, 10);
    }
    switch (t->kind)
    {
        case TRICK_POOLS:
            for (int i = 0; i < NET_MAX_PLAYERS; i++)
            {
                int x, z;
                place(p, inside(p, i) ? i : first, &x, &z);
                t->spots[i][0] = fx_clamp(x / 2, -90, 90);
                t->spots[i][1] = fx_clamp(z / 2, -90, 90);
            }
            break;
        case TRICK_EGGS:
            t->taken = players < 2 ? 12 : 0; // Egyedül fele annyi, különben nem érne oda
            break;
        case TRICK_TOLL:
            t->taken = players < 2 ? 4 : 0;
            break;
        case TRICK_CURRENT:
        {
            int way = rng_range(&p->rng, 0, 3);
            memset(t->spots, 0, sizeof(t->spots));
            t->spots[0][way & 1] = way & 2 ? 1 : -1;
            break;
        }
        case TRICK_BOMB:
            t->who = first;
            break;
        case TRICK_GEESE:
        {
            // Két sáv marad üres.
            int a = rng_range(&p->rng, 0, LANES - 1), b = (a + rng_range(&p->rng, 1, LANES - 1)) % LANES;
            t->taken = ((1 << LANES) - 1) & ~(1 << a | 1 << b);
            break;
        }
        default:
            break;
    }
}

// Ami az idő végén jön: a be nem fejezett feladat ára.
static void finish(NetParty *p)
{
    HostPacket *v = &p->view;
    TrickView *t = &v->live.trick;
    ArenaMob *m = &v->mobs[0];
    int bx = m->x - center(p), bz = m->y - HALL_Z * 16;
    if (t->kind == TRICK_EGGS)
    {
        for (int k = 0; k < TRICK_SPOTS; k++)
            if (!(t->taken & 1 << k))
                fighter_heal(&p->enemy[0], m->max_hp / 25);
    }
    else if (t->kind == TRICK_BOMB && inside(p, t->who))
    {
        int x, z;
        place(p, t->who, &x, &z);
        zone_add(p, ZONE_BOOM, v->players[t->who].x, v->players[t->who].y, BOMB_R, 40, t->who);
        bool home = near(x, z, bx, bz, BOMB_R);
        if (home) // Visszakapta: neki fáj, a vivője megússza
            p->enemy[0].hp -= p->enemy[0].hp > m->max_hp / 14 ? m->max_hp / 14 : p->enemy[0].hp - 1;
        for (int i = 0; i < NET_MAX_PLAYERS; i++)
        {
            int a, b;
            place(p, i, &a, &b);
            if (inside(p, i) && near(a, b, x, z, BOMB_R) && !(home && i == t->who))
                strike(p, i, i == t->who ? 70 : 130, i != t->who);
        }
    }
    else if (t->kind == TRICK_TOLL)
    {
        int missing = 3 - __builtin_popcount(t->taken & 7);
        for (int i = 0; missing && i < NET_MAX_PLAYERS; i++)
            if (inside(p, i))
            {
                uint16_t *garas = &v->rewards[i].garas;
                *garas -= *garas < 10 * missing ? *garas : 10 * missing;
                strike(p, i, 40 * missing, false);
            }
    }
    else if (t->kind == TRICK_BASIN)
        for (int i = 0; i < NET_MAX_PLAYERS; i++)
            if (inside(p, i) && !(t->taken & 1 << i))
            {
                strike(p, i, 90, false);
                fighter_add_status(&p->heroes[i], STATUS_POISON, 6, 300);
            }
}

static void step(NetParty *p, int i)
{
    TrickView *t = &p->view.live.trick;
    const ArenaMob *m = &p->view.mobs[0];
    int x, z, age = t->span - t->left;
    place(p, i, &x, &z);
    bool beat = (t->left + i * 5) % 30 == 0;
    switch (t->kind)
    {
        case TRICK_EGGS:
        case TRICK_TOLL:
            for (int k = 0; k < (t->kind == TRICK_EGGS ? TRICK_SPOTS : 3); k++)
                if (!(t->taken & 1 << k) && near(x, z, t->spots[k][0] * 2, t->spots[k][1] * 2, EGG_R))
                {
                    t->taken |= 1 << k;
                    if (t->kind == TRICK_TOLL && p->view.rewards[i].garas >= 3)
                        p->view.rewards[i].garas -= 3;
                }
            break;
        case TRICK_BASIN:
            if (near(x, z, t->spots[t->turn & 3][0] * 2, t->spots[t->turn & 3][1] * 2, EGG_R + 6))
                t->taken |= 1 << i;
            break;
        case TRICK_POOLS:
            for (int k = 0; beat && age > 60 && k < TRICK_SPOTS; k++)
                if (near(x, z, t->spots[k][0] * 2, t->spots[k][1] * 2, POOL_R))
                {
                    strike(p, i, 45, true);
                    break;
                }
            break;
        case TRICK_HUSH:
            if (age == HUSH_WARN)
            {
                p->tricks.still[i][0] = x;
                p->tricks.still[i][1] = z;
            }
            else if (age > HUSH_WARN && !(p->tricks.hit & 1 << i)
                     && !near(x, z, p->tricks.still[i][0], p->tricks.still[i][1], 10))
            {
                p->tricks.hit |= 1 << i;
                strike(p, i, 120, false);
                fighter_add_status(&p->heroes[i], STATUS_SLOW, 40, 120);
            }
            break;
        case TRICK_CURRENT:
            if (beat && age > 60 && x * t->spots[0][0] + z * t->spots[0][1] > CURRENT_EDGE)
                strike(p, i, 45, true);
            break;
        case TRICK_BEAM:
        {
            int a, b;
            trick_beam(t, t->left, &a, &b);
            if (beat && age > 90 && !near(x, z, a, b, BEAM_R))
                strike(p, i, 26, false);
            break;
        }
        case TRICK_GEESE:
        {
            int goose = trick_goose(t, t->left), lane = (z + LANES * LANE_W / 2) / LANE_W;
            if (goose > -999 && !(p->tricks.hit & 1 << i) && lane >= 0 && lane < LANES && t->taken & 1 << lane
                && abs(x - goose) < 14)
            {
                p->tricks.hit |= 1 << i;
                strike(p, i, 125, true);
            }
            break;
        }
        case TRICK_SHRINK:
            if (beat && age > 60 && !near(x, z, 0, 0, trick_shrink(t, t->left)))
                strike(p, i, 40, false);
            break;
        case TRICK_RINGS:
        {
            int r = trick_ring(t, t->left), bx = m->x - center(p), bz = m->y - HALL_Z * 16;
            if (r < 0)
                p->tricks.hit &= ~(1 << i);
            else if (!(p->tricks.hit & 1 << i) && near(x, z, bx, bz, r + 5) && !near(x, z, bx, bz, r - 5))
            {
                p->tricks.hit |= 1 << i;
                strike(p, i, 85, true);
            }
            break;
        }
        case TRICK_RAY:
        {
            // A sugár a középpontból két irányba ér a falig.
            int turn = trick_ray(t, t->left) >> 7, s = wave(turn), c = wave(turn + 64);
            int off = abs(x * c - z * s) / 64;
            // Áthaladásonként egyszer éget.
            if (off > RAY_R * 2)
                p->tricks.hit &= ~(1 << i);
            else if (off < RAY_R && age > 60 && !(p->tricks.hit & 1 << i) && !near(x, z, 0, 0, RAY_INNER))
            {
                p->tricks.hit |= 1 << i;
                strike(p, i, 75, true);
            }
            break;
        }
        default:
            break;
    }
}

void tricks_tick(NetParty *p)
{
    TrickView *t = &p->view.live.trick;
    if (!t->kind)
    {
        // Csapás közben és amíg védik, nem kezd bele.
        if (p->tricks.wait)
            p->tricks.wait--;
        else if (!p->view.hall.shield && !p->view.mobs[0].warning && hall_present(p)
                 && !p->view.trial.captive && !p->view.trial.cast) // A fogoly nem tudna felelni rá
            begin(p);
        return;
    }
    t->left--;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (inside(p, i))
            step(p, i);
    int all = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        all |= inside(p, i) << i;
    bool done = (t->kind == TRICK_EGGS && t->taken == 15) || (t->kind == TRICK_TOLL && t->taken == 7)
                || (t->kind == TRICK_BASIN && (t->taken & all) == all)
                || (t->kind == TRICK_BOMB && !inside(p, t->who));
    if (t->left && !done)
        return;
    if (!done)
        finish(p);
    *t = (TrickView){ 0 };
    p->tricks.wait = p->view.mobs[0].hp * 2 < p->view.mobs[0].max_hp ? WAIT * 3 / 4 : WAIT;
    if (grade_rule(p, RULE_TRICKS))
        p->tricks.wait /= 3;
}

const char *trick_text(const TrickView *t, int local)
{
    static const char *const texts[TRICK_COUNT] = {
        NULL, "Taposd el a tojásokat!", "Ki az olvadt vasból!", "Csend jön... készülj!", "Ússz a sodrás ellen!",
        "Bomba! El a vivőtől!", "Maradj a holdfényben!", "Fizess a három kőnél!", "Libák! Állj üres sávba",
        "Zárunk! Befelé a körbe", "Gurulj át a hangon!", "Mosd le a sót a dézsában!", "Ki a fénysugárból!"
    };
    if (t->kind == TRICK_HUSH && t->span - t->left >= HUSH_WARN - 6)
        return "NE MOZDULJ!";
    if (t->kind == TRICK_BOMB && t->who == local)
        return "Nálad a bomba! Vidd neki";
    if (t->kind == TRICK_BASIN && t->taken & 1 << local)
        return "Tiszta vagy";
    return t->kind < TRICK_COUNT ? texts[t->kind] : NULL;
}
