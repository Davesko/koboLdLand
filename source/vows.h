// Fogadalmak: a fogadós előtt a játékos önként megnehezíti a dolgát, és amíg tartja,
// minden ölés többet ér. Egyszerre egy él. A sajátját mindenki maga viszi (PlayerPacket.vow),
// a gazda tartatja be: a tiltott dolog egyszerűen nem történik meg.

#ifndef VOWS_H
#define VOWS_H

#include <stdbool.h>
#include <stdint.h>

#include "stats.h"

typedef enum
{
    VOW_NONE,
    VOW_DRY,   // Nem fog rajta ital és gyógyító holmi
    VOW_PAPER, // Kevesebb az élete
    VOW_NIGHT, // Éjjel többet, nappal kevesebbet kap
    VOWS
} VowId;

#define VOW_DRY_PCT   15 // Ennyi százalékkal több XP és garas egy ölésért
#define VOW_PAPER_PCT 25
#define VOW_NIGHT_PCT 15 // A NIGHT_XP mellé
#define VOW_DAY_PCT   50 // Nappal, a szabad ég alatt ennyivel kevesebb
#define VOW_PAPER_HP  65 // Ennyi százalék élete marad

struct NetParty;

extern uint8_t vow_mine;  // A saját gépen, a mentés része
extern uint8_t vow_level; // Ezen a szinten esküdött utoljára

static inline int vow_clean(int saved) { return saved > VOW_NONE && saved < VOWS ? saved : VOW_NONE; }
const char *vow_name(int vow);
const char *vow_text(int vow); // Mit vállal és mit kap érte, egy sorban
const char *vow_oath(int vow); // Amit a fogadós mond rá

int vow_of(const struct NetParty *p, int i);
bool vow_free(int vow, int level); // Vállalható-e most: szintenként egy eskü, letenni mindig lehet
bool vow_dry(const struct NetParty *p, int i); // Nem gyógyíthatja ital
void vow_stats(int vow, Stats *stats);
int vow_pct(const struct NetParty *p, int i, int y); // Az ölésért járó jutalom eltérése. y: az áldozat helye
int vow_garas(struct NetParty *p, int i, int y, int garas); // A garas ezzel együtt. A töredék sorsolva jár

#endif
