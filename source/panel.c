#include "panel.h"
#include <stdio.h>
#include <string.h>
#ifndef UI_PREVIEW
#include <nds.h>
#include "world.h"
#include "sky.h"
#endif

static uint8_t screen[256*192] __attribute__((aligned(32)));
static const unsigned palette[] = {
    0,0x0b121e,0x142131,0x1e3044,0x30475b,0xf3f4ea,0xacbed0,0x72edc2,0x12413e,
    0xffc675,0xff7171,0x74bcff,0xd7acff,0x387165,0xa48a68,0x255578
};
#ifndef UI_PREVIEW
static void *bitmap;
void panel_init(void)
{
    videoSetModeSub(MODE_5_2D);
    vramSetBankC(VRAM_C_SUB_BG);
    int bg = bgInitSub(3,BgType_Bmp8,BgSize_B8_256x256,0,0);
    bitmap = bgGetGfxPtr(bg);
    for (unsigned i=0;i<sizeof(palette)/sizeof(*palette);i++)
    {
        unsigned c=palette[i];
        BG_PALETTE_SUB[i]=RGB15(c>>19,(c>>11)&31,(c>>3)&31);
    }
}
void panel_end(void)
{
    DC_FlushRange(screen,sizeof(screen));
    dmaCopy(screen,bitmap,sizeof(screen));
}
#endif

static void fill(int x,int y,int w,int h,int color)
{
    if (x<0 || y<0 || x+w>256 || y+h>192 || w<=0) return;
    for (int j=0;j<h;j++) memset(screen+(y+j)*256+x,color,w);
}

void card(int x,int y,int w,int h,int c)
{
    fill(x+3,y,w-6,h,c);
    fill(x+1,y+1,w-2,h-2,c);
    fill(x,y+3,w,h-6,c);
}

// Saját 5x7 betűk, az ékezetek két további soron jelennek meg.
static const unsigned char font[][7]={
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
 {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
 {15,16,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
 {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,25,25,21,19,19,17},{14,17,17,17,17,17,14},
 {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
 {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
 {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
 {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
 {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
 {14,17,17,15,1,1,14},{0,1,2,4,8,16,0},{0,0,0,14,0,0,0},
 {0,0,0,0,0,6,6},{0,4,0,0,0,4,0},{0,4,4,31,4,4,0},
 {2,4,8,16,8,4,2},{8,4,2,1,2,4,8}
};

void label(int x,int y,int color,const char *text)
{
    const char *keys="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/-.:+<>";
    while (*text && x<=251)
    {
        unsigned char c=*text++;
        if (c>=128 && *text)
        {
            unsigned char b=*text++;
            bool dbl=c==197;
            bool dots=b==150 || b==156 || b==182 || b==188;
            c=dbl ? (b<160?'O':'U') : (b&31)==1?'A':(b&31)==9?'E':
              (b&31)==13?'I':(b&31)==19 || (b&31)==22?'O':'U';
            fill(x+3,y-2,1,1,color);
            if (!dots) fill(x+2,y-1,1,1,color);
            if (dbl || dots) fill(x+1,y-2,1,1,color);
            if (dbl) fill(x,y-1,1,1,color);
        }
        if (c>='a' && c<='z') c-=32;
        if (c==' ') { x+=4; continue; }
        const char *pos=strchr(keys,c);
        if (pos)
        {
            int k=pos-keys;
            for(int j=0;j<7;j++)
                for(int i=0;i<5;i++)
                    if (font[k][j] & (16>>i)) fill(x+i,y+j,1,1,color);
        }
        x+=6;
    }
}

void icon(int x,int y,int c,int kind)
{
    static const unsigned bits[][9]={
        {4,14,31,14,68,238,511,238,68},
        {7,15,30,60,120,240,96,144,256},
        {16,56,124,254,511,254,124,56,16},
        {16,48,112,255,124,24,56,48,32},
        {56,56,56,511,511,511,56,56,56},
        {0,198,495,511,254,124,56,16,0},
        {16,56,124,254,511,479,396,256,0}
    };
    for(int j=0;j<9;j++)
        for(int i=0;i<9;i++)
            if(bits[kind][j]&(256>>i)) fill(x+i,y+j,1,1,c);
}

void panel_begin(const char *title,const char *step)
{
    memset(screen,NIGHT,sizeof(screen));
    icon(9,8,GOLD,0);
    label(25,10,PAPER,title);
    label(184,10,MINT,step);
    fill(9,23,238,1,EDGE);
}

const char *class_name(int id)
{
    static const char *names[]={"","Harcos","Vadász","Mágus","Sámán","Árnyékpenge","Rúnavár"};
    return id>=1 && id<=6 ? names[id] : "Kobold";
}

const char *weapon_name(int id)
{
    static const char *names[]={"","Kard","Balta","Íj","Tőr","Bot","Pálca","Buzogány"};
    return id>=1 && id<=7 ? names[id] : "-";
}

#ifndef UI_PREVIEW
static void minimap(int cx,int cz,int local)
{
    const HostPacket *v=net_party();
    static const int colors[]={LEAF,DEEP,EDGE,INK,PAPER,TRAIL,TRAIL,ROSE,SEA,GOLD};
    for(int j=0;j<20;j++)
        for(int i=0;i<20;i++)
        {
            int x=cx+i-10,z=cz+j-10;
            PropId prop=world_prop(x,z);
            int c=colors[world_ground(x,z)];
            if(prop==PROP_TREE) c=DEEP;
            if(prop==PROP_HOUSE || prop==PROP_CAMPFIRE || prop==PROP_TENT) c=GOLD;
            fill(167+i*4,32+j*4,4,4,c);
        }
    for(int i=0;i<MOB_COUNT+NET_MAX_PLAYERS;i++)
    {
        int n=i-MOB_COUNT;
        if(n<0 ? !v->mobs[i].hp : !v->players[n].id) continue;
        int x=(n<0?v->mobs[i].x:v->players[n].x)/16-cx;
        int z=(n<0?v->mobs[i].y:v->players[n].y)/16-cz;
        if(x>=-9 && x<=9 && z>=-9 && z<=9)
        {
            fill(205+x*4,70+z*4,7,7,NIGHT);
            fill(206+x*4,71+z*4,5,5,n<0?ROSE:n==local?PAPER:BLUE);
        }
    }
}

static void meter(int y,int color,int kind,int value,int max)
{
    char buf[24];
    icon(9,y,color,kind);
    fill(24,y+2,72,5,EDGE);
    if(max) fill(24,y+2,72*value/max,5,color);
    snprintf(buf,sizeof(buf),"%d/%d",value,max);
    label(103,y+1,PAPER,buf);
}

void panel_draw(int local,int page)
{
    const HostPacket *v=net_party();
    const PlayerPacket *a=&v->players[local];
    const NetReward *r=&v->rewards[local];
    char buf[48];
    snprintf(buf,sizeof(buf),"%s %d",net_state()==NET_LOST?"Offline":"Szint",r->progress.level);
    panel_begin(class_name(a->class_id),buf);
    if(!page)
    {
        meter(32,ROSE,5,r->hp,r->max_hp);
        meter(48,BLUE,2,r->mana,r->max_mana);
        meter(64,GOLD,0,r->progress.xp,xp_to_next(r->progress.level));
        snprintf(buf,sizeof(buf),"%s   %d/3",weapon_name(a->weapon),r->charge);
        label(10,83,MINT,buf);
        label(10,101,MUTE,"Tárgyak  >");
        minimap(a->x/16,a->y/16,local);
    }
    else
    {
        static const char *rank[]={"Közönséges","Jó","Ritka","Hősi","Legendás"};
        static const int hue[]={PAPER,MINT,BLUE,PLUM,GOLD};
        int t=r->rarity%5;
        card(8,29,240,64,INK);
        label(16,36,hue[t],rank[t]);
        label(113,36,PAPER,weapon_name(a->weapon));
        snprintf(buf,sizeof(buf),"Zsákmány  %d",r->drops);
        label(16,55,MUTE,buf);
        const ItemDef *item=content_item(r->last_drop.base_id);
        label(113,55,GOLD,item?item->name:"-");
        snprintf(buf,sizeof(buf),"Vadászat  %d/3",r->kills);
        label(16,75,PAPER,buf);
        snprintf(buf,sizeof(buf),"Pet  %s",a->pet?"aktív":"alvó");
        label(158,75,MINT,buf);
        label(10,101,MUTE,"<  Térkép");
    }
    fill(9,115,238,1,EDGE);
    label(10,120,MUTE,world_place_name(a->x/16,a->y/16));
    label(184,120,GOLD,sky_name());
    for(int i=0;i<4;i++)
    {
        int x=7+(i%2)*123,y=132+(i/2)*30;
        const SkillDef *s=arena_skill(a->class_id,i);
        if(!s) continue;
        int cd=r->cooldown[i];
        bool ready=!cd && r->mana>=s->mana_pct*r->max_mana/100 && r->hp;
        card(x,y,119,26,ready?DEEP:INK);
        icon(x+6,y+8,ready?MINT:MUTE,s->heal_pct?4:s->damage_pct?1:2);
        label(x+20,y+5,ready?PAPER:MUTE,s->name);
        if(cd) snprintf(buf,sizeof(buf),"%d s",cd);
        else snprintf(buf,sizeof(buf),"%d MP",s->mana_pct*r->max_mana/100);
        label(x+20,y+16,cd?GOLD:BLUE,buf);
    }
}
#endif
