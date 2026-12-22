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

static const uint16_t slot_colors[NET_MAX_PLAYERS] = {
    RGB15(31, 20, 4), // Narancs
    RGB15(8, 24, 31), // Kék
    RGB15(12, 31, 8), // Zöld
};

void player_init(Player *player, int slot)
{
    player->position.x = SCREEN_WIDTH * (slot + 1) / (NET_MAX_PLAYERS + 1);
    player->position.y = SCREEN_HEIGHT / 2;
}

void player_update(Player *player, const Input *input)
{
    int x = player->position.x;
    int y = player->position.y;

    if (input->held & KEY_LEFT)
        x -= PLAYER_SPEED;
    if (input->held & KEY_RIGHT)
        x += PLAYER_SPEED;
    if (input->held & KEY_UP)
        y -= PLAYER_SPEED;
    if (input->held & KEY_DOWN)
        y += PLAYER_SPEED;

    if (input->touching)
    {
        x = input->touch_x;
        y = input->touch_y;
    }

    player->position.x = clamp_to(x, PLAYER_RADIUS, SCREEN_WIDTH - 1 - PLAYER_RADIUS);
    player->position.y = clamp_to(y, PLAYER_RADIUS, SCREEN_HEIGHT - 1 - PLAYER_RADIUS);
}

void player_draw(const Player *player, int slot)
{
    int x = player->position.x;
    int y = player->position.y;

    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(0));
    glBoxFilled(x - PLAYER_RADIUS, y - PLAYER_RADIUS,
                x + PLAYER_RADIUS, y + PLAYER_RADIUS, slot_colors[slot]);
}
