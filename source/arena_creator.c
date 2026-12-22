#include "arena_creator.h"
#include "menu_style.h"
#ifndef UI_PREVIEW
#include <nds.h>
#endif

static int row, cls, weapon, skin, hair, coat, breed, page;
bool creator_first(void) { return page==0; }
static int *const options[]={&breed,&skin,&hair,&coat};
static const int counts[]={3,6,3,4};
static const char *titles[]={"Fajta","Bőrszín","Frizura","Köpeny"};
static const char *choices[][6]={
    {"Szarvas","Bozontos","Nagyfülű"},
    {"Moha","Borostyán","Jég","Bodza","Rozsda","Hamu"},
    {"Sapka","Raszta","Taraj"},{"Bíbor","Tenger","Okker","Lila"}
};

PlayerPacket selection(void)
{
    int id=content_classes[cls].id;
    return (PlayerPacket){.class_id=id,.weapon=arena_weapon(id,weapon),
        .look=skin+6*(hair+3*(coat+4*breed))};
}

#ifndef UI_PREVIEW
bool arena_creator_update(const Input *in)
{
    unsigned k=in->pressed;
    int x=in->touch_x,y=in->touch_y;
    int d=!!(k&KEY_RIGHT)-!!(k&KEY_LEFT);
    if(k&KEY_TOUCH)
    {
        if(y>=163) k |= (x<82 && page) ? KEY_B : KEY_A;
        else if(!page && y>=28 && y<118)
        {
            cls=(y-28)/30*2+x/128;
            weapon=0;
        }
        else if(!page && y>=122 && y<157)
            weapon=x/128;
        else if(page && y>=28 && y<156)
        {
            row=(y-28)/32;
            d=x<130?-1:1;
        }
    }
    if(!page)
    {
        int prior=cls;
        cls=(cls+6+2*!!(k&KEY_DOWN)-2*!!(k&KEY_UP)+d)%6;
        if(prior!=cls) weapon=0;
        if(k&(KEY_L|KEY_R)) weapon^=1;
        if(k&KEY_A) page=1;
    }
    else
    {
        row=(row+4+!!(k&KEY_DOWN)-!!(k&KEY_UP))%4;
        *options[row]=(*options[row]+counts[row]+d)%counts[row];
        if(k&KEY_B) page=0;
        else if(k&KEY_A) return true;
    }
    return false;
}
#endif

void arena_preview(void)
{
    static const char *roles[]={"Közelharc","Távolsági","Területi","Gyógyító","Méreg","Védelem"};
    panel_begin(page?"Külső":"Koboldland",page?"02 / 02":"01 / 02");
    if(!page)
    {
        for(int i=0;i<6;i++)
        {
            int x=7+(i%2)*123,y=28+(i/2)*30;
            bool on=i==cls;
            card(x,y,119,27,on?MINT:INK);
            // Kicsinyített ikon az eredeti képességlapról.
            int tile=i*4;
            for(int v=0;v<22;v++)
                for(int u=0;u<22;u++)
                {
                    int c=ui_sheet(tile%8*32+u*32/22,SHEET_SKILLS+tile/8*32+v*32/22);
                    if(c) ui_row(y+2+v)[x+3+u]=c<=4?UI_RAMP(RAMP_GOLD,c-1):c;
                }
            label(x+29,y+5,on?NIGHT:PAPER,class_name(content_classes[i].id));
            label(x+29,y+16,on?DEEP:MUTE,roles[i]);
        }
        label(10,122,MUTE,"Fegyver");
        label(213,122,MUTE,"L / R");
        for(int i=0;i<2;i++)
        {
            int x=7+i*123;
            card(x,133,119,23,i==weapon?DEEP:INK);
            label(x+10,141,i==weapon?MINT:MUTE,weapon_name(arena_weapon(content_classes[cls].id,i)));
            if(i==weapon) label(x+99,141,MINT,"+");
        }
    }
    else
    {
        for(int i=0;i<4;i++)
        {
            int y=28+32*i, c=row==i?MINT:MUTE;
            card(7,y,242,29,row==i?DEEP:INK);
            label(15,y+11,c,titles[i]);
            for(int j=-4;j<=4;j++)
            {
                int offset=j<0?-j:j;
                ui_fill(102+offset,y+14+j,2,1,c);
                ui_fill(235-offset,y+14+j,2,1,c);
            }
            label(137,y+11,PAPER,choices[i][*options[i]]);
            int n=counts[i];
            for(int j=0;j<n;j++)
                ui_fill(133+8*j,y+23,6,2,*options[i]==j?GOLD:EDGE);
            if(i==1 || i==3)
            {
                const int hues[]={ROSE,BLUE,GOLD,PLUM};
                card(76,y+8,12,12,i==1?UI_RAMP(RAMP_SKIN+skin,2):hues[coat]);
            }
        }
    }
    if(page) label(12,173,MUTE,"B  Vissza");
    card(page?82:7,163,page?167:242,26,GOLD);
    ui_text_center(page?165:128,170,page?"A  Kész":"A  Testreszabás",NIGHT,false);
}
