// A dungeonök csarnokai: feladatok a hullámok közben és a főellenségek csapásai.
// Csak a gazda számol. A HallView a csomag része, ebből rajzol mindenki.

#ifndef HALL_H
#define HALL_H

#include <stdbool.h>
#include <stdint.h>

#include "net.h"

typedef enum
{
    GOAL_NONE,
    GOAL_RUNES,  // Négy rúna a kiírt sorrendben, rossz lépésnél elölről
    GOAL_HOLD,   // Valaki álljon a középső körben
    GOAL_GATHER, // Hat elszórt tárgy
    GOAL_PLATES, // Két kő: társsal egyszerre, egyedül felváltva
} GoalId;

typedef enum
{
    BLOW_NONE,
    BLOW_NEAR,  // Távolodj
    BLOW_DONUT, // Bújj hozzá
    BLOW_CROSS, // Le a két középső sávról
    BLOW_HALF,  // Át a másik térfélre
    BLOW_MARKS, // Mindenki alatt egy kör
    BLOW_SOAK,  // Álljatok bele, különben mindenkit elüt
    BLOW_BELT,  // Csak a köztes gyűrű veszélyes
} BlowId;

// Távolságok: 16 egység egy mező.
#define HALL_POINTS   6
#define GOAL_R        14
#define HOLD_R        40
#define BLOW_NEAR_R   56
#define BLOW_DONUT_R  40
#define BLOW_CROSS_R  22 // A sáv fél szélessége
#define BLOW_MARK_R   30
#define BLOW_SOAK_R   40

typedef struct
{
    uint8_t goal, done, need;
    uint8_t order;  // Rúnák sorrendje, két bit egy lépés
    uint8_t taken;  // Kész pontok bitjei
    uint8_t blow, span; // A készülő csapás és a teljes ideje
    uint8_t shield; // 1: amíg a segítői élnek, a főellenség nem sebezhető
    int8_t spots[NET_MAX_PLAYERS][2]; // A csapás helyei a csarnok közepétől, 2 egységenként
} HallView;

struct NetParty;

int hall_boss(int index);
int hall_index(int kind);
int hall_level(int index); // Ennyi szintes a főellensége a történetben
int hall_guard(int hall, int i);                  // MOB_, i: 0-2
int hall_goal(int hall, int wave);            // hall: 0-tól
void hall_point(int goal, int i, int *x, int *z); // Eltérés a középtől
struct HostPacket;
const char *hall_elsewhere(const struct HostPacket *view, int x, int z); // Ebben a csarnokban állok, de a csata egy másikban folyik. NULL: nem
int hall_present(const struct NetParty *party);   // Hányan vannak a csarnokban
void hall_begin(struct NetParty *party);      // Új hullám feladata
bool hall_tick(struct NetParty *party);       // Igaz, ha a feladat kész
int hall_windup(struct NetParty *party);      // Kiválasztja a csapást, az idejét adja
void hall_strike(struct NetParty *party);     // Lecsap
bool blow_hits(const HallView *hall, int kind_x, int kind_z, int dx, int dz);
const char *hall_goal_text(const HallView *hall);
const char *hall_blow_text(int blow);

#endif
