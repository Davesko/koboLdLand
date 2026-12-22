// A játékos: mozgás és kirajzolás.

#ifndef PLAYER_H
#define PLAYER_H

#include "input.h"

typedef struct
{
    int x; // A középpont helye képpontban
    int y;
} Player;

void player_init(Player *player);
void player_update(Player *player, const Input *input);
void player_draw(const Player *player);

#endif
