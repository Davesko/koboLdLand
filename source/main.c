// Belépési pont: inicializálás és a fő ciklus. A játéklogika külön modulokban van.

#include <nds.h>
#include <gl2d.h>

#include "hud.h"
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
    player_update(&players[net_local_slot()], input);

    NetPosition positions[NET_MAX_PLAYERS];
    for (int slot = 0; slot < NET_MAX_PLAYERS; slot++)
        positions[slot] = players[slot].position;

    net_controls(input->pressed & KEY_A, input->pressed & KEY_Y, input->pressed & KEY_X);
    player_mask = net_exchange(positions);

    for (int slot = 0; slot < NET_MAX_PLAYERS; slot++)
        players[slot].position = positions[slot];
}

static void game_draw(void)
{
    for (int slot = 0; slot < NET_MAX_PLAYERS; slot++)
    {
        if (player_mask & BIT(slot))
        {
            player_draw(&players[slot], slot);
            if ((net_state() == NET_HOSTING || net_state() == NET_CONNECTED)
                && net_party()->players[slot].pet)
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
    bool in_game = false;

    while (1)
    {
        // Nem swiWaitForVBlank: a wifi saját szálon fut, annak is idő kell.
        cothread_yield_irq(IRQ_VBLANK);

        input_update(&input);
        net_update();

        if (!in_game && lobby_update(&input))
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
        else
            lobby_draw();

        glBegin2D();
        if (in_game)
            game_draw();
        glEnd2D();
        glFlush(0);
    }

    return 0;
}
