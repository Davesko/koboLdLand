// Belépési pont: inicializálás és a fő ciklus. A játéklogika külön modulokban van.

#include <nds.h>
#include <gl2d.h>

#include "explore.h"
#include "hud.h"
#include "input.h"
#include "player.h"

int main(int argc, char **argv)
{
    // Felső képernyő: szöveges konzol. Alsó (érintős) képernyő: 2D grafika.
    consoleDemoInit();
    lcdSwap();
    videoSetMode(MODE_0_3D);
    glScreen2D();

    Input input = { 0 };
    Player player;
    player_init(&player);

    while (1)
    {
        swiWaitForVBlank();

        input_update(&input);
        player_update(&player, &input);

        hud_draw(&player);

        glBegin2D();
        player_draw(&player);
        glEnd2D();
        glFlush(0);

        if (input.pressed & KEY_SELECT)
            explore_run(); // 3D világ, START-ra jön vissza
    }

    return 0;
}
