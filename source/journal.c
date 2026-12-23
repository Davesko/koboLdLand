#include "journal.h"
#include "content.h"
#include "hall.h"
#include "land.h"
#include "regions.h"
#include "stats.h"
#include <stddef.h>

#define REACH 96 // Ennyire kell megközelíteni a helyet, 1/16 mező

// A mellékszálak feladatai. A tapasztalat a szintből számolódik (reward), a garas is, ha 0.
#define SIDE(title,story,goal,level,mob,count,x,z,squad,game,trail,garas,gift) \
    {title,story,goal,mob,count,0,x,z,garas,gift,squad,game,trail,level,NULL,NULL,{NULL,NULL},0}
#define VISIT(title,story,goal,level,x,z,gift) SIDE(title,story,goal,level,0,1,x,z,false,TASK_NONE,NULL,0,gift)
#define KILL(title,story,goal,level,mob,count,x,z,gift) SIDE(title,story,goal,level,MOB_##mob,count,x,z,false,TASK_NONE,NULL,0,gift)
// Az összeszámolt ellenfelek után az utolsó tetemet is át kell kutatni.
#define LOOT(title,story,goal,level,mob,count,game,x,z,gift) SIDE(title,story,goal,level,MOB_##mob,count+1,x,z,false,TASK_##game,NULL,0,gift)
#define PLAY(title,story,goal,level,game,x,z,gift) SIDE(title,story,goal,level,0,1,x,z,false,TASK_##game,NULL,0,gift)
#define SQUAD(title,story,goal,level,mob,count,x,z,gift) SIDE(title,story,goal,level,mob,count,x,z,true,TASK_NONE,NULL,0,gift)

// Kampó nyomai a tótól a Libatelepig.
static int16_t feathers[][2]={{44,120},{40,126},{45,133},{40,140},{44,148}};

static Quest side[LINES-1][16]={
    [LINE_ROADS-1]={
        VISIT("Volt tüzed, bazmeg","Csikk szerint a Lángoszlop csak sértett.","Nézd meg a Főtéren a Lángoszlopot.",1,69,42,0),
        VISIT("Füstös falu","A füst a házból jön. Ezt fájlalják.","Érd el a délkeleti falut.",3,76,68,0),
        VISIT("Az elhagyott bánya","A budi tizenöt lépésre van. Számold meg.","Keresd meg északon a bányát.",4,68,4,0),
        VISIT("A negyedik tárna","Fény pislákol. Vagy valaki imádkozik.","Lépj be a Harmadik Műszakba.",5,MINE_X,MINE_Z-1,GIFT_GEAR),
        VISIT("Temetésen a halott fizet","Egy sírban részletfizetés folyik.","Látogasd meg a Fizetős temetőt.",6,12,100,0),
        PLAY("Sorompó a semmiben","Kerülhetnéd. De így nem is látszik.","Fesd át a Vámsorompót!",7,PAINT,68,132,0),
        VISIT("Gyöngyvám","A révész elvesztette az iránytűjét. Kétszer.","Ússz ki a Gyöngyzátony tüzéhez.",8,108,44,GIFT_GEAR),
        VISIT("A malom árnyéka","Az erdő közepén liszt helyett fény hull.","Érd el Szarvasliget főútját.",11,104,176,GIFT_GEAR),
        KILL("Eloltani a fényt","A molyok megették a lámpás kanócát.","Győzz le 2 Lámpásmolyt.",12,LANTERN,2,104,176,GIFT_UNIQUE),
        VISIT("Ahová a füst megy","Valahova csak száll az a sok kifújt füst.","Menj át a Füstkapun az Adósnegyedben.",14,348,82,0),
        KILL("A harmadik zongora","Erről senki nem beszélt. Elvadult.","Győzz le egy Vad zongorát Túlfüstben.",16,WILD_PIANO,1,362,72,GIFT_UNIQUE),
        VISIT("Lávafürdő","Aki ásít, azt hazaküldik szégyenében.","Járj a lávatavaknál Hamuföldön.",20,164,102,0),
        KILL("Aki elnyomta","Félig szívott óriások. Bosszúsak.","Győzz le 2 Csikkgólemet a Hamutálban.",25,STUB,2,362,233,GIFT_UNIQUE),
        VISIT("Az északi lencse","A tudósok szerint a buli ma sem ér véget.","Lépj be Dértorony csillagdájába.",44,OBSERVATORY_X,OBSERVATORY_Z-1,GIFT_GEAR),
        VISIT("Befagyott flotta","A hajók tudták, hová mennek. A tél is.","Keresd meg az Utolsó Tükröt.",46,240,227,GIFT_UNIQUE),
    },
    [LINE_HUNT-1]={
        KILL("Forog az erdő","A farkasok csendet kérnek. Kissé harapnak.","Győzz le 3 Farkast.",2,WOLF,3,52,52,0),
        LOOT("Rendezetlen iratok","A csontváz aláírna, csak szétesett a keze.","4 Adós csontváz. Egyet rakj is össze!",6,BONES,4,BONES,12,100,GIFT_GEAR),
        KILL("Nehéz műszak","A helyettes is lekéste a budit.","Győzz le 2 Bányarémet.",7,MINE_BRUTE,2,68,10,0),
        LOOT("Ollótörés","A rákok idegen poggyászban pózolnak.","3 Zátonyolló. Nyisd ki a bőröndjüket!",8,REEF_CRAB,3,LOCK,108,44,0),
        KILL("Az arany hátán","A páncél alatt él a valódi bogár.","Győzz le 3 Borostyánbogarat.",15,SCARAB,3,108,240,GIFT_GEAR),
        KILL("Homokóra","A jós már megírta a jelentésedet.","Győzz le 2 Homokjóst.",17,SANDMAGE,2,108,240,GIFT_UNIQUE),
        KILL("Hamu és vas","A titán a hivatali időt sem tartja be.","Teríts le egy Kohótitánt.",21,LAVA_GIANT,1,172,52,GIFT_GEAR),
        LOOT("Csúszós üzlet","Bőrnek jó volna. Csak leég a cipész.","5 Magmakígyó. Egyet nyúzz is meg!",24,MAGMA,5,PEEL,166,203,GIFT_GEAR),
        LOOT("Túlöltözött","Negyven réteg gyolcs. Harminckét fokban.","3 Göngyölt múmia. Egyet csomagolj ki!",31,MUMMY,3,PEEL,204,404,GIFT_UNIQUE),
        LOOT("Gyomormosás","Az expedíció felszerelését valami megette.","4 Pöfeteg. Halászd ki, ami benne van!",37,PUFFER,4,SCRUB,268,380,GIFT_GEAR),
        LOOT("A fagy őre","A kapu őrének jégbe fagyott a szíve.","2 Jégőr. Az egyik szívét olvaszd ki!",44,WARDEN_ICE,2,ICE,260,52,GIFT_UNIQUE),
    },
    [LINE_SQUAD-1]={
        SQUAD("Írjátok a többihez","Közös adósság, közös élmény.","Egy társsal: 6 bármilyen szörny.",3,KILL_ANY,6,52,52,GIFT_GEAR),
        SQUAD("Létszámleépítés","A libák hárman járnak. Ti is.","Egy társsal: 6 Behajtó liba.",5,MOB_GOOSE,6,44,132,0),
        SQUAD("Csoportos vécészünet","A Bányarém társaságra vágyik.","Egy társsal: a Bányarém.",6,MOB_MINE_BRUTE,1,68,10,GIFT_GEAR),
        SQUAD("Aláírás két tanúval","A Gúnár csak pecsétre hallgat.","Egy társsal: Gúnár, Behajtóiroda.",9,MOB_GANDER,1,44,140,GIFT_UNIQUE),
        SQUAD("Bajban a szomszéd","Akit kirabolnak, az utána fizet. Néha.","Egy társsal: győztes világesemény.",12,KILL_EVENT,1,52,60,GIFT_UNIQUE),
        SQUAD("Kollektív szerződés","Az igazgató csak küldöttséggel tárgyal.","Egy társsal: Üllőkirály, Salakverem.",22,MOB_ANVIL,1,172,44,GIFT_GEAR),
        SQUAD("Közös konyha","Kettőtökből már kijön egy főfogás.","Egy társsal: Sómaró, Sókatlan.",35,MOB_BRINE,1,164,428,GIFT_GEAR),
        SQUAD("Kertbarátok köre","Hozzatok ásót. Meg sebkötözőt.","Egy társsal: Spóraanya, Spórakert.",39,MOB_MOTHER,1,284,396,GIFT_UNIQUE),
        SQUAD("Hídőrség","Ketten keljetek át a Szélhídon.","Egy társsal: 3 Dérfarkas.",44,MOB_RIMEWOLF,3,108,280,GIFT_GEAR),
        SQUAD("A vihar szeme","A villám tollat hagyott a hóban.","Egy társsal: 2 Viharsólyom.",46,MOB_THUNDERBIRD,2,108,280,GIFT_UNIQUE),
        SQUAD("Utolsó kör","A céhből eddig senki nem jött vissza.","Egy társsal: A Záróra.",50,MOB_CLOSING,1,252,278,GIFT_UNIQUE),
    },
    [LINE_VELVET-1]={
        LOOT("Férfi a gatyában","Egy vendég gatyáját megette egy nyálka.","3 Nyálka. Halászd ki a gatyát!",3,SLIME,3,SCRUB,52,108,0),
        PLAY("Csak bőgni járok","Egy vendég a Dőlt toronynál aludt el.","Lopd vissza tőle a szobakulcsot!",6,SNEAK,12,124,0),
        KILL("Csendes estét","A spóramanók az ablak alatt szerenádoznak.","Győzz le 4 Spóramanót.",7,SPORE,4,60,108,GIFT_GEAR),
        KILL("Pontos könyvelés","A Fővámos a szomorúságot is megvámolta.","Győzd le a Fővámost.",8,TOLLMAN,1,68,108,0),
        KILL("Diszkréció","A Gúnár mindent látott, és mindent leírt.","Győzd le a Gúnárt.",9,GANDER,1,44,140,GIFT_UNIQUE),
        KILL("Csendrendelet","Rudi harangja a sivatag alatt kong.","Győzd le Kongót a Visszhangaknában.",31,ECHO,1,132,364,GIFT_GEAR),
        KILL("Ezüstleves","Lili kanalát is megette a szakács.","Győzd le Sómarót a Sókatlanban.",35,BRINE,1,164,428,GIFT_UNIQUE),
        KILL("A lopott csillag","Pál lencséje a dzsungelre mutat.","Öld meg Szilánkurat a Törött Égbolton.",42,PRISM,1,244,393,GIFT_UNIQUE),
    },
    [LINE_GOOSE-1]={
        SIDE("Gá.","Gá.","Gá? (Valami tó. Talán.)",2,0,1,44,116,false,TASK_NONE,NULL,1,0),
        SIDE("Gá!","Gá, gá.","Gá... (Kövesd a tollakat?)",4,0,sizeof(feathers)/sizeof(feathers[0]),44,120,false,TASK_NONE,feathers,2,0),
        SIDE("Gá gá gá","Gá.","Gá! (Rákokra mutat. 2 darab.)",8,MOB_REEF_CRAB,2,108,44,false,TASK_NONE,NULL,3,GIFT_GEAR),
        SIDE("...","Kampó könnyezik.","(Egy sírra néz a temetőben.)",8,0,1,12,100,false,TASK_NONE,NULL,3412,GIFT_UNIQUE),
        SIDE("Gá, gá!","Kampó megtörli a szemét. Szolgálatban van.","Gá! (Segíts egy világeseményben.)",10,KILL_EVENT,1,52,60,false,TASK_NONE,NULL,4,GIFT_GEAR),
    },
};
#undef VISIT
#undef KILL
#undef PLAY

// A főszál: content/story.def
#define CHAPTER(key,title,place,low,high)
#define CHOOSE(mild,harsh)
#define VISIT(...) 0,1,0,__VA_ARGS__
#define KILL(mob,count,...) MOB_##mob,count,0,__VA_ARGS__
#define PLAY(game,...) -TASK_##game,1,0,__VA_ARGS__ // A mob helyén a játék, a journal_init teszi a helyére
#define QUEST(level,giver,taker,title,story,goal,gift,...) \
    {title,story,goal,__VA_ARGS__,0,gift,false,TASK_NONE,NULL,level,giver,taker,{NULL,NULL},0},
static Quest story[]={
#include "story.def"
};
#undef CHAPTER
#undef CHOOSE
#undef QUEST
_Static_assert(sizeof(story)/sizeof(story[0])==STAGES,"A story.def feladatainak száma a mentés része");

#define QUEST(...)
#define CHOOSE(mild,harsh)
#define CHAPTER(key,title,place,low,high) {title,place,CH_##key,low,high},
const Chapter chapters[CHAPTERS]={
#include "story.def"
};
#undef CHAPTER
#undef CHOOSE
// Minden fejezet utolsó feladatánál dönteni kell.
#define CHAPTER(key,title,place,low,high)
#define CHOOSE(mild,harsh) {mild,harsh},
static const char *const choices[CHAPTERS][2]={
#include "story.def"
};

int chapter_of(int stage)
{
    int k=CHAPTERS-1;
    while(k && stage<chapters[k].first) k--;
    return k;
}

static int chapter_end(int k) { return (k+1<CHAPTERS?chapters[k+1].first:STAGES)-1; }

bool journal_harsh(const Journal *j) { return __builtin_popcount(j->choice)>CHAPTERS/2; }

static Quest *quest_at(int line,int stage)
{
    if(line<0 || line>=LINES || stage>=(line==LINE_MAIN?STAGES:16)) return NULL;
    Quest *q=line==LINE_MAIN?&story[stage]:&side[line-1][stage];
    return q->title?q:NULL;
}

const Quest *journal_current(const Journal *j,int line)
{
    return line<0 || line>=LINES?NULL:quest_at(line,j->stage[line]);
}

// Az utat a küldetések, a harcot a szörnyek fizetik: a szint felét-felét adják.
static void reward(Quest *q,bool main)
{
    q->xp=(int)xp_to_next(q->level<LEVEL_MAX?q->level:LEVEL_MAX-1)*(main?48:22)/100;
    if(!q->garas) q->garas=main?30+q->level*10:20+q->level*8;
}

void journal_init(void)
{
    static bool ready;
    if(ready) return;
    ready=true;
    for(int k=0;k<CHAPTERS;k++)
        for(int i=0;i<2;i++) story[chapter_end(k)].options[i]=choices[k][i];
    for(int line=0;line<LINES;line++)
        for(int k=0;quest_at(line,k);k++)
        {
            Quest *q=quest_at(line,k);
            if(q->mob<0)
            {
                q->game=-q->mob;
                q->mob=0;
            }
            LAND_FIX(*q);
            if(q->mob && q->mob!=KILL_EVENT)
            {
                int x=q->x,z=q->z;
                hunting_ground(&x,&z);
                q->x=x;
                q->z=z;
            }
            reward(q,line==LINE_MAIN);
            if(line==LINE_MAIN) continue;
            // Mellékfeladat csak oda szól, ahová már el lehet jutni.
            int hall=q->mob && q->mob<KILL_EVENT?hall_index(q->mob):-1;
            q->need=hall<0?story_need(q->x,q->z):gates[HALL_GATE+2*hall].need;
        }
    for(unsigned k=0;k<sizeof(feathers)/sizeof(feathers[0]);k++)
    {
        int x,z;
        land_from_plan(feathers[k][0],feathers[k][1],&x,&z);
        feathers[k][0]=x;
        feathers[k][1]=z;
    }
}

bool journal_offered(const Journal *j,int line)
{
    const Quest *q=journal_current(j,line);
    return q && !journal_taken(j,line) && j->stage[LINE_MAIN]>=q->need;
}

const char *journal_host(const Journal *j,int line)
{
    static const char *const hosts[LINES]={"Bögre Mama","Öreg Csikk","Tiszta Vazul","Magányos Dezső","Madame Puszedli","Kampó"};
    if(line<0 || line>=LINES) return "";
    if(line==LINE_HUNT && vazul_gone(j->stage[LINE_MAIN])) return "Etelka"; // A növény vezeti tovább az ügyeket
    const Quest *q=journal_current(j,line);
    return !q || !q->giver?hosts[line]:journal_ready(j,line)?q->taker:q->giver;
}

bool journal_taken(const Journal *j,int line)
{
    return journal_current(j,line) && (j->taken>>line&1);
}

bool journal_ready(const Journal *j,int line)
{
    return journal_taken(j,line) && j->count[line]>=journal_current(j,line)->count;
}

bool journal_take(Journal *j,int line)
{
    if(!journal_offered(j,line)) return false;
    j->taken|=1<<line;
    j->count[line]=0;
    return true;
}

void journal_spot(const Journal *j,int line,int *x,int *z)
{
    const Quest *q=journal_current(j,line);
    if(!q) return;
    int step=j->count[line]<q->count?j->count[line]:q->count-1;
    *x=q->trail && journal_taken(j,line)?q->trail[step][0]:q->x;
    *z=q->trail && journal_taken(j,line)?q->trail[step][1]:q->z;
}

int journal_game(const Journal *j,int line)
{
    const Quest *q=journal_current(j,line);
    return journal_taken(j,line) && j->count[line]==q->count-1?q->game:TASK_NONE;
}

bool journal_solve(Journal *j,int line)
{
    if(!journal_game(j,line)) return false;
    ++j->count[line];
    return true;
}

void journal_update(Journal *j,int x,int z,int kill,int mates)
{
    for(int i=0;i<LINES;i++)
    {
        const Quest *q=journal_current(j,i);
        if(!journal_taken(j,i) || j->count[i]>=q->count || (q->squad && !mates) || journal_game(j,i)) continue;
        if(kill?(q->mob!=kill && (q->mob!=KILL_ANY || kill==KILL_EVENT)):q->mob!=0) continue;
        int to_x=0,to_z=0;
        journal_spot(j,i,&to_x,&to_z);
        int dx=x-to_x*16,dz=z-to_z*16;
        if(kill || dx*dx+dz*dz<=REACH*REACH) ++j->count[i];
    }
}

const Quest *journal_claim(Journal *j,int line,int option)
{
    if(!journal_ready(j,line)) return NULL;
    const Quest *q=journal_current(j,line);
    if(q->options[0])
    {
        int bit=1<<chapter_of(j->stage[line]);
        j->choice=option?j->choice|bit:j->choice&~bit;
    }
    ++j->stage[line];
    j->count[line]=0;
    j->taken&=~(1<<line);
    return q;
}
