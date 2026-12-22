#include "kobold.h"
#include <nds.h>
#include <gl2d.h>
#include <stdio.h>

static int row, cls, weapon, skin, hair, coat;
static const char *labels[] = {"Kaszt", "Fegyver", "Bor", "Haj", "Kopeny"};
static const char *skins[] = {"Moha", "Borostyan", "Jeg", "Bodza"};
static const char *cuts[] = {"Tar", "Taraj", "Copf", "Tuske"};
static const char *coats[] = {"Bibor", "Tenger", "Oker", "Lila"};

static int look(void)
{
    return skin | (hair << 2) | (coat << 4);
}

bool kobold_update(const Input *input)
{
    unsigned k = input->pressed;
    row = (row + 5 + !!(k & KEY_DOWN) - !!(k & KEY_UP)) % 5;
    int d = !!(k & KEY_RIGHT) - !!(k & KEY_LEFT);
    int id = content_classes[cls].id;
    if (row == 0 && d)
    {
        cls = (cls + content_class_count + d) % content_class_count;
        weapon = 0;
    }
    else if (row == 1)
    {
        int n = 0;
        while (arena_weapon(id,n)) ++n;
        if (n) weapon = (weapon+n+d)%n;
    }
    else if (row >= 2)
    {
        int *options[] = {&skin, &hair, &coat};
        int *value = options[row-2];
        *value = (*value+4+d)%4;
    }
    id = content_classes[cls].id;
    if (k & KEY_A)
    {
        net_character(id, arena_weapon(id,weapon), look());
        return true;
    }
    return false;
}

void kobold_draw(int x, int y, int scale, int style, int weapon_id, bool flash)
{
    static const int greens[] = {RGB15(14,24,7),RGB15(30,17,5),RGB15(8,24,25),RGB15(23,14,26)};
    static const int colors[] = {RGB15(25,4,7),RGB15(4,14,25),RGB15(28,18,3),RGB15(16,6,24)};
    int ink = RGB15(3,3,6), face = greens[style&3], cloth = colors[(style>>4)&3];
    int gold = RGB15(31,24,9), white = RGB15(31,31,27);
    int cut = (style>>2)&3;
#define BOX(a,b,c,d,col) glBoxFilled(x+(a)*scale,y+(b)*scale,x+((c)+1)*scale-1,y+((d)+1)*scale-1,col)
    BOX(-6,6,6,7,ink);
    BOX(-4,0,4,5,ink);
    BOX(-3,1,3,4,cloth);
    BOX(-1,2,0,3,gold);
    BOX(-8,-6,8,-4,ink);
    BOX(-7,-5,7,-4,face);
    BOX(-5,-7,5,0,ink);
    BOX(-4,-6,4,-1,face);
    BOX(-3,-4,-2,-3,white);
    BOX(2,-4,3,-3,white);
    BOX(-2,-3,-2,-3,ink);
    BOX(2,-3,2,-3,ink);
    BOX(-1,-2,1,-1,RGB15(9,12,4));
    BOX(-3,-1,-3,0,white);
    BOX(3,-1,3,0,white);
    if (cut == 1) { BOX(-1,-10,1,-7,cloth); BOX(-2,-8,2,-7,cloth); }
    if (cut == 2) { BOX(-6,-9,-3,-7,ink); BOX(-7,-8,-6,-5,cloth); }
    if (cut == 3) for (int j=-3;j<=3;j+=3) BOX(j,-9,j+1,-7,ink);
    int steel = flash ? gold : RGB15(21,25,30);
    BOX(6,-2,6,5,gold);
    switch (weapon_id)
    {
        case ITEM_BOW: BOX(7,-3,8,4,ink); BOX(9,-1,9,2,gold); break;
        case ITEM_AXE: BOX(5,-5,8,-2,steel); BOX(8,-6,9,-1,steel); break;
        case ITEM_MACE: BOX(5,-5,8,-2,steel); BOX(6,-6,7,-1,steel); break;
        case ITEM_STAFF: BOX(6,-7,6,5,gold); BOX(5,-8,7,-6,cloth); break;
        case ITEM_WAND: BOX(5,-4,7,-2,white); break;
        default: BOX(6,weapon_id==ITEM_SWORD?-7:-2,7,1,steel); BOX(5,2,8,2,gold);
    }
#undef BOX
}

void kobold_preview(void)
{
    const ClassDef *c = &content_classes[cls];
    int w = arena_weapon(c->id,weapon);
    const char *values[] = {c->name,content_item(w)->name,skins[skin],cuts[hair],coats[coat]};
    consoleClear();
    printf("KOBOLDLAND   /   KARAKTER\n\n");
    for (int i=0;i<5;i++)
        printf("%c %-8s < %s >\n", i==row?'>':' ',labels[i],values[i]);
    printf("\nArena  /  10. szint\n");
    for (int i=0;i<4;i++)
        printf("%c  %s\n","XYLR"[i],arena_skill(c->id,i)->name);
    printf("\nFel/le: sor   Bal/jobb: valtas\nA: kesz\n");
    glBoxFilled(0,0,255,191,RGB15(4,6,10));
    glBoxFilled(47,150,209,161,RGB15(10,12,17));
    kobold_draw(124,94,8,look(),w,false);
}

void arena_draw(void)
{
    glBoxFilled(0,0,255,191,RGB15(4,9,9));
    for (int x=0;x<256;x+=32)
        for (int y=0;y<192;y+=32)
            glBoxFilled(x+1,y+1,x+31,y+31,RGB15(6,12,11));
    const HostPacket *v = net_party();
    for (int i=0;i<NET_MAX_PLAYERS;i++)
    {
        const NetReward *r = &v->rewards[i];
        if (!r->echo && !r->pulse) continue;
        int x=r->mark_x, y=r->mark_y, d=r->echo ? 6 : 12+3*(10-r->pulse);
        int color = r->pulse ? RGB15(31,26,9) : RGB15(9,25,30);
        for (int j=-1;j<=1;j+=2)
        {
            glBoxFilled(x-d,y+j*d,x+d,y+j*d+1,color);
            glBoxFilled(x+j*d,y-d,x+j*d+1,y+d,color);
        }
    }
    for (int i=0;i<MOB_COUNT;i++)
    {
        const ArenaMob *m = &v->mobs[i];
        if (!m->hp || !m->max_hp) continue;
        int x=m->x,y=m->y,r=i==2?11:7;
        int color=i==0?RGB15(12,26,8):i==1?RGB15(17,17,20):RGB15(25,9,4);
        if (m->warning) glBoxFilled(x-r-2,y-r-2,x+r+2,y+r+2,RGB15(31,23,3));
        if (i) {
            glBoxFilled(x-r,y-r-4,x-r+3,y-r, color);
            glBoxFilled(x+r-3,y-r-4,x+r,y-r, color);
        }
        glBoxFilled(x-r,y-r,x+r,y+r,color);
        for (int j=-3;j<=3;j+=6)
            glBoxFilled(x+j-1,y-2,x+j+1,y,RGB15(3,2,2));
        glBoxFilled(x-r,y-r-7,x+r,y-r-6,RGB15(5,2,2));
        glBoxFilled(x-r,y-r-7,x-r+2*r*m->hp/m->max_hp,y-r-6,RGB15(31,5,6));
    }
}
