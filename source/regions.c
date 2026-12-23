#include "regions.h"
#include "content.h"
#include "world.h"
#include <stddef.h>

#define ROOM(x,z,name,label) {x,z,name##_X,name##_Z,label,PASS_DOOR,0},{name##_X,name##_Z,x,z,"Kijárat",PASS_DOOR,0}
#define HALL(x,z,k,name) {x,z,32*(k)+12,HALL_DOOR,name,PASS_HALL,0},{32*(k)+12,HALL_DOOR,x,z,"Kijárat",PASS_DOOR,0}
#define BOAT(x,u,a,b,need) {x,44,u,44,b,PASS_FERRY,need},{u,44,x,44,a,PASS_FERRY,0}
// Visszafelé mindig nyitva van, hogy senki ne ragadjon odaát.
#define PORTAL(x,z,tx,tz,kind,there,need) {x,z,tx,tz,there,PASS_##kind,need},{tx,tz,x,z,"Portál haza",PASS_##kind,0}
// A sorrend számít: 8-11 a révek, 12-től kilenc csarnok, utánuk a többi.
const Passage gates[]={
    ROOM(76,43,TAVERN,"Részeg Vakond"),
    ROOM(148,43,FORGE,"Lángkohó"),
    ROOM(244,43,OBSERVATORY,"Csillagvizsgáló"),
    ROOM(68,4,MINE,"Harmadik Műszak"),
    BOAT(94,134,"Zöldhon","Hamuföld",4),
    BOAT(198,230,"Hamuföld","Fagyperem",8),
    HALL(84,28,0,"Spórakert"),
    HALL(172,44,1,"Salakverem"),
    HALL(276,44,2,"Dérkripta"),
    HALL(116,68,3,"Mélyharang"),
    HALL(180,60,4,"Tűzkereszt"),
    HALL(268,60,5,"Holdtorony"),
    HALL(68,108,6,"Vámház"),
    HALL(44,140,7,"Behajtóiroda"),
    HALL(60,62,8,"Záróra: 2+ kobold"),
    ROOM(62,39,OFFICE,"Elöljáróság"),
    ROOM(82,37,VELVET,"Bársony Vakondtúrás"),
    ROOM(60,49,TOBACCO,"Trafik"),
    ROOM(76,51,GUILD,"Céhház"),
    ROOM(83,49,SMITHY,"Kovács"),
    ROOM(76,83,CATHEDRAL,"Lánghajlék"),
    ROOM(155,51,CASINO,"Piros Kaszinó"),
    ROOM(90,79,ARCHIVE,"Adósságlevéltár"),
    ROOM(61,91,SEWER,"Csatorna"),
    ROOM(250,115,BALLROOM,"Táncterem"),
    ROOM(91,54,SHIPBAR,"Süllyedt Bögre"),
    PORTAL(44,85,348,82,SMOKE,"Füstkapu",5),
    PORTAL(52,242,451,34,SMOKE,"Füstkapu",5),
    PORTAL(168,234,348,242,EMBER,"Parázskapu",11),
    PORTAL(240,226,451,202,EMBER,"Parázskapu",11),
};
const int gate_count=sizeof(gates)/sizeof(gates[0]);

const Settlement settlements[]={
    {40,32,64,64,"Alsókorty"},
    {136,32,24,24,"Üstváros"},
    {232,32,24,24,"Dértorony"},
    {240,104,24,24,"Dérfalva"},
    {40,224,24,24,"Lidércfalva"},
    {152,216,32,32,"Vulkánszáj"},
    {232,216,16,16,"Utolsó Tükör"},
    {336,64,24,24,"Utolsó Slukk"},
    {440,24,16,16,"Szürke Rév"},
    {336,224,24,24,"Csikkperem"},
    {440,192,16,16,"Kialudt Kapu"},
};
const int settlement_count=sizeof(settlements)/sizeof(settlements[0]);

const Settlement *settlement_at(int x,int z)
{
    for(int i=0;i<settlement_count;i++)
        if((unsigned)(x-settlements[i].x)<(unsigned)settlements[i].w &&
           (unsigned)(z-settlements[i].z)<(unsigned)settlements[i].h) return &settlements[i];
    return NULL;
}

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
int inner_x(int x) { return x/32*32+12; }

int realm(int x,int z)
{
    if(indoor(z) || x<HOME_WIDTH) return REALM_HOME;
    return z<(REALM_DEPTH+REALM_TWO)/2?REALM_SMOKE:REALM_EMBER;
}

Area area_at(int x,int z)
{
    #define SIZE(name,w,h) {w,h},
    static const uint8_t rooms[][2]={ROOM_LIST(SIZE)};
    #undef SIZE
    int k=x<0?0:x/32;
    if(in_hall(z)) {
        if(k>=HALL_COUNT) k=HALL_COUNT-1;
        return (Area){32*k,HALL_TOP,24,24};
    }
    if(indoor(z)) {
        if(k>=ROOM_COUNT) k=ROOM_COUNT-1;
        return (Area){32*k,ROOM_TOP,rooms[k][0],rooms[k][1]};
    }
    int r=realm(x,z);
    if(r) return (Area){REALM_X,r==REALM_SMOKE?0:REALM_TWO,REGION_WIDTH-REALM_X,REALM_DEPTH};
    return (Area){0,0,HOME_WIDTH,OUTDOOR_DEPTH};
}

int inner_gate(int x,int z)
{
    for(int i=0;i<gate_count;i+=2)
        if(indoor(gates[i].tz) && in_hall(gates[i].tz)==in_hall(z) && gates[i].tx/32==x/32) return i;
    return 0;
}
int hall_players(int hall) { return hall==HALL_COUNT-1?2:1; }

enum { GREEN, COAST, FIRE, ICE, GROVE, TOWN, CAVERN, SEA, LAIR, SWAMP, GRAVES, GEESE,
       DARKWOOD, LAVAFIELD, BLACK_ICE, DREAM, ASHTRAY, FIRST_HALL };
#define SOUTH 176 // Innen délre kezdődnek a sötét tájak
int dungeon(int area) { return area>=FIRST_HALL ? area-FIRST_HALL+1 : 0; }
int habitat(int x,int z)
{
    if(in_hall(z)) {
        int k=x/32;
        return FIRST_HALL+(k<HALL_COUNT?k:HALL_COUNT-1);
    }
    if(indoor(z)) return x/32==ROOM_MINE?CAVERN:TOWN;
    if(x>=52 && x<84 && z<27) return LAIR;
    GroundId ground=world_ground(x,z);
    // A főváros keretének sarkában még rét van, a tábort kivéve.
    bool meadow=x>=40 && x<56 && z>=32 && z<64 && !(x>=48 && z>=40 && z<48);
    if(settlement_at(x,z) && !meadow) return TOWN;
    if(realm(x,z)) return ground==GROUND_WATER?SEA:realm(x,z)==REALM_SMOKE?DREAM:ASHTRAY;
    if(ground==GROUND_WATER) return SEA;
    if(z>=SOUTH) return x<112?DARKWOOD:x<216?LAVAFIELD:BLACK_ICE;
    if((x>=96 && x<128) || (x>=200 && x<224)) return COAST;
    int a=x/8,b=z/8;
    if((b==5 && (a==16 || a==24 || a==28)) || (b==8 && a==2) || (b==16 && a==8)
        || (b==19 && (a==2 || a==6))) return TOWN;
    if(x>=224) return ICE;
    if(x>=128) return FIRE;
    if(a>=5 && a<=8 && b>=12 && b<=14) return SWAMP;
    if((a==1 && b==12) || (a==3 && b==18)) return GRAVES;
    if(a>=3 && a<=6 && b>=16 && b<=18) return GEESE;
    if(ground==GROUND_MOSS) return GROVE;
    return GREEN;
}
bool sanctuary(int area) { return area==TOWN || area==SEA || area==LAIR; }
int resident(int area,int slot)
{
    static const uint8_t groups[FIRST_HALL][3]={
        [GREEN]={MOB_SLIME,MOB_WOLF,MOB_SLIME},
        [COAST]={MOB_REEF_CRAB,MOB_SPORE,MOB_REEF_CRAB},
        [FIRE]={MOB_EMBER,MOB_EMBER,MOB_LAVA_GIANT},
        [ICE]={MOB_LYNX,MOB_LYNX,MOB_WARDEN_ICE},
        [GROVE]={MOB_SLIME,MOB_SPORE,MOB_SPORE},
        [CAVERN]={MOB_SPORE,MOB_EMBER,MOB_EMBER},
        [SWAMP]={MOB_SLIME,MOB_SPORE,MOB_SLIME},
        [GRAVES]={MOB_BONES,MOB_BONES,MOB_BONES},
        [GEESE]={MOB_GOOSE,MOB_GOOSE,MOB_GOOSE},
        [DARKWOOD]={MOB_SHADE,MOB_WOLF,MOB_SHADE},
        [LAVAFIELD]={MOB_MAGMA,MOB_EMBER,MOB_MAGMA},
        [BLACK_ICE]={MOB_FROST,MOB_BONES,MOB_FROST},
        [DREAM]={MOB_WISP,MOB_WISP,MOB_WILD_PIANO},
        [ASHTRAY]={MOB_MAGMA,MOB_STUB,MOB_EMBER},
    };
    return area<FIRST_HALL?groups[area][slot]:0;
}

int story_need(int x,int z)
{
    if(indoor(z)) {
        const Passage *gate=&gates[inner_gate(x,z)];
        int need=story_need(gate->x,gate->z);
        return need>gate->need?need:gate->need;
    }
    if(realm(x,z)) return realm(x,z)==REALM_SMOKE?5:11;
    if(z>=SOUTH) return x<112?4:x<214?7:9;
    return x<124?0:x<214?4:8;
}

int mood(int x,int z)
{
    if(indoor(z)) return in_hall(z) || x/32==ROOM_MINE || x/32==ROOM_SEWER?MOOD_CAVE:MOOD_ROOM;
    if(realm(x,z)) return realm(x,z)==REALM_SMOKE?MOOD_SMOKE:MOOD_ASHTRAY;
    if(z>=SOUTH) return x<112?MOOD_NIGHT:x<216?MOOD_LAVA:MOOD_BLACK;
    return x>=224?MOOD_ICE:x>=128 && x<200?MOOD_FIRE:MOOD_CLEAR;
}

const char *waypoint(int x,int z,int *tx,int *tz)
{
    if(indoor(z)) {
        if(indoor(*tz) && inner_gate(*tx,*tz)==inner_gate(x,z)) return "Helyben";
        const Passage *door=&gates[inner_gate(x,z)+1];
        *tx=door->x;
        *tz=door->z;
        return "Kijárat";
    }
    const char *name="Cél";
    if(indoor(*tz)) {
        const Passage *gate=&gates[inner_gate(*tx,*tz)];
        *tx=gate->x;
        *tz=gate->z;
        name=gate->label;
    }
    if(realm(x,z)!=realm(*tx,*tz)) {
        // A legközelebbi portál, ami arra visz. Két idegen világ közt hazafelé.
        int from=realm(x,z),to=from?REALM_HOME:realm(*tx,*tz),best=1<<30;
        const Passage *found=NULL;
        for(int i=0;i<gate_count;i++) {
            const Passage *g=&gates[i];
            if(indoor(g->z) || indoor(g->tz) || realm(g->x,g->z)!=from || realm(g->tx,g->tz)!=to) continue;
            // Hazafelé az számít, melyik ér ki közelebb a célhoz.
            int dx=from?g->tx-*tx:g->x-x,dz=from?g->tz-*tz:g->z-z;
            if(dx*dx+dz*dz<best) { best=dx*dx+dz*dz; found=g; }
        }
        if(!found) return name;
        *tx=found->x;
        *tz=found->z;
        name=found->label;
        if(from) return name;
    }
    if(realm(x,z)) return name;
    // A köztes szigetekhez úszni kell.
    int ferry=-1;
    if(x<106 && *tx>=128) ferry=8;
    else if(x>=224 && *tx<200) ferry=11;
    else if(x>=128 && x<200 && *tx>=224) ferry=10;
    else if(x>=128 && x<200 && *tx<106) ferry=9;
    if(ferry<0) return name;
    *tx=gates[ferry].x;
    *tz=gates[ferry].z;
    return "Rév";
}
