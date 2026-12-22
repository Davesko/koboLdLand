#include "menu_style.h"
#ifndef UI_PREVIEW
#include <nds.h>
void menu_colors(void)
{
    // Sötét fa, bronz, pergamen és moha: a uisheet.png színeihez igazítva.
    static const unsigned palette[]={0x1c0f08,0x2c1a10,0x4c2e1a,0xa06820,0xffecc4,0xd0b080,
        0xb8e070,0x3c4c1c,0xffc860,0xff7c5c,0x7cc8f0,0xd4a4ff};
    for(unsigned i=0;i<sizeof(palette)/sizeof(*palette);i++)
    {
        unsigned c=palette[i];
        BG_PALETTE_SUB[NIGHT+i]=RGB15(c>>19,(c>>11)&31,(c>>3)&31);
    }
}
#endif
#define BRONZE(shade) UI_RAMP(RAMP_GOLD,shade)
// Szegecselt bronzkeret süllyesztett belsővel, mint a make_ui.py frame() rajza.
void card(int x,int y,int w,int h,int c)
{
    ui_outline(x,y,w,h,UI_INK);
    if(w<20 || h<20)
    {
        ui_fill(x+1,y+1,w-2,h-2,c);
        return;
    }
    ui_outline(x+1,y+1,w-2,h-2,BRONZE(3));
    ui_fill(x+2,y+h-2,w-3,1,BRONZE(0));
    ui_fill(x+w-2,y+2,1,h-3,BRONZE(0));
    ui_outline(x+2,y+2,w-4,h-4,BRONZE(1));
    ui_outline(x+3,y+3,w-6,h-6,UI_INK);
    ui_fill(x+4,y+4,w-8,h-8,c==MINT?UI_SMOKE:c); // Felületnek a MINT túl világos
    for(int i=0;i<4;i++)
    {
        int cx=i&1?x+w-4:x+2,cy=i&2?y+h-4:y+2;
        ui_fill(cx,cy,2,2,BRONZE(2));
        ui_fill(cx,cy,1,1,UI_WHITE);
    }
}
void wood(int y,int h)
{
    ui_tile(SHEET_WOOD,WOOD_H,y,h);
}
void label(int x,int y,int c,const char *text)
{
    // A világos betű a fán csak árnyékkal olvasható.
    ui_text(x,y-2,text,c,c!=NIGHT && c!=DEEP);
}
void panel_begin(const char *title,const char *step)
{
    wood(0,UI_HEIGHT);
    ui_sprite(0,SHEET_TABS,22,22,5,1,RAMP_GOLD);
    label(32,10,PAPER,title);
    label(245-ui_text_width(step),10,MINT,step);
    ui_fill(5,23,246,1,EDGE);
    ui_fill(5,24,246,1,UI_INK);
}
const char *class_name(int id)
{
    const ClassDef *c=content_class(id);
    return c?ui_name(c->name):"Kobold";
}
const char *weapon_name(int id)
{
    const ItemDef *w=content_item(id);
    return w?ui_name(w->name):"-";
}
