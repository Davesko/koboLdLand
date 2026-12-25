// Hol mennyire szeretnek: a tizenhét vidék közösségeinél szerzett hírnév, a vidékek
// készültsége, a napi küldetések és a címek. A hírnév nagy része a napló leadott
// küldetéseiből és a jellemünkből (repute.h) jön ki, itt csak a többi van. Tiszta szabály, a hálózati oldala: quests.c.

#ifndef RENOWN_H
#define RENOWN_H

#include "journal.h"

#define REALMS REGIO_HALLS // Ennyi vidéknek van közössége, ők állnak a REGIO_ sor elején

// A mentés része.
typedef struct
{
    uint16_t day;
    uint8_t title, spare;  // A viselt cím: vidék + 1, vagy TITLE_WORLD. 0: nincs
    uint32_t daily, paid;  // Bitek: ma hol adtam már le napit; hol kaptam meg a teljesítés jutalmát
    uint8_t extra[20];     // Pontok a napi küldetésekért, vidékenként
} Renown;
_Static_assert(sizeof(Renown) == 32 && REALMS <= 20, "A Renown mérete a mentés része");

extern Renown renown_mine;

enum { RANK_STRANGER, RANK_KNOWN, RANK_PAL, RANK_MATE, RANK_KIN, RANKS };
#define DAILY_LEVEL 50  // Innen adnak naponta újra küldetést
#define TITLE_WORLD 18  // Minden vidék kész

int renown_land(int quest);              // Melyik vidék közösségének számít, vagy -1
int renown_home(int breed);              // Ahol a nép eleve otthon van
// Újraszámol, ha változott valami: képkockánként hívható. Igaz, ha változott.
bool renown_count(const Journal *j, int level, int breed, int day);
int renown_points(int land);
int renown_rank(int land);
int renown_next(int land);               // A következő fokozat ponthatára, a legfelsőn 0
const char *renown_rank_name(int rank);
int renown_percent(int land);            // A vidék küldetéseiből ennyi van meg
int renown_whole(void);                  // Hány vidék van készen
int renown_today(int land);              // A mai napi küldetés sorszáma, vagy 0
void renown_daily(int land, int day);    // Leadtam a mait
int renown_due(void);                    // Kész vidék, aminek a jutalma még jár, vagy -1

const char *renown_title(int title);     // A cím szövege, vagy NULL
bool renown_owned(int title);
int renown_shop(int shop);               // Melyik vidéké a bolt
#endif
