#include "rover_ties.h"

#include <stddef.h>

#include "content.h"
#include "fates.h"
#include "repute.h"
#include "stats.h"

RoverTies rovers_mine;

static const RoverDef defs[ROVERS] = {
    { "Csorba Csaba", BREED_HORNED, CLASS_WARRIOR, SOUL_HEART, 100 },
    { "Nyűgös Nóra", BREED_EARED, CLASS_HUNTER, SOUL_PURSE, 108 },
    { "Pernye Pista", BREED_SHAGGY, CLASS_MAGE, SOUL_TRICK, 92 },
    { "Kotyvasz Kata", BREED_SHAGGY, CLASS_SHAMAN, SOUL_HEART, 96 },
    { "Suhanc Samu", BREED_EARED, CLASS_ROGUE, SOUL_TRICK, 104 },
    { "Fal Ferenc", BREED_HORNED, CLASS_WARDEN, SOUL_PURSE, 88 },
    { "Balta Bözsi", BREED_SHAGGY, CLASS_WARRIOR, SOUL_TRICK, 112 },
    { "Célzó Cili", BREED_HORNED, CLASS_HUNTER, SOUL_HEART, 90 },
    { "Hályog Huba", BREED_EARED, CLASS_MAGE, SOUL_PURSE, 116 },
    { "Pálinkás Pál", BREED_HORNED, CLASS_SHAMAN, SOUL_TRICK, 84 },
    { "Zsebes Zsófi", BREED_SHAGGY, CLASS_ROGUE, SOUL_PURSE, 98 },
    { "Gödör Gizi", BREED_EARED, CLASS_WARDEN, SOUL_HEART, 102 },
    { "Rozsda Rezső", BREED_EARED, CLASS_WARRIOR, SOUL_PURSE, 80 },
    { "Tévedő Tivadar", BREED_SHAGGY, CLASS_HUNTER, SOUL_TRICK, 94 },
    { "Izzó Ilona", BREED_HORNED, CLASS_MAGE, SOUL_HEART, 110 },
    { "Mumus Máté", BREED_EARED, CLASS_ROGUE, SOUL_HEART, 106 },
};

const RoverDef *rover_def(int who) { return (unsigned)who < ROVERS ? &defs[who] : NULL; }

int rover_level(int who, int level)
{
    int own = (level * defs[who].zeal + 50) / 100;
    return own < 1 ? 1 : own > LEVEL_MAX ? LEVEL_MAX : own;
}

KoboldLook rover_look(int who)
{
    Rng rng;
    rng_init(&rng, 7001 + who * 9176);
    KoboldLook look = look_random(&rng);
    look_set_breed(&look, defs[who].breed);
    return look;
}

// A kasztjának való tárgyak közül a legjobb, amit már hordhat. Mindenkinél másik nyer.
static int best_item(int who, int level, int slot)
{
    const ClassDef *c = content_class(defs[who].class_id);
    int best = 0, best_score = -1;
    for (int i = 0; i < content_item_count; i++)
    {
        const ItemDef *d = &content_items[i];
        if ((int)d->slot != slot || d->min_level > level || d->kind == KIND_ANY || !(c->kinds >> d->kind & 1))
            continue;
        int score = d->min_level / 4 * 16 + (d->id * 7 + who * 5) % 16;
        if (score > best_score)
        {
            best_score = score;
            best = d->id;
        }
    }
    return best;
}

int rover_weapon(int who, int level) { return best_item(who, level, SLOT_WEAPON); }
int rover_armor(int who, int level, int slot) { return best_item(who, level, slot); }

static int8_t bound(int v) { return v < -100 ? -100 : v > 100 ? 100 : v; }

void rover_ties_clean(RoverTies *t)
{
    for (int i = 0; i < ROVERS; i++)
    {
        RoverTie *a = &t->tie[i];
        a->bond = bound(a->bond);
        if (a->deed >= DEEDS)
            a->deed = DEED_NONE;
        if (a->level > LEVEL_MAX)
            a->level = LEVEL_MAX;
    }
}

void rover_meet(RoverTies *t, int who, int level)
{
    RoverTie *a = &t->tie[who];
    if (a->met < 255)
        a->met++;
    if (level > a->level) // Visszafelé senki sem nő
        a->level = level;
    if (!a->deed)
        a->deed = DEED_MET;
}

void rover_deed(RoverTies *t, int who, int deed)
{
    static const int8_t weight[DEEDS] = {
        [DEED_AIDED] = 10, [DEED_LIFTED] = 18, [DEED_LEFT] = -8, [DEED_LOOTED] = -40, [DEED_INSULTED] = -15,
        [DEED_SMOKED] = 5, [DEED_LENT] = 12, [DEED_REPAID] = 6, [DEED_STOLEN] = -6, [DEED_SETTLED] = 4, [DEED_GIFT] = 2,
    };
    RoverTie *a = &t->tie[who];
    a->bond = bound(a->bond + weight[deed]);
    // Az adósság és a lopás addig él, amíg nem rendezik.
    bool open = a->deed == DEED_LENT || a->deed == DEED_STOLEN;
    bool closes = deed == DEED_REPAID || deed == DEED_SETTLED || deed == DEED_LOOTED;
    if (!open || closes)
        a->deed = deed;
}

int rover_mood(const RoverTies *t, int who, int soul)
{
    int bond = t->tie[who].bond, own = defs[who].soul;
    return bound(bond + (soul == own ? 12 : soul >= 0 && repute_foe(own) == soul ? -12 : 0));
}

const char *rover_bond_name(int bond)
{
    return bond <= -60 ? "Haragos" : bond <= BOND_FOE ? "Nem bír" : bond < 10 ? "Ismerős" : bond < BOND_FRIEND ? "Bír"
           : bond < 70 ? "Haver" : "Cimbora";
}

int rover_loan(int level) { return 10 + level * 3; }
int rover_theft(int level) { return 6 + level * 2; }
int rover_purse(int level) { return 12 + level * 3; }
int rover_present(int level) { return 15 + level * 4; }
