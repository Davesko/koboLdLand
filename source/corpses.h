// A legyőzött szörnyek teteme egy percig ott marad: aki előbb odaér, az nyerheti
// ki belőle a mesterségéhez való anyagot. A gazda vezeti, a csomag viszi.

#ifndef CORPSES_H
#define CORPSES_H

#include <stdint.h>

#define CORPSE_MAX   6
#define CORPSE_STAY  (60 * 60) // Képkocka
#define CORPSE_REACH 28        // 1/16 mező

typedef struct
{
    uint16_t x, y;  // 1/16 mező
    uint8_t kind;   // MOB_, 0: üres hely
    uint8_t serial; // Más tetem ugyanazon a helyen
} Corpse;

struct NetParty;
struct HostPacket;

void corpse_add(struct NetParty *party, int mob); // Most halt meg
void corpse_tick(struct NetParty *party);
void corpse_skin(struct NetParty *party, int player, int index, int serial, int hits);
int corpse_near(const Corpse corpses[CORPSE_MAX], int x, int y); // A legközelebbi, vagy -1

#endif
