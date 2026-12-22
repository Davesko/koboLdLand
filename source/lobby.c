#include "lobby.h"

#include <nds.h>
#include <stdio.h>

#include "net.h"

static int selected;

static bool update_menu(const Input *input)
{
    if (input->pressed & KEY_A)
        return true;
    if (input->pressed & KEY_X)
        net_host();
    else if (input->pressed & KEY_Y)
    {
        selected = 0;
        net_scan();
    }
    return false;
}

static void update_host_list(const Input *input)
{
    if (input->pressed & KEY_UP)
        selected--;
    if (input->pressed & KEY_DOWN)
        selected++;
    if (selected >= net_host_count())
        selected = net_host_count() - 1;
    if (selected < 0)
        selected = 0;

    if (input->pressed & KEY_A)
        net_join(selected);
}

bool lobby_update(const Input *input)
{
    NetState state = net_state();

    if (state == NET_OFF)
        return update_menu(input);
    if (state == NET_HOSTING || state == NET_CONNECTED)
        return true;

    if (input->pressed & KEY_B)
        net_leave();
    else if (state == NET_SCANNING)
        update_host_list(input);

    return false;
}

static void draw_host_list(void)
{
    printf("Jatekok a kozelben:\n\n");

    if (net_host_count() == 0)
        printf("Kereses...\n");

    for (int i = 0; i < net_host_count(); i++)
    {
        const NetHost *host = net_get_host(i);
        const char *note = "";
        if (!host->same_version)
            note = "mas verzio";
        else if (!host->joinable)
            note = "tele";
        printf("%s %-10s %d/%d %s\n", i == selected ? ">" : " ", host->name,
               host->players, NET_MAX_PLAYERS, note);
    }

    printf("\nA: csatlakozas\n");
}

void lobby_draw(void)
{
    consoleClear();
    printf("KOBOLDLAND\n");
    printf("%s mod\n\n", isDSiMode() ? "DSi" : "DS");

    switch (net_state())
    {
        case NET_OFF:
            printf("B: karakterkeszito\n");
            printf("A: jatek egyedul\n");
            printf("X: kozos jatek inditasa\n");
            printf("Y: csatlakozas\n");
            printf("SELECT: 3D vilag (proba)\n");
            return;
        case NET_SCANNING:
            draw_host_list();
            break;
        case NET_JOINING:
            printf("Csatlakozas...\n");
            break;
        case NET_ERROR:
            printf("Hiba: %s\n", net_error());
            break;
        default:
            printf("Wifi inditasa...\n");
            break;
    }

    printf("B: vissza\n");
}
