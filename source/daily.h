// Naponta az első győzelem minden dungeonben nagy bónuszt ad. A játékos gépe jegyzi,
// a jutalmat a gazda fizeti (prizes.h).

#ifndef DAILY_H
#define DAILY_H
#include <stdbool.h>
#include <stdint.h>

// A mentés része.
typedef struct
{
    uint16_t day, halls; // Melyik nap, és aznap mely csarnokokban nyertem már: bitek
} Daily;

extern Daily daily_mine;

int daily_today(void);
bool daily_due(int hall);  // Ma még jár érte a bónusz
void daily_kill(int kind); // Elesett egy szörny. A főellenségeket nézi
void daily_update(void);   // Képkockánként: elküldi, ami még kifizetetlen
#endif
