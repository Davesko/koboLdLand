// Kezdőmenü: egyedül játszás, közös játék indítása vagy csatlakozás.

#ifndef LOBBY_H
#define LOBBY_H

#include <stdbool.h>

#include "input.h"

// Igaz, ha indulhat a játék.
bool lobby_update(const Input *input);
void lobby_draw(void);

#endif
