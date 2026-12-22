#include "title.h"
#include "menu_style.h"
#include <nds.h>

static int cursor,volume=2,channel=-1;
static bool settings,reverse;
static int8_t theme[32*2400] __attribute__((aligned(32)));

void title_init(void)
{
    // Pengetett dallam és négy ütemes basszus, 8 kHz-es mono hurok.
    static const int notes[]={294,440,587,659,698,659,587,440,
        349,440,523,587,659,523,440,392,
        392,466,587,698,784,698,587,466,
        330,440,554,659,587,554,440,330};
    static const int bass[]={147,175,196,110};
    for(int i=0;i<32;i++)
        for(int t=0;t<2400;t++) {
            int p=t*notes[i]*512/125;
            int b=(i%8*2400+t)*bass[i/8]*512/125;
            int env=t<80?t*29:2400-t;
            theme[i*2400+t]=((sinLerp(p)*3+sinLerp(2*p)+sinLerp(b)*2)*env)>>19;
        }
    DC_FlushRange(theme,sizeof(theme));
    soundEnable();
}

void title_music(bool menu)
{
    if(!menu || !volume) {
        if(channel>=0) soundKill(channel);
        channel=-1;
    } else if(channel<0)
        channel=soundPlaySample(theme,SoundFormat_8Bit,sizeof(theme),8000,volume*30,64,true,0);
}

int title_camera(void) { return reverse?-1:1; }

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
        if(cursor==0) {
            volume=(volume+((k&KEY_LEFT)?3:1))%4;
            if(channel>=0) soundSetVolume(channel,volume*30);
        } else if(cursor==1) reverse=!reverse;
        else { settings=false; cursor=2; }
    }
    return -1;
}

void title_draw(void)
{
    static const char *names[]={"Új kaland","Multiplayer","Beállítások"};
    static const char *prefs[]={"Menüzene","Kamera","Vissza"};
    static const char *levels[]={"Ki","Halk","Közepes","Hangos"};
    static const char *hints[]={"Egy játékos","2-3 játékos","Hang és kamera"};
    ui_fill(0,0,256,192,NIGHT);
    for(int i=0;i<2;i++) {
        ui_fill(14+160*i,21,68,1,EDGE);
        for(int j=-3;j<=3;j++) {
            int r=j<0?-j:j;
            ui_fill(87+82*i+r,21+j,7-2*r,1,GOLD);
        }
    }
    ui_text_center(128,16,settings?"Beállítások":"Koboldland",GOLD,false);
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
        const char *hint=settings?(i==0?levels[volume]:i==1?(reverse?"Fordított":"Normál"):"B"):hints[i];
        label(231-ui_text_width(hint),y+14,color,hint);
    }
    ui_text_center(128,171,settings?"Bal / jobb    B  Vissza":"A  Kiválasztás",MUTE,false);
}
