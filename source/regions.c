#include "regions.h"
#include "content.h"
#include "world.h"
#include <stddef.h>

#define ROOM(x,z,c,name) {x,z,c,150,name},{c,150,x,z,"Kijárat"}
#define BOAT(x,u,a,b) {x,44,u,44,b},{u,44,x,44,a}
const Passage gates[]={
    ROOM(76,43,28,"Részeg Vakond"),
    ROOM(148,43,92,"Lángkohó"),
    ROOM(244,43,156,"Csillagvizsgáló"),
    ROOM(68,4,220,"Harmadik Műszak"),
    BOAT(94,134,"Zöldhon","Hamuföld"),
    BOAT(198,230,"Hamuföld","Fagyperem")
};
const int gate_count=sizeof(gates)/sizeof(gates[0]);

const Passage *near_gate(int x,int z)
{
    for(int i=0;i<gate_count;i++)
    {
        int dx=gates[i].x-x,dz=gates[i].z-z;
        if(dx*dx+dz*dz<=4) return &gates[i];
    }
    return NULL;
}
int room_center(int x) { return x/64*64+28; }

enum { GREEN, COAST, FIRE, ICE, GROVE, TOWN, CAVERN, SEA, LAIR };
int habitat(int x,int z)
{
    if(z>=OUTDOOR_DEPTH) return x>=192?CAVERN:TOWN;
    // A Bányarém harctere a bánya előtt: ide más ellenfél nem jön.
    if(x>=52 && x<84 && z<27) return LAIR;
    if((x>=96 && x<128) || (x>=200 && x<224))
        return world_ground(x,z)==GROUND_WATER?SEA:COAST;
    if(world_ground(x,z)==GROUND_WATER) return SEA;
    int a=x/8,b=z/8;
    if((b==5 && (a==9 || a==11 || a==16 || a==18 || a==24 || a==28 || a==30))
        || (b==8 && (a==2 || a==9)) || (a==9 && b==6)) return TOWN;
    if(x>=224) return ICE;
    if(x>=128) return FIRE;
    if(world_ground(x,z)==GROUND_MOSS) return GROVE;
    return GREEN;
}
bool sanctuary(int area) { return area==TOWN || area==SEA || area==LAIR; }
int resident(int area,int slot)
{
    static const int groups[][3]={
        {MOB_SLIME,MOB_WOLF,MOB_SLIME},
        {MOB_REEF_CRAB,MOB_SPORE,MOB_REEF_CRAB},
        {MOB_EMBER,MOB_EMBER,MOB_LAVA_GIANT},
        {MOB_LYNX,MOB_LYNX,MOB_WARDEN_ICE},
        {MOB_SLIME,MOB_SPORE,MOB_SPORE},
        {0,0,0},
        {MOB_SPORE,MOB_EMBER,MOB_EMBER},
        {0,0,0},
        {0,0,0}
    };
    return groups[area][slot];
}
