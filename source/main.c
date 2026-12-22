// Belépési pont: inicializálás és a fő ciklus. A játéklogika külön modulokban van.

#include <nds.h>
#include <gl2d.h>

#include "explore.h"
#include "hud.h"
#include "arena_creator.h"
#include "input.h"
#include "lobby.h"
#include "net_party.h"
#include "player.h"

static Player players[NET_MAX_PLAYERS];
static uint32_t player_mask; // Az n. bit jelzi, hogy az n. helyen van játékos

static void game_start(void)
{
    for (int slot = 0; slot < NET_MAX_PLAYERS; slot++)
        player_init(&players[slot], slot);
    player_mask = BIT(net_local_slot());
}

static void game_update(const Input *input)
{
    int local = net_local_slot();
    if (!net_party()->players[local].id || net_party()->rewards[local].hp)
        player_update(&players[local], input);

    NetPosition positions[NET_MAX_PLAYERS];
    for (int slot = 0; slot < NET_MAX_PLAYERS; slot++)
        positions[slot] = players[slot].position;

    unsigned k = input->pressed;
    bool modifier = input->held & KEY_SELECT;
    int action = modifier ? -1 : (k & KEY_B) ? EVADE : (k & KEY_X) ? X_SKILL :
        (k & KEY_Y) ? Y_SKILL : (k & KEY_L) ? L_SKILL : (k & KEY_R) ? R_SKILL :
        (input->held & KEY_A) ? BASIC : -1;
    net_controls(action, modifier && (k & KEY_Y), modifier && (k & KEY_X));
    player_mask = net_exchange(positions);

    for (int slot = 0; slot < NET_MAX_PLAYERS; slot++)
        players[slot].position = positions[slot];
}

static void game_draw(void)
{
    arena_draw();
    for (int slot = 0; slot < NET_MAX_PLAYERS; slot++)
    {
        if (player_mask & BIT(slot))
        {
            player_draw(&players[slot], slot);
            if (net_party()->players[slot].pet)
            {
                int x = players[slot].position.x + 7;
                int y = players[slot].position.y + 4;
                glBoxFilled(x, y, x + 3, y + 3, RGB15(31, 31, 0));
            }
        }
    }
}

int main(int argc, char **argv)
{
    // Felső képernyő: szöveges konzol. Alsó (érintős) képernyő: 2D grafika.
    consoleDemoInit();
    lcdSwap();
    videoSetMode(MODE_0_3D);
    glScreen2D();

    Input input = { 0 };
    bool in_game = false, creator = true;

    while (1)
    {
        // Nem swiWaitForVBlank: a wifi saját szálon fut, annak is idő kell.
        cothread_yield_irq(IRQ_VBLANK);

        input_update(&input);
        net_update();

        if (creator)
        {
            if (arena_creator_update(&input)) creator = false;
        }
        else if (!in_game && net_state() == NET_OFF && (input.pressed & KEY_B))
            creator = true;
        else if (!in_game && lobby_update(&input))
        {
            game_start();
            in_game = true;
        }
        else if (in_game && (input.pressed & KEY_START))
        {
            net_leave();
            in_game = false;
        }

        if (in_game)
        {
            game_update(&input);
            hud_draw(player_mask);
        }
        else if (!creator)
            lobby_draw();

        glBegin2D();
        glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(0));
        if (creator)
            arena_preview();
        else if (in_game)
            game_draw();
        glEnd2D();
        glFlush(0);

        // 3D világ, START-ra jön vissza. Csak a főmenüből: kapcsolat közben a
        // net_update() kimaradna, az arénában pedig a SELECT módosító gomb.
        if (!creator && !in_game && net_state() == NET_OFF && (input.pressed & KEY_SELECT))
            explore_run();
    }

    return 0;
}
