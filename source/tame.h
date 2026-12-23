// Szelídíthető társak. A vadonban néha egy ritka színű szörny bukkan fel. Ha
// legyengítik, elfárad: ilyenkor nem sebezhető, és aki odalép hozzá, magához
// szelídítheti. A társ veled harcol, fejlődik, a 10. és a 20. szinten megnő.
// Itt az adatok és a gazda szabályai vannak, a saját csorda a flock modulé.

#ifndef TAME_H
#define TAME_H

#include <stdbool.h>
#include <stdint.h>

#include "net.h"

#define TAME_MAX   6  // Ennyi társ fér a csordába
#define TAME_TOP   30 // A legnagyobb szintjük
#define TAME_HUES  7
#define FLOCK_PET  8
#define TAME_RANGE 40 // Ennyin belül szelídíthető, 16 egység egy mező

typedef enum { BEAST_NONE, BEAST_BITE, BEAST_FIRE, BEAST_FROST, BEAST_VENOM, BEAST_GUARD, BEAST_LIGHT } BeastSkill;

// Mentésbe is így megy.
typedef struct
{
    uint8_t species; // MOB_, 0: üres hely
    uint8_t hue;     // 1-TAME_HUES
    uint8_t level, spare;
    uint16_t xp;
} Beast;

typedef struct
{
    Beast list[TAME_MAX];
    uint8_t active; // Hely + 1, 0: egyik sincs veled
    uint8_t last;   // A legutóbb kint járt: hely + 1, vagy FLOCK_PET + bolti kísérő
    uint8_t spare[2];
} Flock;
_Static_assert(sizeof(Flock) == 40, "A Flock mérete a mentés része");

typedef struct
{
    uint8_t slot, hue;  // Melyik ellenfél a ritka: mob + 1, 0: most egyik sem
    uint8_t tired;      // Ennyi másodpercig szelídíthető még
    uint8_t caught;     // Számláló: nőtt, ha valaki szelídített
    uint8_t who, species, got, level; // Az utolsó szelídítésé, got: a színe
    uint8_t hunts[NET_MAX_PLAYERS];   // Számlálók: a társak ebből fejlődnek
} TameView;

struct NetParty;

BeastSkill beast_skill(int species); // BEAST_NONE: nem szelídíthető
const char *beast_name(int species);
const char *beast_color_name(int hue);
uint16_t beast_color(int hue);       // RGB15
const char *beast_text(int species);
int beast_stage(int level);          // 0, 1 vagy 2: mekkorára nőtt
int beast_next(int level);           // Ennyi pont kell a következő szintig
bool beast_grow(Beast *beast, int points, int limit); // Igaz, ha szintet lépett
void flock_clean(Flock *flock);      // Mentésből jött adat

void tame_wake(struct NetParty *p, int camp);  // Tábor ébredt: lehet benne ritka
void tame_guard(struct NetParty *p);           // A szörnyek léptetése előtt
void tame_killed(struct NetParty *p, int j);
void tame_catch(struct NetParty *p, int i);
void tame_tick(struct NetParty *p);

#endif
