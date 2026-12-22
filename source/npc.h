// A város lakói és a megnézhető furcsaságok: párbeszéd, küldetés, bolt.

#ifndef NPC_H
#define NPC_H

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
} NpcLook;

typedef enum { TRADE_NONE, TRADE_DRINK, TRADE_SMITH } NpcTrade;

typedef struct
{
    const char *name;
    int16_t x, z;       // Mező
    uint8_t shape;      // NpcLook
    uint8_t breed, hair, skin, coat, body, head; // body, head: ITEM_ vagy 0
    int8_t line;        // LINE_ vagy -1
    uint8_t trade;
    int8_t secret;      // Easter egg sorszáma vagy -1
    const char *talk[3][2]; // Három köszöntés, két-két sor
} Npc;

extern const Npc npcs[];
extern const int npc_count;

const Npc *npc_near(int x, int z);     // Akivel innen beszélni lehet
const Npc *npc_giver(int line);        // A szál küldetésadója
// Hova vezet a szál következő lépése. Hamis, ha a jutalom vár vagy vége.
bool npc_goal(const Journal *journal, int line, int *x, int *z);
int npc_secrets(void);                 // Megtalált titkok
int npc_secret_count(void);

void npc_open(const Npc *npc);
bool npc_talking(void);
bool npc_close(void);
// Az elvégzendő művelet (CLAIM + szál, ACCEPT + szál, BUY_DRINK, UPGRADE) vagy -1.
int npc_touch(int x, int y);
int npc_confirm(void);                 // Az A gomb: a nagy gomb
void npc_panel(int local);
void npc_draw(int32_t x, int32_t z, int frame);

#endif
