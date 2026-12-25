// Támadók, akiket egy küldetés hív elő: a védekezés hullámai, a kíséret rajtaütői és a
// megidézett szörnyek. A játékos gépe kéri, a gazda teszi le őket kölcsönzött helyekre.

#ifndef WAVES_H
#define WAVES_H

#include <stdbool.h>
#include <stdint.h>

#define WAVE_MAX 4
typedef struct
{
    uint8_t first, count; // Hol állnak a mobs tömbben. count 0: senki
    uint8_t rest;         // Képkocka, amíg az utolsó tetem eltűnik
    uint8_t who;
} WaveBrain;

struct NetParty;
#define WAVE_ELITE 128 // A SWARM művelet arg2 értékében a darabszám mellett
#define WAVE_EASE 3    // A 3-6. bit: ennyiszer ennyi szinttel gyengébbek a hívójuknál
#define WAVE_WEAKER(levels) (((levels) / WAVE_EASE > 15 ? 15 : (levels) / WAVE_EASE) << 3)
void waves_reset(struct NetParty *p);
void waves_call(struct NetParty *p, int player, int kind, int arg2);
void waves_tick(struct NetParty *p);

#endif
