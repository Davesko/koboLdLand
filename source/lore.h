// Reakciótan: melyik elempárt próbálta már ki a játékos. A saját gépe vezeti, a mentés
// része. Az első alkalom garast ér, a lapja az Útikalauzban van.

#ifndef LORE_H
#define LORE_H

#include <stdbool.h>
#include <stdint.h>

#define LORE_GARAS 40  // Egy új reakció
#define LORE_ALL   600 // Az utolsóért ráadásul

extern uint32_t lore_mine; // A ReactionId bitjei

uint32_t lore_clean(uint32_t saved);
bool lore_known(int reaction);
int lore_count(void);
int lore_note(int reaction); // Megtörtént. Ha új, a jutalma garasban, különben 0

#endif
