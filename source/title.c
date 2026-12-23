#include "title.h"
#include "menu_style.h"
#include "prefs.h"
#include <nds.h>

static int cursor;
static bool settings;

int title_volume(void) { return prefs_music(); }
int title_camera(void) { return prefs_pick(PREF_TURN)?-1:1; }

int title_update(const Input *in)
{
    unsigned k=in->pressed;
    if(k&KEY_B) { settings=false; cursor=0; return -1; }
    cursor=(cursor+3+!!(k&KEY_DOWN)-!!(k&KEY_UP))%3;
    if((k&KEY_TOUCH) && in->touch_y>=46 && in->touch_y<160 &&
        in->touch_x>=12 && in->touch_x<244) {
        cursor=(in->touch_y-46)/38;
        k|=KEY_A;
    }
    if(!settings) {
        if(k&KEY_A) {
            if(cursor<2) return cursor;
            settings=true;
            cursor=0;
        }
    } else if(k&(KEY_A|KEY_LEFT|KEY_RIGHT)) {
        if(cursor==0) prefs_next(PREF_MUSIC,k&KEY_LEFT?-1:1),prefs_keep(PREF_MUSIC);
        else if(cursor==1) prefs_next(PREF_TURN,1),prefs_keep(PREF_TURN);
        else { settings=false; cursor=2; }
    }
    return -1;
}

void title_draw(void)
{
    static const char *names[]={"Egyedül","Haverokkal","Beállítások"};
    static const char *prefs[]={"Zene","Kamera","Vissza"};
    static const char *hints[]={"Egy játékos","2-4 játékos","Zene és kamera"};
    wood(0,UI_HEIGHT);
    for(int i=0;i<2;i++) {
        ui_fill(14+160*i,21,68,1,EDGE);
        for(int j=-3;j<=3;j++) {
            int r=j<0?-j:j;
            ui_fill(87+82*i+r,21+j,7-2*r,1,GOLD);
        }
    }
    ui_text_center(128,16,settings?"Beállítások":"Koboldland",GOLD,true);
    for(int i=0;i<3;i++) {
        int y=46+38*i;
        bool on=i==cursor;
        card(12,y,232,34,on?MINT:EDGE);
        card(13,y+1,230,32,on?DEEP:INK);
        int color=on?MINT:MUTE;
        for(int j=-4;j<=4;j++) {
            int r=j<0?-j:j;
            ui_fill(25+r,y+16+j,9-2*r,1,color);
        }
        label(44,y+14,on?PAPER:MUTE,settings?prefs[i]:names[i]);
        const char *hint=settings?(i==0?prefs_value(PREF_MUSIC):i==1?prefs_value(PREF_TURN):"B"):hints[i];
        label(231-ui_text_width(hint),y+14,color,hint);
    }
    ui_text_center(128,171,settings?"Bal / jobb    B  Vissza":"A  Kiválasztás",MUTE,true);
}
