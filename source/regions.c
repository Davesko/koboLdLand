#include "regions.h"
#include "journal.h"
#include "fx.h"
#include "content.h"
#include "land.h"
#include "plan.h"
#include "shape.h"
#include "world.h"
#include <stddef.h>

#define DEEP(x,z) REALM_X+(x),REALM_THREE+(z) // Az Alvilág rajzának mezője
#define SEABED(x,z) ABYSS_X+(x),z
#define DIVE(x,z,dx,dz,name) {x,z,SEABED(dx,dz),name,PASS_CAVE,0},{SEABED(dx,dz),x,z,"Fel a partra",PASS_CAVE,0}
#define ROOM(...) ROOM_AT(__VA_ARGS__)
#define CAVE(x,z,dx,dz,name) {x,z,DEEP(dx,dz),name,PASS_CAVE,0},{DEEP(dx,dz),x,z,"Fel a napra",PASS_CAVE,0}
#define ROOM_AT(x,z,name,label) {x,z,name##_X,name##_Z,label,PASS_DOOR,0},{name##_X,name##_Z,x,z,"Kijárat",PASS_DOOR,0}
#define HALL(x,z,k,name,need) {x,z,32*(k)+12,HALL_DOOR,name,PASS_HALL,need},{32*(k)+12,HALL_DOOR,x,z,"Kijárat",PASS_DOOR,0}
// Hajó két tetszőleges part közt. Visszafelé ez is mindig jár.
#define SHIP(x,z,u,w,a,b,need) {x,z,u,w,b,PASS_FERRY,need},{u,w,x,z,a,PASS_FERRY,0}
#define BOAT(x,u,a,b,need) {x,44,u,44,b,PASS_FERRY,need},{u,44,x,44,a,PASS_FERRY,0}
// Visszafelé mindig nyitva van, hogy senki ne ragadjon odaát.
#define PORTAL(x,z,tx,tz,kind,there,need) {x,z,tx,tz,there,PASS_##kind,need},{tx,tz,x,z,"Portál haza",PASS_##kind,0}
// A sorrend számít: 8-11 a révek, 12-től tizenkét csarnok, utánuk a többi.
static const Passage drawn_gates[]={
    ROOM(76,43,TAVERN,"Részeg Vakond"),
    ROOM(148,43,FORGE,"Lángkohó"),
    ROOM(244,43,OBSERVATORY,"Csillagvizsgáló"),
    ROOM(67,4,MINE,"Harmadik Műszak"),
    BOAT(94,134,"Zöldhon","Hamuföld",CH_ASH),
    BOAT(198,230,"Hamuföld","Fagyperem",CH_ICE),
    // A csarnokok a történettel nyílnak, ott állnak, ahová a fejezetük visz (story.def)
    HALL(284,396,0,"Spórakert",CH_JUNGLE+3),
    HALL(172,44,1,"Salakverem",CH_ASH+3),
    HALL(276,44,2,"Dérkripta",CH_ICE+3),
    HALL(28,196,3,"Mélyharang",CH_NIGHT+3),
    HALL(140,196,4,"Tűzkereszt",CH_ASH+8),
    HALL(44,348,5,"Holdtorony",CH_NIGHT+8),
    HALL(68,108,6,"Vámház",6),
    HALL(44,140,7,"Behajtóiroda",8),
    HALL(252,278,8,"Záróra",STAGES-1),
    HALL(132,364,9,"Visszhangakna",CH_SAND+4),
    HALL(164,428,10,"Sókatlan",CH_SAND+8),
    HALL(244,393,11,"Törött Égbolt",CH_JUNGLE+8),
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
    PORTAL(44,85,348,82,SMOKE,"Füstkapu",CH_NIGHT),
    PORTAL(52,242,451,34,SMOKE,"Füstkapu",CH_NIGHT),
    PORTAL(168,234,348,242,EMBER,"Parázskapu",CH_ASH),
    PORTAL(240,226,451,202,EMBER,"Parázskapu",CH_ASH),
    // Alsókorty többi háza
    ROOM(72,37,TAILOR,"Szabó"),
    ROOM(59,37,BOWYER,"Íjász"),
    ROOM(89,51,MAGIC,"Varázsbolt"),
    ROOM(78,62,BAKERY,"Pékség"),
    ROOM(65,56,JEWELER,"Ékszerész"),
    ROOM(72,62,FLAT,"Lakóház"),
    ROOM(62,76,SQUAT,"Foglalt ház"),
    ROOM(73,67,BATH,"Gőzfürdő"),
    // Üstváros, Dértorony, Dérfalva és a sötét tájak
    ROOM(140,55,FIRE_TEMPLE,"Izzó templom"),
    ROOM(139,42,FIRE_SMITH,"Kovács"),
    ROOM(156,38,FIRE_INN,"Megégett Macska"),
    ROOM(157,42,FIRE_GOODS,"Vegyesbolt"),
    ROOM(248,55,ICE_TEMPLE,"Csendtemplom"),
    ROOM(236,38,ICE_SMITH,"Kovács"),
    ROOM(251,38,ICE_INN,"Lefagyott Farok"),
    ROOM(251,50,FURRIER,"Szűcs"),
    ROOM(244,121,HUT,"Vegyesbolt"),
    ROOM(58,230,WITCH,"Banyabolt"),
    ROOM(59,243,CRYPT,"Kripta"),
    ROOM(181,233,LAVA_SMITH,"Lávakovács"),
    // Az Aranyerdő, a Szomjas-sivatag és a Pöfetegdzsungel
    ROOM(60,363,GOLD_INN,"Részeg Mókus"),
    ROOM(39,380,GOLD_BOWS,"Íjász"),
    ROOM(42,365,OLD_TREE,"Az Ősfa odva"),
    ROOM(61,380,GOLD_SMITH,"Kovács"),
    ROOM(184,366,PALACE,"Szultáni palota"),
    ROOM(153,366,SAND_SMITH,"Kovács"),
    ROOM(184,385,SAND_TEMPLE,"Szomjúság temploma"),
    ROOM(155,383,BAZAAR,"Nagybazár"),
    ROOM(164,366,SAND_INN,"Száraz Torok"),
    ROOM(212,430,PYRAMID,"Hordópiramis"),
    ROOM(252,420,LOST_TEMPLE,"Elfelejtett templom"),
    ROOM(261,449,JUNGLE_SHOP,"Gombaboltos"),
    ROOM(340,70,SMOKE_SHOP,"Emlékbolt"),
    ROOM(354,231,EMBER_SHOP,"Hamubolt"),
    ROOM(DEEP(72,74),DEEP_INN,"Csepegő Csap"),
    ROOM(DEEP(91,74),DEEP_SMITH,"Kovács"),
    ROOM(59,55,BELLS,"Harangöntöde"),
    ROOM(72,56,SALTS,"Sópároló"),
    ROOM(82,56,PRISMS,"Prizmaműhely"),
    ROOM(78,67,DEN,"Kobold-odú"), // A csizmaház
    // Barlangszájak: az Alvilágon át minden földrész össze van kötve
    CAVE(11,109,24,18,"Mohás torok"),
    CAVE(59,293,24,120,"Csontos torok"),
    CAVE(179,293,80,118,"Forró torok"),
    CAVE(275,269,136,18,"Jeges torok"),
    CAVE(27,429,28,158,"Avartorok"),
    CAVE(131,477,84,158,"Homoktorok"),
    CAVE(283,477,134,158,"Indatorok"),
    // Tavi és tengeri szigetek barlangjai a Tengerfenékre
    DIVE(35,173,24,20,"Holdtavi örvény"),
    DIVE(35,477,24,150,"Aranytavi örvény"),
    DIVE(155,485,72,152,"Sivatagi kút"),
    DIVE(299,365,120,150,"Gombaöböl"),
    SHIP(132,332,228,332,"Szomjas-sivatag","Pöfetegdzsungel",CH_JUNGLE),
    SHIP(228,468,228,84,"Pöfetegdzsungel","Fagyperem",CH_ICE),
    ROOM(77,38,GOLDBUTT,"Arany Csikk Kaszinó"),
};
const int gate_count=sizeof(drawn_gates)/sizeof(drawn_gates[0]);
static Passage real_gates[sizeof(drawn_gates)/sizeof(drawn_gates[0])];
const Passage *const gates=real_gates;
PlanSpot plan_gates[sizeof(drawn_gates)/sizeof(drawn_gates[0])];
const int plan_gate_count=sizeof(drawn_gates)/sizeof(drawn_gates[0]);

static const Settlement drawn_settlements[]={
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
    {32,352,40,40,"Aranyág"},
    {144,352,56,40,"Szárazkút"},
    {256,440,24,24,"Pöfetegfalva"},
    {REALM_X+64,REALM_THREE+56,40,40,"Cseppfalva"},
    {80,112,24,24,"Zsebváros"}, // A három család közös városa
};
const int settlement_count=sizeof(drawn_settlements)/sizeof(drawn_settlements[0]);
static Settlement real_settlements[sizeof(drawn_settlements)/sizeof(drawn_settlements[0])];
const Settlement *const settlements=real_settlements;

int boss_home_x,boss_home_y;

void regions_init(void)
{
    // A belső helyek már a világ mezőin vannak, a kültériek a tervrajzén.
    for(int i=0;i<gate_count;i++)
        plan_gates[i]=(PlanSpot){drawn_gates[i].x,drawn_gates[i].z};
    plan_init();
    land_init();
    for(int i=0;i<gate_count;i++) {
        real_gates[i]=drawn_gates[i];
        LAND_FIX(real_gates[i]);
        land_from_plan(drawn_gates[i].tx,drawn_gates[i].tz,&real_gates[i].tx,&real_gates[i].tz);
    }
    int x,z;
    land_from_plan(68,10,&x,&z);
    boss_home_x=x*16;
    boss_home_y=z*16;
    for(int i=0;i<settlement_count;i++) {
        real_settlements[i]=drawn_settlements[i];
        LAND_FIX(real_settlements[i]);
        real_settlements[i].w*=2;
        real_settlements[i].h*=2;
    }
}

const Settlement *settlement_at(int x,int z)
{
    for(int i=0;i<settlement_count;i++)
        if((unsigned)(x-settlements[i].x)<(unsigned)settlements[i].w &&
           (unsigned)(z-settlements[i].z)<(unsigned)settlements[i].h) return &settlements[i];
    return NULL;
}

void hunting_ground(int *x,int *z)
{
    if(settlement_at(*x,*z)==&settlements[0]) *x=settlements[0].x-18;
}

const Passage *near_gate(int x,int z)
{
    // Képkockánként többen is ugyanarra a mezőre kérdeznek rá.
    static int last_x=-1,last_z=-1;
    static const Passage *last;
    if(x==last_x && z==last_z) return last;
    last_x=x;
    last_z=z;
    last=NULL;
    for(int i=0;i<gate_count && !last;i++)
    {
        int dx=gates[i].x-x,dz=gates[i].z-z;
        if(dx*dx+dz*dz<=4) last=&gates[i];
    }
    return last;
}
bool indoor(int z) { return z>=OUTDOOR_DEPTH; }
bool in_hall(int z) { return z>=HALL_TOP-8; }
int inner_x(int x) { return x/32*32+12; }

int room_index(int x,int z)
{
    if(!indoor(z) || in_hall(z)) return -1;
    int k=x/32+(z<ROOM_TOP?0:(z-ROOM_TOP)/32)*ROOMS_ACROSS;
    return x<0?0:k<ROOM_COUNT?k:ROOM_COUNT-1;
}

static int plan_realm(int x,int z)
{
    if(x<HOME_WIDTH) return REALM_HOME;
    if(x>=REALM_X+REALM_WIDTH) return REALM_ABYSS;
    return z<(REALM_DEPTH+REALM_TWO)/2?REALM_SMOKE:z<REALM_THREE-8?REALM_EMBER:REALM_DEEP;
}
// A világok közt nyílt tenger van, itt nem kell a pontos átváltás.
static int layout_realm(int px,int pz)
{
    if(px<SMOKE_CX*8) return REALM_HOME;
    if(px>=ABYSS_CX*8) return REALM_ABYSS;
    return pz<EMBER_CZ*8?REALM_SMOKE:pz<DEEP_CZ*8?REALM_EMBER:REALM_DEEP;
}
int realm(int x,int z) { return indoor(z)?REALM_HOME:layout_realm(x*2/9,z*2/9); }

int continent(int x,int z)
{
    int px,pz;
    if(indoor(z) || realm(x,z)) return 0;
    land_to_layout(x,z,&px,&pz);
    const PlanBlock *b=plan_block(px>>3,pz>>3);
    if(b && b->x>=248 && b->x<296 && b->z>=160 && b->z<400) return 0; // A köztes szigetek
    return shape_continent(plan_land(px>>3,pz>>3));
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
        k=room_index(x,z);
        return (Area){ROOM_LEFT(k),ROOM_NORTH(k),rooms[k][0],rooms[k][1]};
    }
    Area plan=plan_area_at(x*2/9,z*2/9);
    return (Area){plan.x*9/2,plan.z*9/2,plan.w*9/2,plan.h*9/2};
}

Area plan_area_at(int x,int z)
{
    if(z>=PLAN_DEPTH) {
        Area in=area_at(x,z-PLAN_DEPTH+OUTDOOR_DEPTH);
        in.z-=OUTDOOR_DEPTH-PLAN_DEPTH;
        return in;
    }
    switch(layout_realm(x,z)) {
        case REALM_ABYSS: return (Area){ABYSS_CX*8,0,160,ABYSS_DEPTH};
        case REALM_DEEP: return (Area){DEEP_CX*8,DEEP_CZ*8,160,PLAN_DEPTH-DEEP_CZ*8};
        case REALM_SMOKE: return (Area){SMOKE_CX*8,0,160,EMBER_CZ*8};
        case REALM_EMBER: return (Area){SMOKE_CX*8,EMBER_CZ*8,160,(DEEP_CZ-EMBER_CZ)*8};
        default: return (Area){0,0,SMOKE_CX*8,PLAN_DEPTH};
    }
}

int inner_gate(int x,int z)
{
    for(int i=0;i<gate_count;i+=2)
        if(indoor(gates[i].tz) && room_index(gates[i].tx,gates[i].tz)==room_index(x,z)
           && gates[i].tx/32==x/32) return i;
    return 0;
}
int dungeon(int area) { return area>=FIRST_HALL ? area-FIRST_HALL+1 : 0; }
static int island_at(int x,int z)
{
    if(x>=88 && x<120 && z>=160 && z<192) return HARTWOOD;
    if(x>=96 && x<120 && z>=224 && z<256) return AMBER;
    if(x>=96 && x<120 && z>=264 && z<296) return STORMPEAK;
    return -1;
}

int habitat(int x,int z)
{
    if(in_hall(z)) {
        int k=x/32;
        return FIRST_HALL+(k<HALL_COUNT?k:HALL_COUNT-1);
    }
    if(indoor(z)) return room_index(x,z)==ROOM_MINE?CAVERN:TOWN;
    GroundId ground=world_ground(x,z);
    bool town=settlement_at(x,z);
    land_to_plan(x,z,&x,&z);
    if(x>=58 && x<78 && z<18) return LAIR;
    if(town) return TOWN; // A főváros rétje is védett: a falak közt nincs szörny
    if(plan_realm(x,z)==REALM_ABYSS) return ABYSS;
    if(plan_realm(x,z)==REALM_DEEP) return ground==GROUND_WATER?SEA:DEPTHS;
    if(plan_realm(x,z)) return ground==GROUND_WATER?SEA:plan_realm(x,z)==REALM_SMOKE?DREAM:ASHTRAY;
    if(ground==GROUND_WATER) return SEA;
    int island=island_at(x,z);
    if(island>=0) return island;
    if(z>=FAR_SOUTH) return x<104?GOLDWOOD:x<222?DESERT:JUNGLE;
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
int story_need(int x,int z)
{
    if(indoor(z)) {
        const Passage *gate=&gates[inner_gate(x,z)];
        int need=story_need(gate->x,gate->z);
        return need>gate->need?need:gate->need;
    }
    land_to_plan(x,z,&x,&z);
    switch(plan_realm(x,z))
    {
        case REALM_SMOKE: return CH_NIGHT;
        case REALM_EMBER: return CH_ASH;
        case REALM_DEEP: return CH_SAND;
        case REALM_ABYSS: return CH_JUNGLE;
        default: break;
    }
    int isle=island_at(x,z);
    if(isle>=0) return isle==STORMPEAK?CH_ICE:CH_NIGHT;
    if(z>=FAR_SOUTH) return x<104?CH_NIGHT:x<222?CH_SAND:CH_JUNGLE;
    if(z>=SOUTH) return x<112?CH_NIGHT:x<214?CH_ASH:CH_ICE;
    return x<124?0:x<214?CH_ASH:CH_ICE;
}

int mood(int x,int z)
{
    const Chunk *chunk=world_chunk(x>>3,z>>3);
    if(chunk) return chunk->mood;
    int k=room_index(x,z);
    if(indoor(z)) return in_hall(z) || k==ROOM_MINE || k==ROOM_SEWER || k==ROOM_CRYPT || k==ROOM_PYRAMID?MOOD_CAVE:MOOD_ROOM;
    land_to_plan(x,z,&x,&z);
    int far=plan_realm(x,z);
    if(far) return far==REALM_SMOKE?MOOD_SMOKE:far==REALM_EMBER?MOOD_ASHTRAY:far==REALM_DEEP?MOOD_DEEP:MOOD_ABYSS;
    switch(island_at(x,z))
    {
        case HARTWOOD: return MOOD_GOLD;
        case AMBER: return MOOD_DESERT;
        case STORMPEAK: return MOOD_ICE;
    }
    if(z>=FAR_SOUTH) return x<104?MOOD_GOLD:x<222?MOOD_DESERT:MOOD_JUNGLE;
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
    // Kontinensek közt hajó visz, legfeljebb egy átszállással. A szigetekhez úszni kell.
    int from=continent(x,z),to=continent(*tx,*tz),best=1<<30,ship=-1;
    if(!from || !to || from==to) return name;
    int allowed=story_need(*tx,*tz)>story_need(x,z)?story_need(*tx,*tz):story_need(x,z);
    for(int i=0;i<gate_count;i++) {
        const Passage *g=&gates[i];
        if(g->kind!=PASS_FERRY || continent(g->x,g->z)!=from || g->need>allowed) continue;
        int far=fx_length(g->x-x,g->z-z),rest=1<<29;
        if(continent(g->tx,g->tz)==to) rest=fx_length(g->tx-*tx,g->tz-*tz);
        else for(int k=0;k<gate_count;k++) {
            const Passage *n=&gates[k];
            if(n->kind!=PASS_FERRY || continent(n->x,n->z)!=continent(g->tx,g->tz) || continent(n->tx,n->tz)!=to || n->need>allowed) continue;
            int way=fx_length(n->x-g->tx,n->z-g->tz)+fx_length(n->tx-*tx,n->tz-*tz);
            if(way<rest) rest=way;
        }
        if(rest<1<<29 && far+rest<best) { best=far+rest; ship=i; }
    }
    if(ship<0) return name;
    *tx=gates[ship].x;
    *tz=gates[ship].z;
    return "Rév";
}
