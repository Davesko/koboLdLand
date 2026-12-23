// Pihenőhelyek: a települések és az út menti fogadók tüzei. Itt lehet megpihenni,
// ide tér magához, aki egyedül esett el, és a települések közt repülőjárat megy.
// A helyüket a tools/bake.c keresi ki.

#ifndef RESTS_H
#define RESTS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    int16_t x, z;  // Mező: itt áll a fogadós vagy a reptetőmester
    int16_t town;  // A település sorszáma, fogadónál -1
} Rest;

#define REST_REACH 3 // Mező, ennyiről lehet szólni hozzá

// A REST művelet arg értéke
enum { REST_FIRE, REST_FLY }; // REST_FLY: az arg2 a cél pihenőhely sorszáma

int rest_count(void);
const Rest *rest_at(int index);
int rest_near(int x, int z, int reach); // Mező. A legközelebbi, vagy -1.
int rest_for(int x, int z);             // Ahol az itt elesett magához tér, vagy -1
bool rest_linked(int from, int to);     // Megy-e köztük járat
int rest_fare(int from, int to);        // Garas

struct NetParty;
void rest_act(struct NetParty *p, int player, int what, int to); // A gazda oldalán

// A felfedezett települések bitjei, a mentés része.
extern uint32_t rest_found;
bool rest_discover(int x, int z); // Igaz, ha most értünk ide először

#endif
