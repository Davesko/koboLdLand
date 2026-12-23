// Három nyerőgép. Egy pörgetés egyetlen magból játszódik le lépésenként: a gazda
// előre végigszámolja és kifizeti, a játékos és a nézői ugyanabból a magból
// ugyanazt látják. A nyeremény mindig a tét századrésze.
//
// Kobolimposz: 5x5, három egyforma egy sorban vagy oszlopban. A nyerők eltűnnek, a
//   többi leesik, új nem jön. A három őskobold kisegít, az üres tábla bónuszt ad.
// Csatornabanda: egy kobold járgánnyal gyűjti a színével egyező szomszédokat, amíg
//   van benzine. Alkatrészek növelik a táblát, a szorzót, a kövek értékét.
// Csikkonomikon: 5x5, négy egyforma összeérő. A nyerők töltik a könyvet, a könyv
//   jokert ad, pusztít, átváltoztat, a végén bónuszt nyit.

#ifndef SLOTS_H
#define SLOTS_H

#include <stdbool.h>
#include <stdint.h>

#include "rng.h"

enum { SLOT_OLYMPUS, SLOT_RATS, SLOT_TOME, SLOTS };
#define SLOT_SIDE  7 // A cellák sora mindig hét széles, a tábla lehet kisebb. A 0. sor van alul
#define SLOT_CELLS (SLOT_SIDE * SLOT_SIDE)
#define SLOT_PRICE 100 // A bónusz ára a tét ennyiszerese

// Jelek. 0: üres
enum
{
    SYM_WILD = 1,
    SYM_GOD = 2,   // Kobolimposz: + GOD_, három
    SYM_LOW = 5,   // Kobolimposz: öt apró
    SYM_GEM = 1,   // Csatornabanda: öt szín
    SYM_CAR = 6,
    SYM_PART = 7,  // + PART_
    SYM_HIGH = 2,  // Csikkonomikon: négy drága, utána négy olcsó
};
#define SLOT_FUEL 6   // Csatornabanda: ennyi benzin fér bele
#define BOOK_FULL 60 // Csikkonomikon: ennyi töltés nyitja a bónuszt
enum { GOD_STORM, GOD_BEER, GOD_BUTT, GODS };
enum { PART_BLOB, PART_SILO, PART_CAR, PART_COIN, PART_MULT, PART_BOOST, PART_BONUS, PARTS };

// Mi történt az utolsó lépésben.
enum { EV_NONE, EV_DROP, EV_WIN, EV_FALL, EV_POWER, EV_MOVE, EV_CLEAR, EV_DONE };
enum { TOME_WILDS, TOME_HARVEST, TOME_CHANGE }; // Csikkonomikon: power

typedef struct
{
    Rng rng;
    uint8_t machine, mode, stage, event;
    uint8_t size;             // A tábla oldala
    uint8_t spins;            // Ennyi pörgetés van még hátra, a mostani nélkül
    uint8_t cell[SLOT_CELLS];
    uint8_t from[SLOT_CELLS]; // Ennyi sort esett az utolsó lépésben
    uint8_t mark[SLOT_CELLS]; // Amit a lépés érintett
    uint8_t extra[SLOT_CELLS]; // Csikkonomikon: a joker szorzója
    uint8_t mult, meter;      // Szorzó; mérő: harag, benzin, könyv
    uint8_t power;            // EV_POWER: GOD_, PART_ vagy TOME_
    uint8_t helped, wrath, used, boost, steps;
    uint8_t level[5];         // Csatornabanda: a színek szintje
    uint8_t color, car;       // A járgány színe és cellája
    uint8_t big, big_left;    // Csikkonomikon: a 2x2-es joker bal alsó cellája, hány lépést marad
    uint8_t bonus;            // Bónuszt nyert: a mode, amivel indul (Kobolimposznál a játékos választ)
    uint8_t keys;             // Csatornabanda: begyűjtött bónuszkulcsok
    uint16_t rest;            // A kifizetés ezredrészei
    uint32_t gain, win;       // Az utolsó lépés és az egész nyereménye
} SlotGame;

const char *slot_name(int machine);
// mode 0: alapjáték. Kobolimposz: 1 + GOD_. Csatornabanda: 1, vagy 2 a szuper. Csikkonomikon: pörgetések száma.
void slot_begin(SlotGame *g, int machine, int mode, uint32_t seed);
bool slot_step(SlotGame *g); // Hamis, ha vége
uint32_t slot_run(int machine, int mode, uint32_t seed, int *bonus); // Az egész egyszerre
int slot_buy_mode(int machine); // Ezzel indul a megvett bónusz, 0: választani kell
uint32_t slot_max(int machine); // A legnagyobb nyeremény, században

#endif
