// A dungeonök alaprajzai: termek, folyosók, kapuk, csapdák, ládák. A gazda szabályai a
// delve.c-ben vannak, a rajz a delve_draw.c-ben. Itt minden mező, ha más nincs odaírva.

#ifndef DELVE_PLAN_H
#define DELVE_PLAN_H

#include <stdbool.h>
#include <stdint.h>

#include "land.h"

#define DELVE_SIZE  96  // Egy dungeon ekkora négyzetben fér el
#define DELVE_ROOMS 12

typedef enum { DELVE_ENTRY, DELVE_PACK, DELVE_GOAL, DELVE_TRAP, DELVE_MINI, DELVE_MAIN, DELVE_SECRET } DelveKind;
typedef enum { TRAP_NONE, TRAP_SPIKES, TRAP_JETS, TRAP_CRUMBLE, TRAP_BARREL } TrapKind;
enum { DELVE_ALL = 250, DELVE_CRACK = 255 }; // A key helyén: minden kisboss halála, illetve repedt fal

typedef struct
{
    uint8_t x, z, w, h;
    uint8_t from;   // Ebből a teremből vezet ide a folyosó
    uint8_t bend;   // 1: előbb vízszintesen, aztán függőlegesen
    uint8_t kind;   // DELVE_
    uint8_t key;    // Ez a terem nyitja a kapuját, 0: nyitva van
    uint8_t extra;  // Csapat és kincs bitek, vagy TRAP_
} DelveRoom;
enum { PACKS = 3, PATROL = 4, LOCKED = 8 }; // Az extra bitjei: hány csapat áll bent, járőr a folyosón, zárt láda

int delve_hall(int x, int z);                      // Melyik dungeon mezője, 0-tól, vagy -1
int delve_room_count(int hall);
const DelveRoom *delve_room(int hall, int room);   // NULL: nincs ilyen
int delve_trap(const DelveRoom *room);             // TRAP_
int delve_packs(const DelveRoom *room);            // A járőrrel együtt
bool delve_has_chest(const DelveRoom *room);
int delve_minis(int hall);
int delve_mini(int hall, int room);                // Hányadik kisboss terme, vagy -1
LandCell delve_cell(int x, int z);
int delve_room_at(int x, int z);                   // Terem sorszáma, folyosón és sziklában -1
bool delve_seen(int x, int z, unsigned seen);      // Kirajzolódik-e a térképen. seen: a bejárt termek bitjei
void delve_center(int hall, int room, int *x, int *z);
void delve_bend(int hall, int room, int *x, int *z); // A folyosója kanyara
void delve_gate(int hall, int room, int *x, int *z, bool *across); // A kapuja közepe. across: a folyosó függőleges
void delve_chest(int hall, int room, int *x, int *z);

// A kapuk pillanatnyi állása: a gazda és minden kliens a saját gépén ide írja be.
void delve_open(int hall, unsigned open);
// Amit a játékos már tud róla: a térképhez és az útmutatáshoz. Bejárt és kész termek bitjei.
void delve_know(unsigned seen, unsigned done);
bool delve_dark(int x, int z);                     // A térképen még sötét mező
int delve_next(int hall);                          // A következő elintéznivaló terme, vagy -1
bool delve_fairy(int hall, int *x, int *z);        // Hol vár a kivezető tündér. Igaz, ha a főboss már halott
bool delve_shut(int x, int z);                     // Zárt kapu mezője
bool delve_clear(int x, int z, int to_x, int to_z); // Egyenes vonalban nincs köztük fal. 1/16 mező

// Üt-e a csapda ezen a helyen (1/16 mező). A clock a gazda sorszáma, 256 a kör.
bool trap_hits(int hall, int room, int clock, int x, int z);
int trap_stage(int hall, int room, int clock, int cell_x, int cell_z); // 0: nyugalom, 1: jelez, 2: üt
int trap_barrel(int hall, int room, int clock); // A hordó helye a terem hossza mentén, 1/16 mező
int trap_pain(int trap); // Az élet százaléka
#define BARREL_R 20

#endif
