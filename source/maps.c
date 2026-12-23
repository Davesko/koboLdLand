#include "maps.h"

#include <stdio.h>
#include <string.h>

#include "content.h"
#include "hall.h"
#include "regions.h"

Maps maps_mine;
static TreasureMap running;

// A mag egy-egy tulajdonsága: más só, más, de mindig ugyanaz az eredmény.
static int pick(int seed, int salt, int count)
{
    uint32_t h = (uint32_t)(seed + 1) * 2654435761u ^ (uint32_t)(salt + 1) * 40503u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return h % count;
}

int map_hall(int seed) { return pick(seed, 0, HALL_COUNT); }
int map_lord(int seed) { return pick(seed, 1, HALL_COUNT); }
int map_rule(int seed) { return 1 + pick(seed, 2, RULE_COUNT - 1); }

int map_guard(int seed, int wave, int i)
{
    static const uint8_t small[] = {
        MOB_WOLF, MOB_REEF_CRAB, MOB_EMBER, MOB_LYNX, MOB_SPORE, MOB_GOOSE, MOB_BONES, MOB_SHADE, MOB_MAGMA, MOB_FROST,
        MOB_WISP, MOB_STUMP, MOB_SCORPION, MOB_PUFFER, MOB_BAT, MOB_ANGLER, MOB_HART, MOB_LANTERN, MOB_SCARAB,
        MOB_SANDMAGE, MOB_RIMEWOLF, MOB_THUNDERBIRD,
    };
    static const uint8_t big[] = { MOB_LAVA_GIANT, MOB_WARDEN_ICE, MOB_WILD_PIANO, MOB_STUB };
    // A második hullám közepén óriás áll, a két széle egyforma.
    if (wave == 1 && i == 1)
        return big[pick(seed, 3, sizeof(big))];
    return small[pick(seed, 4 + 2 * wave + (i == 1), sizeof(small))];
}

int map_goal(int seed, int wave)
{
    static const uint8_t goals[] = { GOAL_RUNES, GOAL_HOLD, GOAL_GATHER, GOAL_PLATES };
    int first = pick(seed, 10, 4), second = (first + 1 + pick(seed, 11, 3)) % 4;
    return wave == 0 ? goals[first] : wave == 1 ? goals[second] : GOAL_NONE;
}

void map_name(int seed, char *out, int size)
{
    static const char *const kinds[] = {
        "Penészes", "Elzálogolt", "Kifüstölt", "Tejfölös", "Csikorgó", "Hetedik", "Letagadott", "Nyirkos",
        "Lejárt", "Félretett", "Horkoló", "Átkozott", "Bekötetlen", "Visszajáró", "Zsíros", "Néma",
    };
    static const char *const places[] = {
        "spájz", "pince", "kripta", "széf", "verem", "padlás", "raktár", "kamra", "akna", "páholy", "zug", "börtön",
    };
    snprintf(out, size, "%s %s", kinds[pick(seed, 12, 16)], places[pick(seed, 13, 12)]);
}

// --- A saját lapjaim ----------------------------------------------------------

static bool good(int level) { return level >= MAP_FIRST && level <= MAP_LAST; }

void maps_clean(Maps *m)
{
    int n = 0;
    for (int i = 0; i < MAP_MAX; i++)
        if (good(m->list[i].level))
            m->list[n++] = m->list[i];
    while (n < MAP_MAX)
        m->list[n++] = (TreasureMap){ 0 };
    memset(m->spare, 0, sizeof(m->spare));
}

int maps_count(void)
{
    int n = 0;
    while (n < MAP_MAX && maps_mine.list[n].level)
        n++;
    return n;
}

bool maps_add(int level, uint32_t random, bool (*open)(int hall))
{
    int n = maps_count(), at = n, seed = random & 255;
    if (!good(level))
        return false;
    for (int k = 0; open && k < 256 && !open(map_hall(seed)); k++)
        seed = (seed + 1) & 255;
    if (open && !open(map_hall(seed)))
        return false;
    if (n == MAP_MAX)
    {
        // Tele van: a leggyengébb helyére kerül, ha annál jobb.
        at = 0;
        for (int i = 1; i < MAP_MAX; i++)
            if (maps_mine.list[i].level < maps_mine.list[at].level)
                at = i;
        if (maps_mine.list[at].level >= level)
            return false;
    }
    maps_mine.list[at] = (TreasureMap){ level, seed };
    return true;
}

void maps_see(const GradeView *g)
{
    if (map_live(g))
        running = (TreasureMap){ map_level(g), g->rules[1] };
}

void maps_done(void)
{
    for (int i = 0; i < MAP_MAX && running.level; i++)
        if (maps_mine.list[i].level == running.level && maps_mine.list[i].seed == running.seed)
        {
            maps_mine.list[i].level = 0;
            break;
        }
    running = (TreasureMap){ 0 };
    maps_clean(&maps_mine);
}

bool map_live(const GradeView *g) { return g->grade & MAP_LIVE; }
int map_level(const GradeView *g) { return g->grade & (MAP_LIVE - 1); }
