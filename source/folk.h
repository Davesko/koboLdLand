// Ki kicsoda: a lakók foglalkozása és hangja, a nevükhöz kötve (content/folk.def).
// Csak adat, nem rajzol és nem szól.

#ifndef FOLK_H
#define FOLK_H

#include <stdint.h>

typedef struct
{
    const char *cry; // Mindig ezt mondja, vagy NULL
    uint16_t pitch;  // Hz
    uint8_t tract, pace, rasp, shake;
} Voice;

typedef struct
{
    const char *name, *job;
    Voice voice;
} Folk;

extern const Folk folk_list[];
extern const int folk_count;

const char *folk_job(const char *name); // NULL: nincs a listán
Voice folk_voice(const char *name);     // Ismeretlen névhez is mindig ugyanaz a hang

#endif
