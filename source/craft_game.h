// A készítés kis érintős játékai, mesterségenként egy. Az eredmény 0-100 pont.

#ifndef CRAFT_GAME_H
#define CRAFT_GAME_H

#include <stdbool.h>
#include <stdint.h>

void craft_game_start(int prof, uint32_t seed, int hard); // hard: 0-3
void craft_game_stop(void);
bool craft_game_running(void);
// Képkockánként egyszer. A pontszám, vagy -1, amíg tart.
int craft_game_update(bool touching, bool pressed, int x, int y);
void craft_game_draw(void); // 256x156 képpont

#endif
