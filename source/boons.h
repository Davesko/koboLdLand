// A döntések ékszereinek és rúnáinak hatása. Csak a gazda számol: az ékszer
// azonosítója és a kézben lévő fegyver úgyis nála van.

#ifndef BOONS_H
#define BOONS_H

#include <stdbool.h>
#include <stdint.h>

#include "loot.h"
#include "net.h"

// A jellem rúnái az EXTRA_RUNE mezőben, a készletek számozása felett.
#define RUNE_SOUL 64
#define SOUL_RUNES 3
bool boon_rune(int extra, int *stat, int *value, bool *scales); // Hamis, ha nem ilyen
const char *soul_rune_name(int soul);
const char *soul_rune_text(int soul);

const char *boon_text(int item); // Az ékszer hatása, vagy NULL
bool item_fated(int item);

typedef struct { uint8_t rush[NET_MAX_PLAYERS], rolled[NET_MAX_PLAYERS]; } BoonBrain;

struct NetParty;
int boons_before(struct NetParty *p, int i, int j, bool third, bool ambush); // A sebzés %-a
void boons_after(struct NetParty *p, int i, int j, bool crit, bool perfect);
void boons_evade(struct NetParty *p, int i);
void boons_kill(struct NetParty *p, int j);
void boons_tick(struct NetParty *p);

#endif
