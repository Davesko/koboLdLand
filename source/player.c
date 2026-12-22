#include "player.h"

#include <nds.h>
#include <gl2d.h>

#define PLAYER_RADIUS 8
#define PLAYER_SPEED  2

static int clamp_to(int value, int min, int max)
{
    if (value < min)
        return min;
    if (value > max)
        return max;
    return value;
}

void player_init(Player *player)
{
    player->x = SCREEN_WIDTH / 2;
    player->y = SCREEN_HEIGHT / 2;
}

void player_update(Player *player, const Input *input)
{
    if (input->held & KEY_LEFT)
        player->x -= PLAYER_SPEED;
    if (input->held & KEY_RIGHT)
        player->x += PLAYER_SPEED;
    if (input->held & KEY_UP)
        player->y -= PLAYER_SPEED;
    if (input->held & KEY_DOWN)
        player->y += PLAYER_SPEED;

    if (input->touching)
    {
        player->x = input->touch_x;
        player->y = input->touch_y;
    }

    player->x = clamp_to(player->x, PLAYER_RADIUS, SCREEN_WIDTH - 1 - PLAYER_RADIUS);
    player->y = clamp_to(player->y, PLAYER_RADIUS, SCREEN_HEIGHT - 1 - PLAYER_RADIUS);
}

void player_draw(const Player *player)
{
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(0));
    glBoxFilled(player->x - PLAYER_RADIUS, player->y - PLAYER_RADIUS,
                player->x + PLAYER_RADIUS, player->y + PLAYER_RADIUS,
                RGB15(31, 20, 4));
}
