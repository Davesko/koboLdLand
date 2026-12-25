#include "trial.h"

#include <stdio.h>

#include "net_party.h"
#include "regions.h"

#define FIRST_GRAB  (12 * 60)
#define NEXT_GRAB   (20 * 60)
#define FIRST_CHANT (22 * 60)
#define NEXT_CHANT  (30 * 60)

static bool present(const NetParty *p, int i)
{
    const PlayerPacket *a = &p->view.players[i];
    return a->id && a->zone == p->view.zone && habitat(a->x / 16, a->y / 16) == p->area
           && fighter_alive(&p->heroes[i]);
}

void trial_begin(NetParty *p)
{
    TrialView *t = &p->view.trial;
    *t = (TrialView){ .mode = t->mode, .rage = TRIAL_RAGE };
    p->trial = (TrialHost){ .grab = FIRST_GRAB, .chant = FIRST_CHANT };
}

int trial_size(const NetParty *p)
{
    int n = hall_present(p);
    if (p->view.trial.mode == TRIAL_GROUP && n < TRIAL_HANDS)
        n = TRIAL_HANDS;
    return n < 1 ? 1 : n;
}

// A csapat ellen úgy másfél-két percig bírja, ha jól játszanak: legyen idő a
// próbákra, de a bőszülésig is le lehessen győzni.
int trial_health(const NetParty *p, int hall)
{
    // A fajok életereje nem egyforma: ezek hozzák a csarnokok nehézségét a szintjükhöz.
    static const uint16_t story[HALL_COUNT] = { 180, 117, 139, 110, 126, 104, 100, 111, 100, 59, 57, 54 };
    static const uint16_t group[HALL_COUNT] = { 450, 380, 320, 420, 350, 310, 440, 420, 170, 160, 135, 115 };
    if (p->view.trial.mode == TRIAL_GROUP)
        return group[hall];
    return story[hall];
}

bool trial_held(const NetParty *p, int i) { return p->view.trial.captive == i + 1; }

static void grab(NetParty *p)
{
    TrialView *t = &p->view.trial;
    int who[NET_MAX_PLAYERS], n = 0;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (present(p, i))
            who[n++] = i;
    if (!n)
        return;
    t->captive = who[rng_range(&p->rng, 0, n - 1)] + 1;
    t->wake = 0;
}

static void hold_captive(NetParty *p)
{
    TrialView *t = &p->view.trial;
    int c = t->captive - 1;
    Fighter *hero = &p->heroes[c];
    const PlayerPacket *a = &p->view.players[c];
    bool helped = false;
    if (!present(p, c))
    {
        t->captive = t->wake = 0;
        return;
    }
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        const PlayerPacket *b = &p->view.players[i];
        int dx = a->x - b->x, dy = a->y - b->y;
        helped |= i != c && present(p, i) && dx * dx + dy * dy <= TRIAL_HOLD * TRIAL_HOLD;
    }
    if (helped && ++t->wake >= TRIAL_WAKE)
    {
        t->captive = t->wake = 0;
        party_event(p, c, EVENT_FREE);
        return;
    }
    if (!helped && t->wake)
        t->wake--;
    if (p->trial.clock % 60 == 0)
    {
        int loss = hero->stats.value[STAT_HP] / TRIAL_DOOM + 1;
        hero->hp = hero->hp > loss ? hero->hp - loss : 0;
    }
}

// Letelt a varázslat: mindenkit elsöpör, kitérni sem lehet előle.
static void doom(NetParty *p)
{
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        if (present(p, i))
            p->heroes[i].hp = 0;
}

bool trial_tick(NetParty *p)
{
    TrialView *t = &p->view.trial;
    TrialHost *h = &p->trial;
    ArenaMob *boss = &p->view.mobs[0];
    t->fight = t->mode == TRIAL_GROUP && p->view.wave == 2 && boss->hp && boss_kind(boss->kind)
               && p->minds[0].state == MOB_HUNT;
    if (!t->fight)
    {
        t->captive = t->cast = t->wake = t->hands = 0;
        return false;
    }
    if (++h->clock % 60 == 0 && t->rage && --t->rage == 0)
        p->enemy[0].stats.value[STAT_ATTACK] *= 3;

    // Egyszerre csak az egyik próba tart, és egyik sem kezdődik csapás vagy trükk közben.
    bool busy = boss->warning || p->view.live.trick.kind;
    if (t->captive)
        hold_captive(p);
    else if (h->grab)
        h->grab--;
    else if (!t->cast && !busy)
    {
        grab(p);
        h->grab = NEXT_GRAB;
    }
    if (t->cast)
    {
        t->cast = (--h->left + 14) / 15;
        if (!t->cast)
        {
            t->hands = 0;
            doom(p);
        }
    }
    else if (h->chant)
        h->chant--;
    else if (!t->captive && !busy)
    {
        h->chant = NEXT_CHANT;
        h->left = TRIAL_CAST * 60;
        t->cast = TRIAL_CAST * 4;
        t->hands = 0;
    }
    return t->cast;
}

void trial_struck(NetParty *p, int i)
{
    TrialView *t = &p->view.trial;
    if (!t->cast)
        return;
    t->hands |= 1 << i;
    if (__builtin_popcount(t->hands) < TRIAL_HANDS)
        return;
    for (int k = 0; k < NET_MAX_PLAYERS; k++)
        if (t->hands & 1 << k)
        {
            party_mana(p, k, 15);
            party_event(p, k, EVENT_BREAK);
        }
    t->cast = t->hands = 0;
    p->trial.left = 0;
    p->swing[0] = 150; // Megszédült: ilyenkor lehet jól megütni
}

const char *trial_text(const TrialView *t, int local)
{
    static char text[64];
    if (!t->fight)
        return NULL;
    if (t->captive == local + 1)
        return "Fogságban! Egy társ kiszabadíthat";
    if (t->cast)
    {
        snprintf(text, sizeof(text), "Törjétek meg képességgel! %d/%d  %d mp",
                 __builtin_popcount(t->hands), TRIAL_HANDS, (t->cast + 3) / 4);
        return text;
    }
    if (t->captive)
    {
        snprintf(text, sizeof(text), "Társad fogságban! Állj mellé %d%%", t->wake * 100 / TRIAL_WAKE);
        return text;
    }
    if (!t->rage)
        return "Bőszül! Végezzetek vele!";
    if (t->rage <= 20)
    {
        snprintf(text, sizeof(text), "Bőszülés %d mp múlva", t->rage);
        return text;
    }
    return NULL;
}
