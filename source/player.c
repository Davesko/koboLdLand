#include "player.h"
#include "arena_creator.h"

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
        x += clamp_to(input->touch_x - x, -PLAYER_SPEED, PLAYER_SPEED);
        y += clamp_to(input->touch_y - y, -PLAYER_SPEED, PLAYER_SPEED);
    }

    player->position.x = clamp_to(x, PLAYER_RADIUS, SCREEN_WIDTH - 1 - PLAYER_RADIUS);
    player->position.y = clamp_to(y, PLAYER_RADIUS, SCREEN_HEIGHT - 1 - PLAYER_RADIUS);
}

void player_draw(const Player *player, int slot)
{
    int x = player->position.x;
    int y = player->position.y;

    const PlayerPacket *a = &net_party()->players[slot];
    const NetReward *r = &net_party()->rewards[slot];
    int color = r->evade ? RGB15(31,31,31) : slot_colors[slot];
    if (r->hp)
        arena_avatar(x,y,1,a->look,a->weapon,r->flash);
    else
        glBoxFilled(x-2,y-5,x+2,y+3,color);
    glBoxFilled(x-6,y+7,x+6,y+8,color);
}
