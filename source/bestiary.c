#include "bestiary.h"

#include <stddef.h>
#include <string.h>

#include "content.h"
#include "packs.h"

Bestiary book_mine;
uint16_t book_more[BOOK_MORE];

static uint16_t *count_of(int mob)
{
    if (mob <= 0 || mob >= BOOK_SPECIES + BOOK_MORE)
        return NULL;
    return mob < BOOK_SPECIES ? &book_mine.kills[mob] : &book_more[mob - BOOK_SPECIES];
}

const char *book_text(int mob)
{
    switch (mob)
    {
#define BOOK(key, text) case MOB_##key: return text;
#include "bestiary.def"
#undef BOOK
    }
    return NULL;
}

void book_clean(Bestiary *b, uint16_t more[BOOK_MORE])
{
    for (int i = 0; i < BOOK_MORE; i++)
        if (!content_mob(BOOK_SPECIES + i))
            more[i] = 0;
    for (int i = 0; i < BOOK_SPECIES; i++)
        if (!content_mob(i))
            b->kills[i] = 0;
}

int book_kills(int mob) { return count_of(mob) ? *count_of(mob) : 0; }

int book_need(int mob, int star)
{
    // A nagyokból, a nevesítettekből és a kincsvakondból kevesebb jár.
    static const uint8_t many[BOOK_STARS + 1] = { 0, 1, 25, 100 }, few[BOOK_STARS + 1] = { 0, 1, 3, 8 };
    const MobDef *def = content_mob(mob);
    if (!def || star < 0 || star > BOOK_STARS)
        return 0;
    return ((mob >= RARE_FIRST && mob <= RARE_LAST) || mob == MOB_MOLE || def->hp >= 250 ? few : many)[star];
}

int book_stars(int mob)
{
    int star = 0;
    while (star < BOOK_STARS && content_mob(mob) && book_kills(mob) >= book_need(mob, star + 1))
        star++;
    return star;
}

int book_note(int mob)
{
    if (!content_mob(mob) || !count_of(mob))
        return 0;
    int before = book_stars(mob);
    if (*count_of(mob) < UINT16_MAX)
        ++*count_of(mob);
    int after = book_stars(mob);
    return after > before ? after : 0;
}

int book_garas(int star)
{
    return star == 1 ? 15 : star == 2 ? 60 : star == 3 ? 200 : 0;
}

int book_total(void)
{
    int stars = 0;
    for (int i = 0; i < content_mob_count; i++)
        stars += book_stars(content_mobs[i].id);
    return stars;
}

int book_max(void) { return content_mob_count * BOOK_STARS; }

const char *book_title(int stars)
{
    static const struct { uint8_t stars; const char *name; } titles[] = {
        { 0, "Zöldfülű" }, { 10, "Bottal piszkáló" }, { 25, "Szörnyismerő" }, { 45, "Fajgyűjtő" },
        { 75, "Rémek réme" }, { 110, "Élő lexikon" }, { 150, "A Könyv szerzője" },
    };
    int k = sizeof(titles) / sizeof(titles[0]) - 1;
    if (stars >= book_max())
        return "Mindenki ellensége";
    while (k && stars < titles[k].stars)
        k--;
    return titles[k].name;
}
