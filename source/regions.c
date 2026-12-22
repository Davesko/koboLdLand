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
    BOAT(198,230,"Hamuföld","Fagyperem"),
    ROOM(84,28,60,"Spórakert"),
    ROOM(172,44,124,"Salakverem"),
    ROOM(276,44,188,"Dérkripta"),
    ROOM(116,68,12,"Mélyharang"),
    ROOM(180,60,44,"Tűzkereszt"),
    ROOM(268,60,76,"Holdtorony")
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
int room_center(int x) { return (x-4)/16*16+12; }
int room_gate(int x)
{
    for(int i=0;i<gate_count;i+=2)
        if(gates[i].tz==150 && gates[i].tx==room_center(x)) return i;
    return 0;
 }

enum { GREEN, COAST, FIRE, ICE, GROVE, TOWN, CAVERN, SEA, LAIR, NEST_AREA, KILN_AREA, VAULT_AREA, TIDE_AREA, CINDER_AREA, MOON_AREA };
int dungeon(int area) { return area>=NEST_AREA ? area-NEST_AREA+1 : 0; }
int habitat(int x,int z)
{
    if(z>=OUTDOOR_DEPTH) {
        switch(room_center(x)) {
            case 12: return TIDE_AREA;
            case 44: return CINDER_AREA;
            case 76: return MOON_AREA;
            case 60: return NEST_AREA;
            case 124: return KILN_AREA;
            case 188: return VAULT_AREA;
            case 220: return CAVERN;
            default: return TOWN;
        }
    }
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
        {0,0,0},
        {MOB_WOLF,MOB_SPORE,MOB_WOLF},
        {MOB_EMBER,MOB_REEF_CRAB,MOB_EMBER},
        {MOB_LYNX,MOB_SPORE,MOB_LYNX},
        {MOB_REEF_CRAB,MOB_SPORE,MOB_REEF_CRAB},
        {MOB_EMBER,MOB_LAVA_GIANT,MOB_EMBER},
        {MOB_LYNX,MOB_WARDEN_ICE,MOB_LYNX}
    };
    return groups[area][slot];
}

const char *waypoint(int x,int z,int *tx,int *tz)
{
    if(z>128) {
        if(*tz>128 && room_center(*tx)==room_center(x)) return "Helyben";
        int i=room_gate(x);
        if(*tx==gates[i].x && *tz==gates[i].z && dungeon(habitat(x,z))) {
            *tx=room_center(x);
            *tz=146;
            return "Aréna";
        }
        *tx=room_center(x);
        *tz=150;
        return "Kijárat";
    }
    const char *name="Cél";
    if(*tz>128) {
        const Passage *gate=&gates[room_gate(*tx)];
        *tx=gate->x;
        *tz=gate->z;
        name=gate->label;
    }
    // A köztes szigetekhez úszni kell.
    int ferry=-1;
    if(x<96 && *tx>=128) ferry=8;
    else if(x>=224 && *tx<200) ferry=11;
    else if(x>=128 && x<200 && *tx>=224) ferry=10;
    else if(x>=128 && x<200 && *tx<96) ferry=9;
    if(ferry<0) return name;
    *tx=gates[ferry].x;
    *tz=gates[ferry].z;
    return "Rév";
}
