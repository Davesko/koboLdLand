// A küldetések és a világesemények díszletei: a kisjátékok kulcsa a felső
// képernyőn, az alvó vendég, a vámsorompó és a kirabolt szekér.

#ifndef QUEST_DRAW_H
#define QUEST_DRAW_H

#include "quest_game.h"

// Tábla a (x, y, z) pont fölött, a yaw irányba néző kamera felé fordulva.
void quest_draw_clue(const QuestClue *clue, int32_t x, int32_t y, int32_t z, int16_t yaw, int frame);
void quest_draw_sleeper(int32_t x, int32_t y, int32_t z, int16_t yaw, int frame);
void quest_draw_barrier(bool painted, int32_t x, int32_t y, int32_t z); // Felnyitva áll
void quest_draw_cart(int health, int32_t x, int32_t y, int32_t z, int16_t yaw, bool moving, int frame);

#endif
