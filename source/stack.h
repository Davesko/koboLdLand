// Egymásra rakott varázslatok: ha két játékos területre ható képessége rövid
// időn belül ugyanott csap le, a körük összeolvad, és egy harmadik, nagyobb
// robbanás lesz belőle, mindkettő hatásával. Három vagy négy még nagyobbat szól.
// Csak a gazda számolja, a játékosok az EVENT_FUSE eseményt látják.

#ifndef STACK_H
#define STACK_H

#include <stdbool.h>
#include <stdint.h>

#include "content.h"
#include "net.h"

#define STACK_WAIT  100 // Képkocka: ennyi ideig várja a kör a párját
#define STACK_POWER 110 // A támadás százaléka, minden további varázslattal ennyivel több
#define STACK_MAX_R 96

typedef struct
{
    uint16_t x, y;
    uint8_t radius, left; // left 0: szabad
    uint8_t who;          // A játékosok bitjei
    uint8_t effects;      // A hatások bitjei (StatusId)
} Stack;

typedef struct
{
    Stack list[NET_MAX_PLAYERS];
} StackBrain;

struct NetParty;

void stack_tick(struct NetParty *p);
// Az i. játékos s képessége itt csapott le. Igaz, ha összeolvadt egy társéval.
bool stack_land(struct NetParty *p, int i, const SkillDef *s, int x, int y);

#endif
