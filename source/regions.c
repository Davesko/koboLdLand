#include "regions.h"
#include "content.h"
#include "world.h"
#include <stddef.h>

#define ROOM(x,z,c,name) {x,z,c,ROOM_DOOR,name},{c,ROOM_DOOR,x,z,"Kijárat"}
#define HALL(x,z,k,name) {x,z,32*(k)+12,HALL_DOOR,name},{32*(k)+12,HALL_DOOR,x,z,"Kijárat"}
#define BOAT(x,u,a,b) {x,44,u,44,b},{u,44,x,44,a}
// A sorrend számít: 8-11 a révek, 12-től kilenc csarnok, utánuk a többi szoba.
const Passage gates[]={
    ROOM(76,43,28,"Részeg Vakond"),
    ROOM(148,43,92,"Lángkohó"),
    ROOM(244,43,156,"Csillagvizsgáló"),
    ROOM(68,4,220,"Harmadik Műszak"),
    BOAT(94,134,"Zöldhon","Hamuföld"),
    BOAT(198,230,"Hamuföld","Fagyperem"),
    HALL(84,28,0,"Spórakert"),
    HALL(172,44,1,"Salakverem"),
    HALL(276,44,2,"Dérkripta"),
    HALL(116,68,3,"Mélyharang"),
    HALL(180,60,4,"Tűzkereszt"),
    HALL(268,60,5,"Holdtorony"),
    HALL(68,108,6,"Vámház"),
    HALL(44,140,7,"Behajtóiroda"),
    HALL(60,62,8,"Záróra: 2+ kobold"),
    ROOM(62,39,108,"Elöljáróság"),
    ROOM(82,37,140,"Bársony Vakondtúrás"),
    ROOM(60,49,172,"Trafik"),
    ROOM(76,51,204,"Céhház"),
    ROOM(83,49,236,"Kovács")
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
bool indoor(int z) { return z>=OUTDOOR_DEPTH; }
bool in_hall(int z) { return z>=HALL_TOP-8; }
int inner_x(int x,int z) { return in_hall(z)?x/32*32+12:(x-4)/16*16+12; }
int inner_z(int z) { return in_hall(z)?HALL_Z:ROOM_Z; }
int inner_gate(int x,int z)
{
    for(int i=0;i<gate_count;i+=2)
        if(indoor(gates[i].tz) && in_hall(gates[i].tz)==in_hall(z) && gates[i].tx==inner_x(x,z)) return i;
    return 0;
}
int hall_players(int hall) { return hall==HALL_COUNT-1?2:1; }

enum { GREEN, COAST, FIRE, ICE, GROVE, TOWN, CAVERN, SEA, LAIR, SWAMP, GRAVES, GEESE, FIRST_HALL };
int dungeon(int area) { return area>=FIRST_HALL ? area-FIRST_HALL+1 : 0; }
int habitat(int x,int z)
{
    if(in_hall(z)) {
        int k=x/32;
        return FIRST_HALL+(k<HALL_COUNT?k:HALL_COUNT-1);
    }
    if(indoor(z)) return inner_x(x,z)==220?CAVERN:TOWN;
    if(x>=52 && x<84 && z<27) return LAIR;
    if(x>=56 && x<88 && z>=32 && z<64) return TOWN; // Alsókorty
    if((x>=96 && x<128) || (x>=200 && x<224))
        return world_ground(x,z)==GROUND_WATER?SEA:COAST;
    if(world_ground(x,z)==GROUND_WATER) return SEA;
    int a=x/8,b=z/8;
    if((b==5 && (a==6 || a==11 || a==16 || a==18 || a==24 || a==28 || a==30))
        || (b==8 && (a==2 || a==9)) || (b==16 && a==8) || (b==19 && (a==2 || a==6))
        || (b==15 && a==31)) return TOWN;
    if(x>=224) return ICE;
    if(x>=128) return FIRE;
    if(a>=5 && a<=8 && b>=12 && b<=14) return SWAMP;
    if((a==1 && b==12) || (a==3 && b==18)) return GRAVES;
    if(a>=3 && a<=6 && b>=16 && b<=18) return GEESE;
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
        {MOB_SLIME,MOB_SPORE,MOB_SLIME},
        {MOB_BONES,MOB_BONES,MOB_BONES},
        {MOB_GOOSE,MOB_GOOSE,MOB_GOOSE},
    };
    return area<FIRST_HALL?groups[area][slot]:0;
}

const char *waypoint(int x,int z,int *tx,int *tz)
{
    if(indoor(z)) {
        if(indoor(*tz) && inner_gate(*tx,*tz)==inner_gate(x,z)) return "Helyben";
        *tx=inner_x(x,z);
        *tz=in_hall(z)?HALL_DOOR:ROOM_DOOR;
        return "Kijárat";
    }
    const char *name="Cél";
    if(indoor(*tz)) {
        const Passage *gate=&gates[inner_gate(*tx,*tz)];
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
