// Jellemzők, szintek, XP és sebzés. Csak számol: nem rajzol, és nincs saját
// állapota, így a gazda konzol bármelyik játékosra és mobra használhatja.

#ifndef STATS_H
#define STATS_H

#include "content.h"
#include "rng.h"

#define LEVEL_MAX 50
#define CRIT_MAX  500 // Ezrelék

typedef struct
{
    int value[STAT_COUNT];
} Stats;

typedef struct
{
    uint8_t class_id;
    uint8_t level;
    uint32_t xp; // Az aktuális szinten eddig gyűjtött XP
} Progress;

typedef struct
{
    int damage;
    bool crit;
} Hit;

// 1. szintre megadott érték felszorzása: az 1. szinten 1x, az 50.-en 10,8x.
int scale_by_level(int value, int level);

void progress_init(Progress *progress, int class_id);
int progress_add_xp(Progress *progress, uint32_t xp); // Hány szintet lépett
int progress_skill_points(const Progress *progress);  // Összesen kapott pont
uint32_t xp_to_next(int level);                       // A maximumon 0
uint32_t xp_for_kill(const MobDef *mob, int mob_level, int player_level);

// gear: a viselt tárgyak összege (item_add_stats), vagy NULL.
void stats_for_player(const Progress *progress, const Stats *gear, Stats *out);
void stats_for_mob(const MobDef *mob, int level, Stats *out);

// skill_pct: a képesség ereje, az alaptámadás 100.
Hit roll_hit(Rng *rng, const Stats *attacker, int attacker_level,
             const Stats *target, int skill_pct);

#endif
