#ifndef KOBOLD_H
#define KOBOLD_H
#include "input.h"
#include "net_party.h"
bool kobold_update(const Input *input);
void kobold_preview(void);
void kobold_draw(int x, int y, int scale, int look, int weapon, bool flash);
void arena_draw(void);
#endif
