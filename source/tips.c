#include "tips.h"

#include <stddef.h>

#include "net_party.h"

static int now = -1, left, gap, idle, fought;

static const char *const texts[TIP_COUNT] = {
    [TIP_WALK] = "Nyilak: séta, L/R: kamera",
    [TIP_GOAL] = "Arany pont: ott a dolgod",
    [TIP_STRIKE] = "Tartsd az A-t villanásig!",
    [TIP_ROLL] = "Kör a földön? Y: gurulj!",
    [TIP_LOCK] = "X: befogod az ellenfelet",
    [TIP_DRINK] = "Kevés élet? Igyál!",
    [TIP_SKILL] = "Bökj egy képességre!",
    [TIP_REST] = "Nyugalomban gyógyulsz",
};

const char *tips_text(int tip) { return texts[tip]; }

void tips_reset(void)
{
    now = -1;
    left = idle = fought = 0;
    gap = 90; // Előbb nézzen körül
}

static bool wanted(int tip, const TipView *v)
{
    switch (tip)
    {
        case TIP_DRINK: return v->fight && v->weak && v->potion;
        case TIP_ROLL: return v->fight && v->danger;
        case TIP_STRIKE: return v->fight;
        case TIP_SKILL: return fought > 240 && v->fight && v->skill;
        case TIP_LOCK: return fought > 480 && v->fight && !v->locked;
        case TIP_REST: return !v->fight && v->hurt;
        case TIP_WALK: return !v->fight && idle > 120;
        case TIP_GOAL: return !v->fight && v->moving;
        default: return false;
    }
}

// Amit megtett, azt tudja.
static int learned(const TipView *v)
{
    if (v->action == PERFECT) return 1 << TIP_STRIKE;
    if (v->action == EVADE) return 1 << TIP_ROLL;
    if (v->action == DRINK) return 1 << TIP_DRINK;
    if (v->action >= X_SKILL && v->action < X_SKILL + SKILL_SLOTS) return 1 << TIP_SKILL;
    return (v->locked ? 1 << TIP_LOCK : 0) | (v->moving ? 1 << TIP_WALK : 0);
}

const char *tips_update(const TipView *v, uint8_t *seen)
{
    // A sürgős előbb, a ráérős utóbb.
    static const uint8_t order[TIP_COUNT] = { TIP_DRINK, TIP_ROLL, TIP_STRIKE, TIP_SKILL, TIP_LOCK, TIP_REST, TIP_WALK, TIP_GOAL };
    if (v->level < 1 || v->level > TIPS_LEVEL)
        return NULL;
    *seen |= learned(v);
    idle = v->moving ? 0 : idle + (idle < 1000);
    if (v->fight)
        fought += fought < 1000;
    if (now >= 0)
    {
        if (left-- > 0 && v->quiet)
            return texts[now];
        now = -1;
        gap = TIP_GAP;
        return NULL;
    }
    if (gap)
    {
        gap--;
        return NULL;
    }
    for (int k = 0; k < TIP_COUNT && v->quiet; k++)
        if (!(*seen >> order[k] & 1) && wanted(order[k], v))
        {
            now = order[k];
            *seen |= 1 << now;
            left = TIP_FRAMES;
            return texts[now];
        }
    return NULL;
}
