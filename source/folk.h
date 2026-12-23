// Ki kicsoda: a lakók foglalkozása és hangja, a nevükhöz kötve (content/folk.def).
// Csak adat, nem rajzol és nem szól.

#ifndef FOLK_H
#define FOLK_H

#include <stdint.h>

typedef enum { TONGUE_MAN, TONGUE_WOMAN, TONGUE_KOBOLD, TONGUE_ELDER, TONGUE_NOBLE, TONGUE_BRUTE, TONGUE_WHISPER, TONGUES } Tongue;

typedef struct
{
    const char *cry; // Mindig ezt mondja, vagy NULL
    uint16_t pitch;  // Hz
    uint8_t tract, pace, rasp, shake;
    uint8_t tongue;  // Milyen halandzsán beszél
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
