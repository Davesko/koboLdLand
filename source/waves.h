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
#define WAVE_ELITE 128 // A WAVE művelet arg2 értékében a darabszám mellett
void waves_reset(struct NetParty *p);
void waves_call(struct NetParty *p, int player, int kind, int arg2);
void waves_tick(struct NetParty *p);

#endif
