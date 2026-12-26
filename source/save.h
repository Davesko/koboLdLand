// Mentés az SD-kártyára: hat kobold és a közös láda. Mindegyiknek két példánya
// van, felváltva íródnak, így egy félbeszakadt mentés után az előző megmarad.
// Csak stdio-t használ, ezért a saját gépen is tesztelhető.
//
// Ha a SaveHero változik: új mező csak a végére kerüljön, a régi mentésben 0
// lesz. Ha egy régi mező mérete vagy helye változna (például új anyag a
// materials.def-ben), növeld a SAVE_VERSION értékét, és írd meg az átalakítást.

#ifndef SAVE_H
#define SAVE_H

#include "bestiary.h"
#include "ink.h"
#include "journal.h"
#include "maps.h"
#include "orders.h"
#include "carry.h"
#include "casino.h"
#include "craft.h"
#include "drop_table.h"
#include "daily.h"
#include "duties.h"
#include "errands.h"
#include "look.h"
#include "mafia_ties.h"
#include "paint.h"
#include "prefs.h"
#include "renown.h"
#include "rover_ties.h"
#include "tame.h"
#include "trades.h"

// 2: vadhús az anyagok végén, a Craft 104 helyett 112 bájt
// 3: hat fejezet, a Carry 40 helyett 48 bájt. A főszál elölről indul, a szint és a holmi marad
// 4: vidéki küldetések, a napló a végén, a Carry 48 helyett 40 bájt. A szint és a holmi marad
#define SAVE_VERSION 4
#define SAVE_SLOTS   6
#define CHEST_SIZE   40
#define NAME_MAX_LEN 8
#define SAVE_BAG     40

typedef struct
{
    char name[NAME_MAX_LEN]; // Lásd names.h
    uint8_t old_look, bag_size, secrets, tracked; // old_look: a festés előtti változatokból
    int16_t x, z;            // Mező, 0: a kezdőhely
    uint64_t spare3;
    uint32_t saves;          // Hányszor mentettük, a véletlen magja is
    Carry carry;
    Craft craft;
    Item equipment[SLOT_COUNT];
    Item bag[SAVE_BAG];
    uint8_t mounts, pets;    // Hátasok és kísérők, bitenként egy azonosító
    uint8_t mount, pet;      // A kiválasztott, 0: nincs
    uint8_t style, world;    // LOOK_: a külsője eredete; melyik világ mezői a helyek, 0: a régi kicsi, 1: a három kontinens
    uint8_t spare;
    uint8_t map_hidden; // A térkép szűrőjében kikapcsolt jelek bitjei, SEE_. 0: minden látszik
    KoboldLook look;
    PaintBox paint;          // Tégelyek és a festett holmik rajza
    uint8_t junk[JUNK_END];  // A limlomzseb
    Duty duty;               // A mester küldetéssora
    Orders orders;           // A városi megrendelések. Régen a kasztküldetésé volt
    Flock flock;             // Szelíd társak
    Den den;                 // Az odúm
    Bestiary book;           // Szörnykönyv
    Maps maps;               // Kincses térképek
    Ink ink;                 // Rajzok a térképen
    uint32_t found[2];       // Felfedezett települések (rests.h), a másik tartalék
    uint16_t book_more[BOOK_MORE]; // Szörnykönyv a 96. fajtól
    MafiaTies ties;          // Hogy állok a családokkal
    Errand errand;           // A fogadóban vállalt megbízás
    Daily daily;             // Mely dungeonökben nyertem ma
    uint32_t lore;           // Kipróbált reakciók, lásd lore.h
    uint64_t fates;          // Döntések, lásd fates.h
    uint64_t spare4;
    uint32_t chips;          // Kaszinózseton
    uint16_t gift_day;       // Melyik napon kapott ingyenzsetont
    uint8_t vow, vow_level;  // VOW_ és az utolsó eskü szintje, lásd vows.h
    Prefs prefs;             // Beállítások és a gombok helye
    Journal journal;         // Küldetésnapló
    Renown renown;           // Hírnév, napi küldetések, cím
    Trades trades;           // Bossrajzok, adalékok, mellék mesterség
    RoverTies rovers;        // Mire emlékeznek a kalandorok
} SaveHero;

_Static_assert(JUNK_END == 32 && sizeof(Duty) == 4 && sizeof(Orders) == 4, "A zseb mérete a mentés része");
_Static_assert(sizeof(Craft) == 112, "A Craft mérete a mentés része");
_Static_assert(sizeof(SaveHero) == 1144 + 24 + sizeof(PaintBox) + 40 + sizeof(Flock) + sizeof(Den) + sizeof(Bestiary) + sizeof(Maps) + sizeof(Ink) + 8 + 2 * BOOK_MORE + sizeof(MafiaTies) + sizeof(Errand) + 24 + 8 + 32 + sizeof(Journal) + sizeof(Renown) + sizeof(Trades) + sizeof(RoverTies), "A SaveHero mérete a mentés része");

// Régi mentés betöltésekor OLD: a régi külseje alapján kapott újat, és egyszer
// ingyen átszabhatja a tábortűznél.
enum { LOOK_UNSET, LOOK_OLD, LOOK_CHOSEN };

typedef enum
{
    SAVE_EMPTY,
    SAVE_OK,
    SAVE_BROKEN, // Mindkét példány sérült
    SAVE_NEWER,  // Újabb játékváltozat mentése, nem nyúlunk hozzá
} SaveState;

// Beolvas mindent a mappából. NULL vagy hibás mappa: csak a memóriában tart.
bool save_open(const char *folder);
bool save_ready(void); // Van hova menteni

SaveState save_state(int slot);
const SaveHero *save_hero(int slot); // Sérültnél csak a neve használható
int save_count(void);                // Foglalt helyek
int save_free(void);                 // Üres hely, vagy -1
// Hamis, ha nem sikerült kiírni. A memóriában akkor is az új állapot van.
bool save_write(int slot, const SaveHero *hero);
bool save_delete(int slot);

Item *save_chest(void); // CHEST_SIZE hely
#define CHEST_ART ITEM_ART_MAX
uint8_t *save_chest_art(int index); // A ládában lévő festett tárgyak rajza, PAINT_BYTES
bool save_chest_ok(void); // Hamis: sérült vagy újabb, nem szabad használni
bool save_chest_write(void);

// Új, 1. szintű kobold: egy fegyver, egy felső, egy nadrág.
void save_new(SaveHero *hero, const char name[NAME_MAX_LEN], int class_id, int weapon, const KoboldLook *look);

#endif
