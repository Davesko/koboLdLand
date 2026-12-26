#include "fates.h"

#include <string.h>

#include "boons.h"
#include "fx.h"

uint64_t fates_mine;

static int field(uint64_t all, int fate) { return all >> fate * FATE_BITS & 7; }

uint64_t fates_clean(uint64_t saved)
{
    uint64_t good = saved & 3ull << 62; // Az eskü, lásd repute.c
    for (int f = 0; f < FATES; f++)
    {
        int pick = field(saved, f) & 3;
        if (pick && fate_defs[f].options[pick - 1].label)
            good |= (uint64_t)field(saved, f) << f * FATE_BITS;
    }
    return good;
}

int fate_of(int quest)
{
    for (int f = 0; f < FATES; f++)
        if (fate_defs[f].quest == quest)
            return f;
    return -1;
}

int fate_pick(int fate) { return field(fates_mine, fate) & 3; }
bool fate_paid(int fate) { return field(fates_mine, fate) & 4; }

const FateOption *fate_choice(int fate)
{
    int pick = fate_pick(fate);
    return pick ? &fate_defs[fate].options[pick - 1] : NULL;
}

bool fate_open(int fate, int pick)
{
    if ((unsigned)fate >= FATES || pick < 1 || pick > FATE_OPTIONS)
        return false;
    const FateOption *o = &fate_defs[fate].options[pick - 1];
    return o->label && (!o->pick || fate_pick(o->after) == o->pick);
}

bool fate_decide(int fate, int pick)
{
    if (!fate_open(fate, pick) || fate_pick(fate))
        return false;
    fates_mine |= (uint64_t)pick << fate * FATE_BITS;
    return true;
}

bool fate_settle(int fate)
{
    if (!fate_pick(fate) || fate_paid(fate))
        return false;
    fates_mine |= 4ull << fate * FATE_BITS;
    return true;
}

int fate_soul(int soul)
{
    int n = 0;
    for (int f = 0; f < FATES; f++)
        n += fate_pick(f) && fate_choice(f)->soul == soul;
    return n;
}

bool fate_rune_ready(int rune)
{
    static const uint8_t pairs[SOULS][2] = { { SOUL_HEART, SOUL_PURSE }, { SOUL_HEART, SOUL_TRICK }, { SOUL_PURSE, SOUL_TRICK } };
    if (rune >= RUNE_PURE)
        return fate_soul(rune - RUNE_PURE) >= SOUL_PURE;
    if (rune >= RUNE_KIND)
        return fate_rune_ready(pairs[rune - RUNE_KIND][0]) && fate_rune_ready(pairs[rune - RUNE_KIND][1]);
    return fate_soul(rune) >= SOUL_NEEDS;
}

const char *soul_name(int soul)
{
    static const char *const names[SOULS] = { "Szív", "Zseb", "Csel" };
    return names[soul];
}

int fates_soul(void)
{
    int best = 0, sum = 0, ties = 0;
    for (int t = 0; t < SOULS; t++)
    {
        int n = fate_soul(t);
        sum += n;
        if (n > fate_soul(best))
            best = t;
    }
    for (int t = 0; t < SOULS; t++)
        ties += fate_soul(t) == fate_soul(best);
    return sum < 2 ? FATES_NEW : ties > 1 ? FATES_MIXED : best;
}

const char *fates_title(void)
{
    static const char *const names[SOULS] = { "Jólelkű marha", "Zsebes szemét", "Sunyi rohadék" };
    int soul = fates_soul();
    return soul == FATES_NEW ? "Ismeretlen kobold" : soul == FATES_MIXED ? "Kiismerhetetlen" : names[soul];
}

const char *const *fate_greet(const char *npc)
{
    for (int f = 0; f < FATES; f++) // Akit több döntés is érint, a későbbit emlegeti
        if (fate_pick(FATES - 1 - f) && !strcmp(fate_defs[FATES - 1 - f].who, npc))
            return fate_choice(FATES - 1 - f)->greet;
    return NULL;
}

void fate_jewel(int id, int level, Item *out)
{
    Rng rng;
    rng_init(&rng, id * 7919u + level);
    item_make(&rng, id, RARITY_HEROIC, fx_clamp(level, content_item(id)->min_level, LEVEL_MAX), out);
}

bool fate_item(int fate, int level, Item *out)
{
    const FateOption *o = fate_choice(fate);
    if (!o || !o->item)
        return false;
    fate_jewel(o->item, level, out);
    return true;
}
