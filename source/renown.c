#include "renown.h"

#include <stddef.h>

#include "fates.h"
#include "look.h"
#include "repute.h"

Renown renown_mine;

static const uint8_t steps[RANKS] = { 0, 10, 40, 90, 150 };
#define HOME_POINTS 20
#define DAILY_POINTS 8

static uint8_t points[REALMS], percent[REALMS];
static uint16_t today[REALMS];

int renown_land(int quest)
{
    static const uint8_t crews[] = { REGIO_BLACK, REGIO_ASHTRAY, REGIO_ABYSS, REGIO_DESERT };
    int region = quest_region(quest);
    return region == REGIO_GROUP ? crews[(quest - QUEST_GROUPS) / GROUP_STEPS] : region < REALMS ? region : -1;
}

int renown_home(int breed)
{
    return breed == BREED_HORNED ? REGIO_HART : breed == BREED_SHAGGY ? REGIO_FROST : breed == BREED_EARED ? REGIO_GREEN : -1;
}

static int worth(const Quest *q) { return q->group ? 15 : q->prize == PRIZE_CHOICE ? 8 : 4; }

// Amit naponta újra lehet kérni: rövid, egy helyben elintézhető, és már egyszer megvolt.
static bool repeats(const Journal *j, const Quest *q, int land)
{
    return quest_region(q->id) == land && journal_done(j, q->id) && !q->group && q->prize != PRIZE_CHOICE
           && q->kind != Q_TALK && q->kind != Q_RUSH && q->kind != Q_ESCORT && q->kind < Q_EVENT;
}

static int pick_daily(const Journal *j, int land, int day)
{
    uint32_t dice = (day * 31u + land) * 2654435761u >> 8;
    int have = 0;
    // Amíg egy vidéknek a napija nálam van, másikat nem ad.
    for (int i = 0; i < LOG_ROOM; i++)
        if (j->log[i].state & LOG_DAILY && renown_land(j->log[i].id) == land)
            return 0;
    for (int i = 0; i < quest_count; i++)
        have += repeats(j, quest_at(i), land);
    if (!have)
        return 0;
    have = dice % have;
    for (int i = 0; i < quest_count; i++)
        if (repeats(j, quest_at(i), land) && !have--)
            return quest_at(i)->id;
    return 0;
}

bool renown_count(const Journal *j, int level, int breed, int day)
{
    static uint32_t seen;
    uint32_t sum = 2166136261u ^ (level | breed << 8 | day << 16) ^ (uint32_t)fates_mine * 2654435761u;
    for (unsigned i = 0; i < sizeof(*j) / 4; i++)
        sum = (sum ^ ((const uint32_t *)j)[i]) * 16777619u;
    for (unsigned i = 0; i < sizeof(renown_mine) / 4; i++)
        sum = (sum ^ ((const uint32_t *)&renown_mine)[i]) * 16777619u;
    if (sum == seen)
        return false;
    seen = sum;
    int total[REALMS] = { 0 }, all[REALMS] = { 0 }, done[REALMS] = { 0 };
    for (int i = 0; i < quest_count; i++)
    {
        const Quest *q = quest_at(i);
        int land = renown_land(q->id), own = quest_region(q->id) == land;
        if (land < 0)
            continue;
        all[land] += own;
        if (!journal_done(j, q->id))
            continue;
        done[land] += own;
        total[land] += worth(q);
    }
    for (int land = 0; land < REALMS; land++)
    {
        int sum = total[land] + renown_mine.extra[land] + (renown_home(breed) == land ? HOME_POINTS : 0) + repute_land(land);
        points[land] = sum < 0 ? 0 : sum > 255 ? 255 : sum;
        percent[land] = all[land] ? done[land] * 100 / all[land] : 0;
        bool over = renown_mine.day == day && renown_mine.daily >> land & 1;
        today[land] = level < DAILY_LEVEL || over ? 0 : pick_daily(j, land, day);
    }
    journal_repeat(today, REALMS);
    return true;
}

static bool land_ok(int land) { return (unsigned)land < REALMS; }
int renown_points(int land) { return land_ok(land) ? points[land] : 0; }
int renown_percent(int land) { return land_ok(land) ? percent[land] : 0; }
int renown_today(int land) { return land_ok(land) ? today[land] : 0; }

int renown_rank(int land)
{
    int rank = 0;
    while (rank + 1 < RANKS && renown_points(land) >= steps[rank + 1])
        rank++;
    return rank;
}

int renown_next(int land)
{
    int rank = renown_rank(land);
    return rank + 1 < RANKS ? steps[rank + 1] : 0;
}

const char *renown_rank_name(int rank)
{
    static const char *const names[RANKS] = { "Idegen", "Ismerős", "Haver", "Cimbora", "Családtag" };
    return (unsigned)rank < RANKS ? names[rank] : "";
}

int renown_whole(void)
{
    int n = 0;
    for (int land = 0; land < REALMS; land++)
        n += percent[land] == 100;
    return n;
}

void renown_daily(int land, int day)
{
    if (!land_ok(land))
        return;
    if (renown_mine.day != day)
    {
        renown_mine.day = day;
        renown_mine.daily = 0;
    }
    renown_mine.daily |= 1u << land;
    renown_mine.extra[land] = renown_mine.extra[land] > 255 - DAILY_POINTS ? 255 : renown_mine.extra[land] + DAILY_POINTS;
}

int renown_due(void)
{
    for (int land = 0; land < REALMS; land++)
        if (percent[land] == 100 && !(renown_mine.paid >> land & 1))
            return land;
    return -1;
}

const char *renown_title(int title)
{
    static const char *const names[] = {
        "Fűnagykövet", "Fák bizalmasa", "Hivatásos lassú", "Igazoltan paranoid", "Feneketlen gyomor", "Névtelen forrás",
        "Túlpörgött", "Mély gondolkodó", "Tegnapi ember", "Délibábtulajdonos", "Tűzálló egó", "Engedéllyel lebegő",
        "Tizenharmadik gomba", "Víz alatti tenor", "Csendháborító", "Hiteles kísértet", "Kiégett félisten",
        "Az egész világ haverja",
    };
    _Static_assert(sizeof(names) / sizeof(names[0]) == TITLE_WORLD && REALMS == TITLE_WORLD - 1, "Minden vidéknek egy cím");
    return title > 0 && title <= TITLE_WORLD ? names[title - 1] : NULL;
}

bool renown_owned(int title)
{
    return title == TITLE_WORLD ? renown_whole() == REALMS : title > 0 && renown_percent(title - 1) == 100;
}

int renown_shop(int shop)
{
    // A shops.def sorrendjében.
    static const uint8_t lands[] = {
        REGIO_GREEN, REGIO_GREEN, REGIO_GREEN, REGIO_GREEN, REGIO_GREEN, REGIO_GREEN, REGIO_ASH, REGIO_ASH, REGIO_ASH,
        REGIO_ICE, REGIO_ICE, REGIO_ICE, REGIO_FROST, REGIO_NIGHT, REGIO_LAVA, REGIO_GOLD, REGIO_GOLD, REGIO_DESERT,
        REGIO_DESERT, REGIO_DESERT, REGIO_DEEP, REGIO_JUNGLE, REGIO_SMOKE, REGIO_ASHTRAY, REGIO_POCKET, REGIO_HART,
    };
    return (unsigned)shop < sizeof(lands) ? lands[shop] : -1;
}
