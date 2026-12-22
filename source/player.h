// Egy játékos: mozgás és kirajzolás. Minden játékos ugyanilyen, a helye
// (0..NET_MAX_PLAYERS-1) dönti el a színét.

#ifndef PLAYER_H
#define PLAYER_H

#include "input.h"
#include "net.h"

typedef struct
{
    NetPosition position; // A középpont helye képpontban
} Player;

void player_init(Player *player, int slot);
void player_update(Player *player, const Input *input); // Csak a saját játékosra
void player_draw(const Player *player, int slot);

#endif
