// A szelídíthető fajok, színek és a társak fejlődése. A mentés is ezt használja.

#include "tame.h"

#include "content.h"

static const struct
{
    uint8_t species, skill;
    const char *name;
} beasts[] = {
#define BEAST(species, skill, name) { MOB_##species, BEAST_##skill, name },
#include "tame.def"
#undef BEAST
};

static const struct
{
    const char *name;
    uint16_t color;
} hues[TAME_HUES + 1] = {
#define RGB(r, g, b) ((r) | (g) << 5 | (b) << 10)
    { "", 0 }, { "Arany", RGB(31, 25, 5) }, { "Éjfekete", RGB(5, 4, 9) }, { "Rózsaszín", RGB(31, 14, 23) },
    { "Hófehér", RGB(31, 31, 31) }, { "Égkék", RGB(9, 20, 31) }, { "Méregzöld", RGB(8, 28, 6) }, { "Vérvörös", RGB(28, 3, 5) },
#undef RGB
};

static int find(int species)
{
    for (unsigned k = 0; k < sizeof(beasts) / sizeof(beasts[0]); k++)
        if (beasts[k].species == species)
            return k;
    return -1;
}

BeastSkill beast_skill(int species)
{
    int k = find(species);
    return k < 0 ? BEAST_NONE : beasts[k].skill;
}

const char *beast_name(int species)
{
    int k = find(species);
    return k < 0 ? "" : beasts[k].name;
}

const char *beast_color_name(int hue) { return hues[hue <= TAME_HUES ? hue : 0].name; }
uint16_t beast_color(int hue) { return hues[hue <= TAME_HUES ? hue : 0].color; }

const char *beast_text(int species)
{
    static const char *const texts[] = {
        "", "Ráugrik az ellenfeledre", "Lángot köp, többeket is ér", "Fagyot fúj, lassít",
        "Megmérgezi, akit te ütsz", "Eléd áll, véd téged", "Időnként meggyógyít"
    };
    return texts[beast_skill(species)];
}

int beast_stage(int level) { return level >= 20 ? 2 : level >= 10 ? 1 : 0; }
int beast_next(int level) { return level >= TAME_TOP ? 0 : 5 + level * 3; }

bool beast_grow(Beast *b, int points, int limit)
{
    if (!b->species || b->level >= limit || !beast_next(b->level))
        return false;
    bool grew = false;
    b->xp += points;
    while (beast_next(b->level) && b->level < limit && b->xp >= beast_next(b->level))
    {
        b->xp -= beast_next(b->level);
        b->level++;
        grew = true;
    }
    if (!beast_next(b->level) || b->level >= limit)
        b->xp = 0;
    return grew;
}

void flock_clean(Flock *f)
{
    for (int k = 0; k < TAME_MAX; k++)
    {
        Beast *b = &f->list[k];
        if (!beast_skill(b->species) || !b->hue || b->hue > TAME_HUES || !b->level || b->level > TAME_TOP)
            *b = (Beast){ 0 };
        else if (b->xp > beast_next(b->level))
            b->xp = 0;
    }
    if (f->active > TAME_MAX || (f->active && !f->list[f->active - 1].species))
        f->active = 0;
    if (f->last > FLOCK_PET + 7) // Hogy megvan-e még, az híváskor derül ki
        f->last = 0;
}
