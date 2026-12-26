// A nagy dungeonök menete: őrcsapatok, bossok, kapuk, csapdák, ládák és az állás, ami
// addig él, amíg valaki új menetet nem kér. Az alaprajz a delve_plan.h-ban van.
// Csak a gazda számol, a DelveView a csomag része.

#ifndef DELVE_H
#define DELVE_H

#include <stdbool.h>
#include <stdint.h>

#include "camps.h"
#include "delve_plan.h"
#include "net.h"
#include "regions.h"

// A state bitjei dungeononként: hány kisboss halott, kész-e, elkezdték-e, csapatos-e.
enum { DELVE_BOSSES = 3, DELVE_WON = 4, DELVE_BEGUN = 8, DELVE_GROUP = 16 };
enum { DELVE_NEW, DELVE_CHEST, DELVE_BREAK }; // A DELVE művelet arg mezője. Az arg2 a dungeon, illetve a terem

typedef struct
{
    uint8_t hall;  // Az élő dungeon + 1
    uint8_t room;  // A feladat vagy a harc terme + 1, ennek a közepéhez mér a HallView
    uint8_t boss;  // Annak a bossnak a terme + 1, akivel épp harcolnak
    uint8_t check; // Itt ébred, aki elesett
    uint16_t seen, open, done, looted; // Termek bitjei
    uint8_t phase, spare;              // A főboss szakasza, 0-2
    uint8_t state[HALL_COUNT];
} DelveView;

typedef struct
{
    uint16_t dead[DELVE_ROOMS]; // Csapatonként négy bit
    uint16_t seen, broken, done, looted;
    uint8_t mode, grade, seed, check; // mode 0: nincs elkezdve
} DelveRun;

typedef struct
{
    DelveRun runs[HALL_COUNT];
    int16_t tag[CAMP_SLOTS];  // Kié a hely: lásd delve.c
    uint8_t leg[CAMP_SLOTS];  // Járőr: hányadik útszakasz
    uint8_t aid[CAMP_SLOTS];  // Gyógyító: ennyi idő múlva segít
    uint8_t hurt[NET_MAX_PLAYERS]; // Csapda után ennyi ideig nem sebződik újra
    uint8_t clock, guide;
    uint16_t rain;
} DelveHost;

struct NetParty;
struct HostPacket;

void delve_enter(struct NetParty *p, int guide, int mode); // Ez a dungeon lett az élő
void delve_leave(struct NetParty *p);
void delve_tick(struct NetParty *p, int guide);
void delve_settle(struct NetParty *p);            // A halálok után
void delve_killed(struct NetParty *p, int slot);
void delve_act(struct NetParty *p, int i, int op, int what);
bool delve_mob(const struct NetParty *p, int slot);  // A dungeoné
bool delve_boss(const struct NetParty *p, int slot); // Boss a saját termében
bool delve_mates(const struct NetParty *p, int slot, int other); // Együtt mozdulnak
bool delve_faces(const struct NetParty *p, int slot, int player); // A boss termében van a játékos
bool delve_with(const struct NetParty *p, int player); // A folyó harc vagy feladat termében van
bool delve_walk(struct NetParty *p, int slot);       // Járőr: igaz, ha a célját ez adja
int delve_goal(const struct HostPacket *view, int hall, int room); // A feladat termében mi a dolog. GOAL_
void delve_focus(const struct HostPacket *view, int *x, int *z); // A folyó harc termének közepe, 1/16 mező

int hall_crew(int hall, int role); // MOB_, role: szívós, közelharcos, lövész, gyógyító
int mini_count(int hall);
int mini_boss(int hall, int n);    // MOB_
int mini_hall(int kind);           // 0-tól, vagy -1: nem kisboss
bool mini_kind(int kind);
int mini_blow(int kind);           // BLOW_, az egyetlen trükkje
bool lord_kind(int kind);          // Főboss vagy kisboss

#endif
