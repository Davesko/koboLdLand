#include "lobby.h"
#include "menu_style.h"
#include <nds.h>
#include <stdio.h>
static int selected;

bool lobby_update(const Input *in)
{
    unsigned k=in->pressed;
    int x=in->touch_x,y=in->touch_y;
    NetState state=net_state();
    if(state==NET_OFF)
    {
        if((k&KEY_TOUCH) && y>=33 && y<153)
            k |= (unsigned[]){KEY_A,KEY_X,KEY_Y}[(y-33)/40];
        if(k&KEY_A) return true;
        if(k&KEY_X) net_host();
        else if(k&KEY_Y) { selected=0; net_scan(); }
    }
    else if(state==NET_HOSTING || state==NET_CONNECTED) return true;
    else if((k&KEY_B) || ((k&KEY_TOUCH) && y>=160)) net_leave();
    else if(state==NET_SCANNING && net_host_count())
    {
        int n=net_host_count();
        selected=(selected+n+!!(k&KEY_DOWN)-!!(k&KEY_UP))%n;
        if((k&KEY_TOUCH) && y>=30 && y<30+30*n && x>=6)
        {
            selected=(y-30)/30;
            k|=KEY_A;
        }
        if(k&KEY_A) net_join(selected);
    }
    return false;
}

void lobby_draw(void)
{
    panel_begin("Kaland indítása",isDSiMode()?"DSi":"DS");
    NetState state=net_state();
    if(state==NET_OFF)
    {
        static const char *names[]={"Egyedül","Csapat létrehozása","Csatlakozás"};
        for(int i=0;i<3;i++)
        {
            int y=33+i*40;
            card(7,y,242,35,i?INK:MINT);
            card(15,y+7,21,21,i?SLATE:DEEP);
            label(23,y+14,i?GOLD:MINT,(const char*[]){"A","X","Y"}[i]);
            label(47,y+14,i?PAPER:NIGHT,names[i]);
            for(int j=-4;j<=4;j++) ui_fill(233-(j<0?-j:j),y+17+j,2,1,i?MUTE:DEEP);
        }
    }
    else if(state==NET_SCANNING && net_host_count())
    {
        for(int i=0;i<net_host_count();i++)
        {
            const NetHost *h=net_get_host(i);
            int y=30+30*i;
            card(7,y,242,27,i==selected?DEEP:INK);
            label(17,y+10,PAPER,h->name);
            label(138,y+10,h->joinable?MINT:GOLD,!h->same_version?"Más verzió":h->joinable?"Belépés":"Megtelt");
        }
    }
    else label(12,84,GOLD,state==NET_ERROR?net_error():state==NET_SCANNING?"Csapatok keresése...":"Kapcsolódás...");
    label(12,171,MUTE,state==NET_OFF?"B   Karakter szerkesztése":"B   Vissza");
}
