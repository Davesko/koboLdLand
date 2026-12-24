#include "hall.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fx.h"
#include "maps.h"
#include "net_party.h"
#include "regions.h"

static const uint8_t goals[HALL_COUNT][2] = {
    { GOAL_GATHER, GOAL_NONE },   // Spórakert
    { GOAL_HOLD, GOAL_NONE },     // Salakverem
    { GOAL_RUNES, GOAL_NONE },    // Dérkripta
    { GOAL_GATHER, GOAL_HOLD },   // Mélyharang
    { GOAL_RUNES, GOAL_HOLD },    // Tűzkereszt
    { GOAL_RUNES, GOAL_GATHER },  // Holdtorony
    { GOAL_GATHER, GOAL_RUNES },  // Vámház
    { GOAL_HOLD, GOAL_GATHER },   // Behajtóiroda
    { GOAL_PLATES, GOAL_RUNES },  // Záróra
    { GOAL_RUNES, GOAL_PLATES },
    { GOAL_PLATES, GOAL_GATHER },
    { GOAL_HOLD, GOAL_PLATES },
};

// Az első kettő az elején jön, fél élet alatt mind a négy.
static const uint8_t blows[HALL_COUNT][4] = {
    { BLOW_NEAR, BLOW_MARKS, BLOW_NEAR, BLOW_HALF },
    { BLOW_NEAR, BLOW_CROSS, BLOW_NEAR, BLOW_MARKS },
    { BLOW_MARKS, BLOW_DONUT, BLOW_HALF, BLOW_DONUT },
    { BLOW_DONUT, BLOW_MARKS, BLOW_DONUT, BLOW_HALF },
    { BLOW_CROSS, BLOW_MARKS, BLOW_CROSS, BLOW_NEAR },
    { BLOW_NEAR, BLOW_HALF, BLOW_NEAR, BLOW_CROSS },
    { BLOW_HALF, BLOW_SOAK, BLOW_MARKS, BLOW_CROSS },
    { BLOW_MARKS, BLOW_NEAR, BLOW_SOAK, BLOW_CROSS },
    { BLOW_SOAK, BLOW_CROSS, BLOW_DONUT, BLOW_HALF },
    { BLOW_BELT, BLOW_NEAR, BLOW_BELT, BLOW_DONUT },
    { BLOW_MARKS, BLOW_HALF, BLOW_BELT, BLOW_SOAK },
    { BLOW_CROSS, BLOW_BELT, BLOW_MARKS, BLOW_SOAK },
};

int hall_goal(int hall, int wave)
{
    return wave < 2 ? goals[hall][wave] : GOAL_NONE;
}

void hall_point(int goal, int i, int *x, int *z)
{
    static const int8_t corners[4][2] = { { -5, -5 }, { 5, -5 }, { 5, 5 }, { -5, 5 } };
    static const int8_t spread[HALL_POINTS][2] = { { -7, -7 }, { 7, -7 }, { 0, -8 },
                                                   { -7, 7 }, { 7, 7 }, { 0, 5 } };
    *x = *z = 0;
    if (goal == GOAL_RUNES)
        *x = corners[i & 3][0] * 16, *z = corners[i & 3][1] * 16;
    else if (goal == GOAL_GATHER)
        *x = spread[i % HALL_POINTS][0] * 16, *z = spread[i % HALL_POINTS][1] * 16;
    else if (goal == GOAL_PLATES)
        *x = i ? 104 : -104;
}

static bool inside(const NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    return a->id && a->zone == p->view.zone && habitat(a->x / 16, a->y / 16) == p->area;
}

const char *hall_elsewhere(const HostPacket *v, int x, int z)
{
    static char text[64];
    int here = dungeon(habitat(x, z));
    for (int m = 0; m < WAVE_COUNT && here; m++)
    {
        int there = v->mobs[m].hp ? dungeon(habitat(v->mobs[m].x / 16, v->mobs[m].y / 16)) : 0;
        if (!there || there == here)
            continue;
        snprintf(text, sizeof(text), "Előbb a társaid: %s", gates[HALL_GATE + 2 * (there - 1)].label);
        return text;
    }
    return NULL;
}

int hall_present(const NetParty *p)
{
    int n = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        n += inside(p, i);
    return n;
}

static int center_x(const NetParty *p)
{
    return inner_x(p->spawn_x / 16) * 16;
}

static bool standing(const NetParty *p, int i, int x, int z, int radius)
{
    const PlayerPacket *a = &p->view.players[i];
    int dx = a->x - center_x(p) - x, dz = a->y - HALL_Z * 16 - z;
    return inside(p, i) && fighter_alive(&p->heroes[i]) && fx_span2(dx, dz, 0, 0) <= radius * radius;
}

void hall_begin(NetParty *p)
{
    HallView *h = &p->view.hall;
    int hall = dungeon(p->area) - 1;
    memset(h, 0, sizeof(*h));
    p->hold = 0;
    if (hall < 0)
        return;
    if (!hall_present(p))
        return;
    const GradeView *g = &p->view.live.grade;
    h->goal = map_live(g) ? map_goal(g->rules[1], p->view.wave) : hall_goal(hall, p->view.wave);
    static const uint8_t need[] = { 0, 4, 12, HALL_POINTS, 5, 0 };
    h->need = need[h->goal];
    // Véletlen sorrend: a négy szám keverése.
    uint8_t runes[4] = { 0, 1, 2, 3 };
    for (int i = 3; i > 0; i--)
    {
        int j = rng_range(&p->rng, 0, i);
        uint8_t t = runes[i];
        runes[i] = runes[j];
        runes[j] = t;
    }
    for (int i = 0; i < 4; i++)
        h->order |= runes[i] << (i * 2);
}

static void step_runes(NetParty *p)
{
    HallView *h = &p->view.hall;
    for (int r = 0; r < 4 && h->done < 4; r++)
    {
        int x, z;
        hall_point(GOAL_RUNES, r, &x, &z);
        if (h->taken & 1 << r)
            continue;
        for (int i = 0; i < NET_MAX_PLAYERS; i++)
        {
            if (!standing(p, i, x, z, GOAL_R))
                continue;
            if ((h->order >> (h->done * 2) & 3) == r)
            {
                h->taken |= 1 << r;
                h->done++;
            }
            else
                h->taken = h->done = 0;
            break;
        }
    }
}

bool hall_tick(NetParty *p)
{
    HallView *h = &p->view.hall;
    if (h->done >= h->need)
        return true;

    bool alone = hall_present(p) < 2;
    int held = 0; // Hány helyen áll valaki
    switch (h->goal)
    {
        case GOAL_RUNES:
            step_runes(p);
            break;
        case GOAL_GATHER:
            for (int k = 0; k < HALL_POINTS; k++)
            {
                int x, z;
                hall_point(GOAL_GATHER, k, &x, &z);
                for (int i = 0; i < NET_MAX_PLAYERS; i++)
                    if (!(h->taken & 1 << k) && standing(p, i, x, z, GOAL_R))
                    {
                        h->taken |= 1 << k;
                        h->done++;
                    }
            }
            break;
        case GOAL_HOLD:
            for (int i = 0; i < NET_MAX_PLAYERS; i++)
                held |= standing(p, i, 0, 0, HOLD_R);
            break;
        case GOAL_PLATES:
            // Egyedül a kő égve marad, és a kettő közt kell futni.
            if (!alone)
                h->taken = 0;
            for (int k = 0; k < 2; k++)
            {
                int x, z;
                hall_point(GOAL_PLATES, k, &x, &z);
                for (int i = 0; i < NET_MAX_PLAYERS; i++)
                    if (standing(p, i, x, z, GOAL_R + 6))
                        h->taken |= 1 << k;
            }
            held = h->taken == 3;
            if (held && alone)
            {
                h->taken = 0;
                h->done++;
                held = 0;
            }
            break;
    }
    if (held && ++p->hold >= COMBAT_FPS)
    {
        p->hold = 0;
        h->done++;
    }
    return h->done >= h->need;
}

static int living(const NetParty *p)
{
    int n = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        n += inside(p, i) && fighter_alive(&p->heroes[i]);
    return n;
}

int hall_windup(NetParty *p)
{
    HallView *h = &p->view.hall;
    const ArenaMob *m = &p->view.mobs[0];
    int hall = hall_index(m->kind);
    bool angry = m->hp * 2 < m->max_hp;
    static const uint8_t time[] = { 0, 48, 66, 60, 72, 52, 110, 64 };
    h->blow = blows[hall][p->blow++ % (angry ? 4 : 2)];
    h->span = time[h->blow];
    if (angry && h->blow != BLOW_SOAK)
        h->span -= 8;
    memset(h->spots, 0, sizeof(h->spots));
    if (h->blow == BLOW_HALF)
    {
        h->spots[0][0] = rng_range(&p->rng, 0, 1) ? 1 : -1;
        if (rng_range(&p->rng, 0, 1))
        {
            h->spots[0][1] = h->spots[0][0];
            h->spots[0][0] = 0;
        }
    }
    else if (h->blow == BLOW_SOAK)
    {
        h->spots[0][0] = rng_range(&p->rng, 0, 1) ? 34 : -34;
        h->spots[0][1] = rng_range(&p->rng, -30, 30);
    }
    else if (h->blow == BLOW_MARKS)
        for (int i = 0; i < NET_MAX_PLAYERS; i++)
        {
            // Az üres helyek az elsőre kerülnek, így nincs kör senki nélkül.
            const PlayerPacket *a = &p->view.players[inside(p, i) ? i : p->target[0]];
            h->spots[i][0] = fx_clamp((a->x - center_x(p)) / 2, -100, 100);
            h->spots[i][1] = fx_clamp((a->y - HALL_Z * 16) / 2, -100, 100);
        }
    return h->span;
}

bool blow_hits(const HallView *h, int boss_x, int boss_z, int x, int z)
{
    int dx = x - boss_x, dz = z - boss_z, d = dx * dx + dz * dz;
    switch (h->blow)
    {
        case BLOW_BELT: return d >= 40*40 && d <= 88*88;
        case BLOW_NEAR:  return d <= BLOW_NEAR_R * BLOW_NEAR_R;
        case BLOW_DONUT: return d > BLOW_DONUT_R * BLOW_DONUT_R;
        case BLOW_CROSS: return abs(x) < BLOW_CROSS_R || abs(z) < BLOW_CROSS_R;
        case BLOW_HALF:  return x * h->spots[0][0] + z * h->spots[0][1] > 0;
        case BLOW_MARKS:
            for (int i = 0; i < NET_MAX_PLAYERS; i++)
            {
                int a = x - h->spots[i][0] * 2, b = z - h->spots[i][1] * 2;
                if (a * a + b * b <= BLOW_MARK_R * BLOW_MARK_R)
                    return true;
            }
            return false;
        case BLOW_SOAK:
        {
            int a = x - h->spots[0][0] * 2, b = z - h->spots[0][1] * 2;
            return a * a + b * b <= BLOW_SOAK_R * BLOW_SOAK_R;
        }
        default: return false;
    }
}

void hall_strike(NetParty *p)
{
    HostPacket *v = &p->view;
    HallView *h = &v->hall;
    ArenaMob *m = &v->mobs[0];
    int cx = center_x(p), cz = HALL_Z * 16, hit = 0;
    bool in_blow[NET_MAX_PLAYERS];
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *a = &v->players[i];
        in_blow[i] = inside(p, i) && fighter_alive(&p->heroes[i])
                     && blow_hits(h, m->x - cx, m->y - cz, a->x - cx, a->y - cz);
        hit += in_blow[i];
    }
    int alive = living(p), want = alive > 1 ? 2 : 1;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        Fighter *hero = &p->heroes[i];
        if (!inside(p, i) || !fighter_alive(hero))
            continue;
        if (h->blow == BLOW_SOAK)
        {
            // Elegen fogták fel: megoszlik. Különben gurulás sem segít.
            if (hit < want)
                fighter_hit(&p->rng, &p->enemy[0], hero, 220);
            else if (in_blow[i])
                fighter_hit(&p->rng, &p->enemy[0], hero, 90 / hit);
            continue;
        }
        if (!in_blow[i])
            continue;
        if (v->rewards[i].evade)
        {
            party_mana(p, i, 12);
            party_event(p, i, EVENT_DODGE);
            continue;
        }
        fighter_hit(&p->rng, &p->enemy[0], hero, 125);
        if (m->kind == MOB_ECHO && h->blow == BLOW_BELT)
            party_ail(p, i, STATUS_SLOW, 25, 72);
        if (m->kind == MOB_BRINE)
            party_ail(p, i, STATUS_POISON, 5, 120);
        if (m->kind == MOB_PRISM && h->blow == BLOW_MARKS)
            hero->mana = hero->mana > 12 ? hero->mana - 12 : 0;
        if (m->kind == MOB_MOTHER)
            party_ail(p, i, STATUS_POISON, 4, 180);
        if (m->kind == MOB_CANTOR)
            hero->mana = hero->mana > 9 ? hero->mana - 9 : 0;
        if (m->kind == MOB_MOON)
            fighter_heal(&p->enemy[0], m->max_hp / 16);
        if (m->kind == MOB_TOLLMAN && v->rewards[i].garas >= 5)
            v->rewards[i].garas -= 5;
    }
    h->blow = BLOW_NONE;
}

const char *hall_goal_text(const HallView *h)
{
    static const char *colors[] = { "piros", "kék", "zöld", "sárga" };
    static char text[64];
    switch (h->goal)
    {
        case GOAL_RUNES:
        {
            // A hátralévő sorrend, így egy pillantás elég.
            int n = 0;
            for (int i = h->done; i < 4; i++)
                n += snprintf(text + n, sizeof(text) - n, "%s%s", i > h->done ? ", " : "",
                              colors[h->order >> (i * 2) & 3]);
            return text;
        }
        case GOAL_HOLD:
            snprintf(text, sizeof(text), "Tartsd a kört %d/%d", h->done, h->need);
            return text;
        case GOAL_GATHER:
            snprintf(text, sizeof(text), "Szedd össze %d/%d", h->done, h->need);
            return text;
        case GOAL_PLATES:
            snprintf(text, sizeof(text), "Mindkét kő égjen %d/%d", h->done, h->need);
            return text;
        default:        return NULL;
    }
}

const char *hall_blow_text(int blow)
{
    static const char *texts[] = { NULL, "Csapás! Távolodj", "Hullám! Bújj hozzá", "Tűz! Le az utakról",
                                   "Át a másik oldalra!", "Ki a körből!", "Álljatok a körbe!", "Ki a vörös gyűrűből!" };
    return (unsigned)blow <= BLOW_BELT ? texts[blow] : NULL;
}
