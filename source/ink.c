#include "ink.h"

#include <stdlib.h>
#include <string.h>

#include "regions.h"

#define CELL  4095
#define COLOR 12
#define START (1 << 14)
_Static_assert(REGION_WIDTH <= CELL && WORLD_END <= CELL, "A mező tizenkét biten fér el");

Ink ink_mine;

// --- Küldés ---
enum { VERSIONS = 8, HEAD = 255, HEAD_EVERY = 8, FAREWELL = 12 };
static int version;       // Nő, ha a pontok sorszáma elcsúszott: a társak elölről kezdik
static int fresh, turn;   // Eddig ment már el egyszer; az ismétlésben itt tart
static int again;          // Ennyi ismétlés megy még sietve: rossz vételnél se kelljen sokat várni
static int since_head = HEAD_EVERY, farewell; // Az üres rajzot is meg kell mondani párszor

static struct
{
    Ink ink;
    uint8_t got[(INK_POINTS + 7) / 8];
    int8_t version;
} mates[INK_MATES];
static int news = -1;

static bool starts(const Ink *ink, int i) { return ink->list[i].x & START; }

void ink_clean(Ink *ink)
{
    bool good = ink->count <= INK_POINTS;
    for (int i = 0; good && i < ink->count; i++)
        good = (ink->list[i].x & CELL) < REGION_WIDTH && ink->list[i].z < WORLD_END && !(ink->list[i].x & ~(START * 2 - 1))
               && (ink->list[i].x >> COLOR & 3) < INK_COLORS && (i || starts(ink, i));
    if (!good)
        ink->count = 0;
    ink->spare = 0;
    memset(ink->list + ink->count, 0, (INK_POINTS - ink->count) * sizeof(InkPoint));
}

static void add(int bits, int x, int z)
{
    Ink *ink = &ink_mine;
    if (x < 0 || z < 0 || x >= REGION_WIDTH || z >= WORLD_END)
        return;
    if (ink->count == INK_POINTS)
    {
        // Betelt: a legrégebbi vonal megy. Ha csak ez az egy van, az eleje kopik.
        int cut = 1;
        while (cut < ink->count && !starts(ink, cut))
            cut++;
        if (cut == ink->count)
            cut = 8;
        ink_renew();
        ink->count -= cut;
        memmove(ink->list, ink->list + cut, ink->count * sizeof(InkPoint));
        if (ink->count)
            ink->list[0].x |= START;
    }
    if (fresh > ink->count)
        fresh = ink->count;
    ink->list[ink->count++] = (InkPoint){ x | bits, z };
}

void ink_begin(int color, int x, int z) { add(START | color << COLOR, x, z); }

bool ink_to(int x, int z, int step)
{
    Ink *ink = &ink_mine;
    if (!ink->count)
        return false;
    InkPoint *last = &ink->list[ink->count - 1];
    int bx = last->x & CELL, bz = last->z, color = last->x & 3 << COLOR;
    if (abs(x - bx) < step && abs(z - bz) < step)
        return false;
    // Ha egyenesen megy tovább, az előző pont fölösleges.
    if (!starts(ink, ink->count - 1) && ink->count > 1)
    {
        int ax = last[-1].x & CELL, az = last[-1].z;
        int cross = (bx - ax) * (z - az) - (bz - az) * (x - ax), dot = (bx - ax) * (x - bx) + (bz - az) * (z - bz);
        int length = abs(x - ax) + abs(z - az);
        if (abs(cross) * 2 <= length * step && dot > 0)
            ink->count--;
    }
    add(color, x, z);
    return true;
}

void ink_undo(void)
{
    Ink *ink = &ink_mine;
    while (ink->count && !starts(ink, --ink->count))
        ;
    if (fresh > ink->count)
        fresh = ink->count;
    since_head = HEAD_EVERY;
    farewell = FAREWELL;
}

void ink_renew(void)
{
    version = (version + 1) % VERSIONS;
    fresh = turn = 0;
    since_head = HEAD_EVERY;
    farewell = FAREWELL;
}

static bool got(int mate, int i) { return mates[mate].got[i / 8] >> i % 8 & 1; }

int ink_count(int who) { return who < 0 ? ink_mine.count : mates[who].ink.count; }

bool ink_line(int who, int i, int from[2], int to[2], int *color)
{
    const Ink *ink = who < 0 ? &ink_mine : &mates[who].ink;
    const InkPoint *b = &ink->list[i], *a = starts(ink, i) || !i ? b : b - 1;
    if (who >= 0 && (!got(who, i) || !got(who, a - ink->list)))
        return false;
    from[0] = a->x & CELL;
    from[1] = a->z;
    to[0] = b->x & CELL;
    to[1] = b->z;
    *color = b->x >> COLOR & 3;
    return true;
}

// --- Hálózat ---

bool ink_wants(void) { return ink_mine.count || farewell; }
bool ink_fresh(void) { return ink_mine.count && (fresh < ink_mine.count || again); }

bool ink_next(uint8_t *page, uint8_t *part, uint8_t piece[4])
{
    int count = ink_mine.count;
    if (!ink_wants())
        return false;
    *page = INK_PAGE + version;
    if (++since_head > HEAD_EVERY || !count)
    {
        since_head = 0;
        if (farewell)
            farewell--;
        *part = HEAD;
        memset(piece, 0, 4);
        piece[0] = count;
        return true;
    }
    int i;
    if (fresh < count)
    {
        i = fresh++;
        again = again + 3 > 3 * count ? 3 * count : again + 3;
    }
    else
    {
        // Páros hosszú körben mindig ugyanaz a pont eshetne a rossz pillanatra.
        turn = (turn + 1) % (count | 1);
        i = turn < count ? turn : 0;
        if (again)
            again--;
    }
    *part = i;
    memcpy(piece, &ink_mine.list[i], 4);
    return true;
}

void ink_forget(int mate)
{
    memset(&mates[mate], 0, sizeof(mates[mate]));
    mates[mate].version = -1;
    if (news == mate)
        news = -1;
}

void ink_take(int mate, int page, int part, const uint8_t piece[4])
{
    int v = page - INK_PAGE;
    if ((unsigned)mate >= INK_MATES || (unsigned)v >= VERSIONS)
        return;
    if (mates[mate].version != v)
    {
        ink_forget(mate);
        mates[mate].version = v;
    }
    Ink *ink = &mates[mate].ink;
    if (part == HEAD)
    {
        if (piece[0] > INK_POINTS)
            return;
        for (int i = piece[0]; i < ink->count; i++)
            mates[mate].got[i / 8] &= ~(1 << i % 8);
        ink->count = piece[0];
        return;
    }
    InkPoint p;
    memcpy(&p, piece, 4);
    // Egy hibás csomag ne rajzolhasson a világon kívülre.
    if (part >= INK_POINTS || (p.x & CELL) >= REGION_WIDTH || p.z >= WORLD_END || p.x & ~(START * 2 - 1)
        || (p.x >> COLOR & 3) >= INK_COLORS || (!part && !(p.x & START)))
        return;
    if (p.x & START && !(part < ink->count && got(mate, part)))
        news = mate;
    ink->list[part] = p;
    mates[mate].got[part / 8] |= 1 << part % 8;
    if (ink->count <= part)
        ink->count = part + 1;
}

int ink_news(void)
{
    int who = news;
    news = -1;
    return who;
}
