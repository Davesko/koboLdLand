#ifndef ARENA_CREATOR_H
#define ARENA_CREATOR_H
#include "input.h"
#include "net_party.h"
bool arena_creator_update(const Input *input);
void arena_preview(void);
void arena_avatar(int x, int y, int scale, int look, int weapon, bool flash);
void arena_draw(void);
#endif
