// Lelőhelyek és műhelyek a világban. A helyüket minden gép ugyanúgy számolja ki
// a világból, ezért csak az utazik a hálózaton, hogy melyik üres éppen.

#ifndef NODES_H
#define NODES_H

#include "craft.h"

#define NODE_MAX    480
#define NODE_CHESTS 12 // Elásott helyek régi jegyzettel. Utánuk jönnek a romok ládái.

typedef struct
{
    int16_t x, z;  // Mező
    uint8_t group; // GROUP_, rejtett helynél GROUP_NONE, ládánál GROUP_CHEST
    uint8_t tier;  // 0-3
} Node;

typedef struct
{
    int16_t x, z;
    uint8_t prof; // PROF_NONE: vándorműhely, bármelyik mesterségnek jó
} Station;

#define GROUP_CHEST 15

extern const Station stations[];
extern const int station_count;

int node_count(void);
const Node *node_at(int index);
int node_near(int x, int y);           // 1/16 mező. A legközelebbi, vagy -1.
int station_near(int x, int y, int prof); // A mesterséghez jó műhely, vagy -1
void station_push(int32_t *x, int32_t *z); // Fixpontos: nem lehet átsétálni rajta
bool fire_near(int x, int y);          // Tábortűz vagy szakácsműhely

#endif
