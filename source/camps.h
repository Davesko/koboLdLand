// Az ellenfelek állandó táborai a nyílt világban. Minden tábornak fix helye van:
// a lakói ott járőröznek, a betolakodót egy darabig üldözik, aztán hazamennek.
//
// A csomagban egyszerre GROUP_COUNT tábor fér el, ezért a gazda a játékosokhoz
// legközelebbieket tartja ébren. A többi helye és legyőzött lakói megmaradnak.
// Csak a gazda számolja.

#ifndef CAMPS_H
#define CAMPS_H

#include <stdbool.h>
#include <stdint.h>

#define GROUP_COUNT  4  // Egyszerre ébren lévő táborok
#define GROUP_SIZE   3
#define CAMP_MAX     1000
#define CAMP_RESPAWN 150 // Másodperc

typedef struct
{
    int16_t x, z; // A közepe, mezőben
    uint8_t area; // habitat()
} Camp;

typedef enum
{
    MOB_PATROL,
    MOB_HUNT,
    MOB_RETURN, // Hazafelé gyógyul, és nem támad
} MobState;

// Egy ellenfél döntései, nem megy át a hálózaton.
typedef struct
{
    uint8_t state;
    bool leashed;          // A kazamaták őrei nem mennek haza
    uint8_t blocked;       // Ennyi próbálkozás óta áll az útjában valami
    uint16_t wait;
    int16_t home_x, home_y, goal_x, goal_y; // 16 egység egy mező
    // A saját fogásai, lásd tricks.c.
    bool tricked;          // Amit egy életben egyszer tehet, azt már megtette
    int16_t face;          // Erre nézett, amikor ütni kezdett
    uint16_t rest;
    uint8_t purse, robbed; // Ellopott garas, és hogy kitől
} MobBrain;

typedef struct
{
    int16_t active[GROUP_COUNT]; // Tábor sorszáma, -1: szabad
    uint8_t dead[CAMP_MAX];      // Legyőzött lakók bitjei
    uint8_t timer[CAMP_MAX];     // Másodperc a visszatérésükig
    uint8_t clock;
} CampState;

struct NetParty;

int camp_count(void);
const Camp *camp_at(int index);

void camps_reset(struct NetParty *party);
// Kiválasztja az ébren lévőket. dungeon: az első csoport a kazamatáé.
void camps_tick(struct NetParty *party, bool dungeon);
void camps_yield(struct NetParty *party); // Az utolsó csoport helyét átadja egy eseménynek
void camps_killed(struct NetParty *party, int mob);
void camps_alert(struct NetParty *party, int mob, int player); // Megütötték
void mob_tick(struct NetParty *party, int mob);
bool party_in_fight(const struct NetParty *party, int player);

#endif
