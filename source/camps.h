// Az ellenfelek állandó táborai a nyílt világban. Minden tábornak fix helye van:
// a lakói ott járőröznek, a betolakodót egy darabig üldözik, aztán hazamennek.
//
// Egy tábor egy magányos farkas is lehet, vagy egy egész libacsapat. A csomagban
// egyszerre CAMP_SLOTS ellenfél fér el, ezért a gazda a játékosokhoz legközelebbi
// táborokat tartja ébren. A helyüket a tools/bake.c számolta ki.
// A többi helye és legyőzött lakói megmaradnak.
// Csak a gazda számolja.

#ifndef CAMPS_H
#define CAMPS_H

#include <stdbool.h>
#include <stdint.h>

#define CAMP_SLOTS   12 // Ennyi ellenfél fér el egyszerre a nyílt világban
#define BOSS       CAMP_SLOTS // A Bányarém helye a mobs tömbben
#define MOB_COUNT  (BOSS + 1)
#define WAVE_COUNT   3  // A boss és a segítői: ezt a három helyet senki nem kérheti kölcsön
#define DELVE_SLOTS  9  // Ennyi hely a dungeoné, amíg valaki bent van
#define CAMP_MAX     14000
#define CAMP_CALLED  7  // A member helyén: vonyításra jött, nem lakik ott
#define CAMP_LENT    (-2) // Egy esemény szörnyéé: lásd events.h
#define CAMP_HALL    (-3) // A dungeoné: lásd delve.h
#define CAMP_RESPAWN 150 // Másodperc
// Többen gyorsabban ürítik ki a környéket, ezért hamarabb is népesül be: 150, 100, 75, 60.
static inline int camps_respawn(int players) { return CAMP_RESPAWN * 2 / ((players > 0 ? players : 1) + 1); }
#define RARE_REST    900 // Egy ritka szörny ennyi ideig biztosan nem jön vissza
#define RARE_CHANCE  24  // Ennyi ébredő táborból egy helyén ő van

typedef struct
{
    uint16_t x, z; // A közepe, mezőben
    uint8_t area; // habitat()
    uint8_t kind, level;    // Ki lakja, és milyen erős: lásd packs.h
    uint8_t count : 7, chief : 1; // chief: egy mobtanya vezéréé, az első lakója elit
} Camp;

typedef enum
{
    MOB_PATROL,
    MOB_HUNT,
    MOB_RETURN, // Feladta: hazamegy, és egy idő után gyógyul. Ha megütik vagy utolérik, visszafordul
} MobState;

// Egy ellenfél döntései, nem megy át a hálózaton.
typedef struct
{
    uint8_t state;
    bool leashed;          // A kazamaták őrei nem mennek haza
    uint8_t blocked;       // Ennyi próbálkozás óta áll az útjában valami
    uint16_t wait;
    uint16_t calm;         // Ennyi képkockája nem volt ütésváltás vele, vagy ennyi ideje megy haza
    bool balked;           // Nem érte el a célját: azonnal gyógyul, különben a túlpartról le lehetne lőni
    uint16_t home_x, home_y, goal_x, goal_y; // 16 egység egy mező
    // A saját fogásai, lásd feats.c.
    bool tricked;          // Amit egy életben egyszer tehet, azt már megtette
    int16_t face;          // Erre nézett, amikor ütni kezdett
    uint16_t rest;
    uint8_t purse, robbed; // Ellopott garas, és hogy kitől
    // Kerülőút, ha egy fának vagy sziklának feszül.
    uint8_t paces, detour, tries;
    uint16_t past_x, past_y;
} MobBrain;

typedef struct
{
    int16_t camp[CAMP_SLOTS];    // Melyik tábor lakója áll itt, -1: szabad, vagy CAMP_LENT
    uint8_t member[CAMP_SLOTS];  // Hányadik lakója
    uint8_t rest[CAMP_SLOTS];    // Halála után amíg a gépek kirajzolják
    uint8_t dead[CAMP_MAX];      // Legyőzött lakók bitjei
    uint8_t timer[CAMP_MAX];     // Másodperc a visszatérésükig
    uint16_t rare_rest[32];      // Vidékenként, másodperc
    uint8_t clock;
} CampState;

// Amit a többi gépnek tudnia kell a táborokról, lásd herds.c.
typedef struct
{
    uint16_t camp[CAMP_SLOTS];      // Melyik tábor lakója a mob, 1-től, 0: egyiké sem
    uint8_t member[CAMP_SLOTS / 2]; // Hányadik lakója, négy-négy biten
    uint8_t mask, spare;            // A fallen tábor legyőzött lakói
    uint16_t fallen;                // Sorban egy a megritkult közeli táborokból, 1-től
} CampView;

struct NetParty;

int camp_count(void);
const Camp *camp_at(int index);
// Hol a helye a k. lakónak (1/16 mező), és elit-e.
void camp_member(int camp, int k, int *x, int *y, bool *elite);
int camp_slot(const struct NetParty *party, int camp, int member); // Hol áll a lakója, -1: nincs ébren

void camps_reset(struct NetParty *party);
// Kiválasztja az ébren lévőket. dungeon: az első WAVE_COUNT hely a kazamatáé.
void camps_tick(struct NetParty *party, bool dungeon);
bool camps_free(const struct NetParty *party, int mob); // Üres hely a mobs tömbben
// Ennyi üres hely first-től, ha kell, a legtávolabbi, senkitől sem látott tábor elaltatásával.
bool camps_room(struct NetParty *party, int first, int need, uint8_t slots[]);
// n egymás utáni hely egy eseménynek: üres, vagy senki sem látja a lakóját. Az
// elsőt adja, 0, ha most nincs. A camps_return adja vissza őket.
int camps_lend(struct NetParty *party, int n);
// Ugyanez, de ha nincs messze üres hely, a legtávolabbi nyugodt falkáét is elveszi:
// a küldetés ellenfelei nem maradhatnak el. Az alvó alakjuk ott marad, lásd herds.h.
int camps_take(struct NetParty *party, int n);
void camps_return(struct NetParty *party, int first, int n);
void camps_killed(struct NetParty *party, int mob);
void camps_alert(struct NetParty *party, int mob, int player); // Megütötték
void mob_tick(struct NetParty *party, int mob);
bool party_in_fight(const struct NetParty *party, int player);

#endif
