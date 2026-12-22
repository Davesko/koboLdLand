#include "menu_style.h"
#ifndef UI_PREVIEW
#include <nds.h>
void menu_colors(void)
{
    static const unsigned palette[]={0x0b121e,0x152334,0x1e3044,0x30475b,0xf3f4ea,0xacbed0,
        0x72edc2,0x12413e,0xffc675,0xff7171,0x74bcff,0xd7acff};
    for(unsigned i=0;i<sizeof(palette)/sizeof(*palette);i++)
    {
        unsigned c=palette[i];
        BG_PALETTE_SUB[NIGHT+i]=RGB15(c>>19,(c>>11)&31,(c>>3)&31);
    }
}
#endif
void card(int x,int y,int w,int h,int c)
{
    ui_fill(x+3,y,w-6,h,c);
    ui_fill(x+1,y+1,w-2,h-2,c);
    ui_fill(x,y+3,w,h-6,c);
}
void label(int x,int y,int c,const char *text)
{
    ui_text(x,y-2,text,c,false);
}
void panel_begin(const char *title,const char *step)
{
    ui_fill(0,0,256,192,NIGHT);
    ui_sprite(0,SHEET_TABS,22,22,5,1,RAMP_GOLD);
    label(32,10,PAPER,title);
    label(245-ui_text_width(step),10,MINT,step);
    ui_fill(9,23,238,1,EDGE);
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
