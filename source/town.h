// A város lakói és a megnézhető furcsaságok: párbeszéd, küldetés, bolt.

#ifndef TOWN_H
#define TOWN_H

#include <stdbool.h>
#include <stdint.h>

#include "journal.h"

typedef enum
{
    LOOK_NONE, // Tárgy a pályán, csak beszélni lehet hozzá
    LOOK_KOBOLD,
    LOOK_GOOSE,
    LOOK_GOAT,
    LOOK_HARMONICA,
    LOOK_CHEST,
} NpcLook;

typedef enum { TRADE_NONE, TRADE_DRINK, TRADE_SMITH, TRADE_PETS, TRADE_CHEST, TRADE_PAINT,
               TRADE_MASTER,           // + PROF_: mesterségek, lásd craft_work.h
               TRADE_ORDERS = 24,      // Megrendelések a mesterségekhez, lásd orders.h
               TRADE_BAGS, TRADE_TOOLS, // Hátizsákok, varázstárgyak: market.h
               TRADE_BOARD,            // Hirdetőtábla: a környék apró munkái, lásd jobs_ui.h
               TRADE_FAMILY = 28,      // + FAMILY_: a maffiák főnökei, lásd mafia_ui.h
               TRADE_SHOP = 32 } NpcTrade; // + SHOP_: boltok, lásd shops.h

typedef struct
{
    const char *name;
    int16_t x, z;       // Mező
    uint8_t shape;      // NpcLook
    uint8_t breed, hair, skin, coat, body, head; // body, head: ITEM_ vagy 0
    uint8_t fame;       // Ismert alak: díszesebb a ruhája
    uint8_t trade;
    int8_t secret;      // Easter egg sorszáma vagy -1
} Npc;

typedef struct
{
    const char *name;       // Kié: csak a teszt nézi
    const char *talk[3][2]; // Három köszöntés, két-két sor
} TownLines;
extern const TownLines town_lines[]; // DSi módon kívül tilos olvasni, lásd town_talk.twl.c
extern const int town_lines_count;

void town_init(void); // A world_init után: mindenki a világbeli helyére áll
extern Npc npcs[];
extern const int town_count;
const char *const (*town_talk(const Npc *npc))[2]; // Három köszöntés, két-két sor

bool town_here(const Npc *npc);         // Most ott van, nem épp minket kísér
const Npc *town_near(int x, int z);     // Akivel innen beszélni lehet
const Npc *town_find(const char *name); // NULL: nincs ilyen lakó
enum { TASK_WAITING = 1, TASK_OFFERED, TASK_READY }; // Folyamatban, felvehető, leadható
void town_tick(void); // Képkockánként egyszer: a teendők újra megnézhetők
int town_task(const Npc *npc);          // A legfontosabb, amiért hozzá érdemes menni, vagy 0
const char *town_role(const Npc *npc);
// Hova vezet a napló adott helye, vagy üres helynél a legközelebbi küldetésadó. Hamis, ha sehova.
bool town_goal(int slot, int x, int z, int *to_x, int *to_z);
int town_secrets(void);                 // Megtalált titkok
int town_secret_count(void);
uint8_t town_memory(void);              // A titkok bitjei, a mentésbe
void town_remember(uint8_t found);

void town_open(const Npc *npc);
bool town_talking(void);
bool town_close(void);
bool town_skip(void);                   // Átugorja a párbeszédet vagy ezt a küldetést. Hamis, ha nem volt mit
void town_turn(int step);               // A választható jutalmak közt lép
// Az elvégzendő művelet (BUY_DRINK, UPGRADE) vagy -1.
int town_touch(int x, int y);
int town_confirm(void);                 // Az A gomb: a nagy gomb
void town_panel(int local);
void town_push_out(int32_t *x, int32_t *z); // A lakókon nem lehet átsétálni
void town_draw_one(const Npc *npc, int32_t x, int32_t z, int32_t face_x, int32_t face_z, int frame); // Listán kívüli alak
void town_draw(int32_t x, int32_t z, int frame);

#endif
