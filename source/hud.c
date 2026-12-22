#include "hud.h"

#include <nds.h>
#include <stdio.h>

// A beépített konzolbetűtípus csak ASCII, ezért itt nincs ékezet.
void hud_draw(const Player *player)
{
    consoleClear();
    printf("KOBOLDLAND\n\n");
    printf("Iranygombok: mozgas\n");
    printf("Erintes: ugras oda\n\n");
    printf("Pozicio: %d, %d\n", player->x, player->y);
}
