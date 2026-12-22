#ifndef ARENA_CREATOR_H
#define ARENA_CREATOR_H
#include "input.h"
#include "net_party.h"
bool arena_creator_update(const Input *input);
bool creator_first(void);
void arena_preview(void);
PlayerPacket selection(void);
#endif
