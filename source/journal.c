#include "journal.h"
#include "content.h"
#include "land.h"
#include "regions.h"
#include <stddef.h>

#define REACH 96 // Ennyire kell megközelíteni a helyet, 1/16 mező

// A térképi célok mezőben, a hálózati pozíciók 1/16 mezőben vannak.
#define VISIT(title,story,goal,x,z,xp,garas,gift) {title,story,goal,0,1,xp,x,z,garas,gift,false,TASK_NONE,NULL}
#define KILL(title,story,goal,mob,count,x,z,xp,garas,gift) {title,story,goal,MOB_##mob,count,xp,x,z,garas,gift,false,TASK_NONE,NULL}
// Az összeszámolt ellenfelek után az utolsó tetemet át is kell kutatni.
#define LOOT(title,story,goal,mob,count,game,x,z,xp,garas,gift) {title,story,goal,MOB_##mob,count+1,xp,x,z,garas,gift,false,TASK_##game,NULL}
#define PLAY(title,story,goal,game,x,z,xp,garas,gift) {title,story,goal,0,1,xp,x,z,garas,gift,false,TASK_##game,NULL}
#define TRAIL(title,story,goal,trail,xp,garas,gift) {title,story,goal,0,sizeof(trail)/sizeof(trail[0]),xp,44,120,garas,gift,false,TASK_NONE,trail}
#define SQUAD(title,story,goal,mob,count,x,z,xp,garas,gift) {title,story,goal,mob,count,xp,x,z,garas,gift,true,TASK_NONE,NULL}

// Kampó nyomai a tótól a Libatelepig.
static int16_t feathers[][2]={{44,120},{40,126},{45,133},{40,140},{44,148}};

static Quest quests[LINES][STAGES]={
    [LINE_MAIN]={
        VISIT("A kurva nagy számla","Két zongora is rajta van. Hárman tolták.","Menj a tábor tüzéhez.",52,44,120,20,0),
        KILL("A hányás vámot szed","A buli maradéka útlevelet kér a réten.","Győzz le 3 Nyálkát.",SLIME,3,52,52,420,40,GIFT_GEAR),
        KILL("Gá","A libák a számlát jöttek behajtani.","Zavarj el 5 Behajtó libát.",GOOSE,5,44,132,600,60,0),
        KILL("Kilenc nap","A szilánkot egy bányász nyelte le.","Győzd le a Bányarémet.",MINE_BRUTE,1,68,10,900,120,GIFT_UNIQUE),
        KILL("Egyenruhája van","A Fővámos a levegőre is kivetett vámot.","Győzd le a Fővámost a Vámházban.",TOLLMAN,1,68,108,1500,150,GIFT_GEAR),
        // Innen nyitva a Füstkapu. A nyíló tájak: regions.c, story_need.
        VISIT("Ahová a füst megy","Valahova csak száll az a sok kifújt füst.","Menj át a Füstkapun az Adósnegyedben.",348,82,1000,100,0),
        KILL("A harmadik zongora","Erről senki nem beszélt. Elvadult.","Győzz le egy Vad zongorát Túlfüstben.",WILD_PIANO,1,362,72,1900,160,GIFT_UNIQUE),
        VISIT("Vasba zárt láng","A hamu alatt még lélegzik a kohó.","Keresd fel az üstvárosi kohót.",FORGE_X,FORGE_Z-1,850,80,0),
        VISIT("Az északi lencse","A tudósok szerint a buli ma sem ér véget.","Lépj be Dértorony csillagdájába.",OBSERVATORY_X,OBSERVATORY_Z-1,1300,80,GIFT_GEAR),
        KILL("Még egyszer a refrént","Kilenc napja ugyanaz a szám szól.","Hallgattasd el a Dérkántort.",CANTOR,1,276,44,3100,200,GIFT_GEAR),
        KILL("A második hold","Egy hold elég volt. Ez meg eszik is.","Öld meg a Holdfalót.",MOON,1,268,60,4400,300,GIFT_UNIQUE),
        // Innen nyitva a Parázskapu
        VISIT("A világ hamutálja","Valaki elnyomott egy istent. Nézd meg, hol.","Menj át a Parázskapun a Vulkánszájban.",348,242,2600,200,GIFT_GEAR),
        KILL("Aki elnyomta","Félig szívott óriások. Bosszúsak.","Győzz le 2 Csikkgólemet a Hamutálban.",STUB,2,362,233,5200,350,GIFT_UNIQUE),
        KILL("Az a csúnya szó","Mama elsápadt. A kecske kiment.","Győzd le A Zárórát.",CLOSING,1,60,62,9000,912,GIFT_UNIQUE),
    },
    [LINE_ROADS]={
        VISIT("Volt tüzed, bazmeg","Csikk szerint a Lángoszlop csak sértett.","Nézd meg a Főtéren a Lángoszlopot.",69,42,150,15,0),
        VISIT("Füstös falu","A füst a házból jön. Ezt fájlalják.","Érd el a délkeleti falut.",76,68,400,30,0),
        VISIT("Az elhagyott bánya","A budi tizenöt lépésre van. Számold meg.","Keresd meg északon a bányát.",68,4,800,40,0),
        VISIT("A negyedik tárna","Fény pislákol. Vagy valaki imádkozik.","Lépj be a Harmadik Műszakba.",MINE_X,MINE_Z-1,450,40,GIFT_GEAR),
        VISIT("Temetésen a halott fizet","Egy sírban részletfizetés folyik.","Látogasd meg a Fizetős temetőt.",12,100,700,50,0),
        PLAY("Sorompó a semmiben","Kerülhetnéd. De így nem is látszik.","Fesd át a Vámsorompót!",PAINT,68,132,800,60,0),
        VISIT("Gyöngyvám","A révész elvesztette az iránytűjét. Kétszer.","Ússz ki a Gyöngyzátony tüzéhez.",108,44,720,60,GIFT_GEAR),
        VISIT("Lávafürdő","Aki ásít, azt hazaküldik szégyenében.","Járj a lávatavaknál Hamuföldön.",164,102,1500,80,0),
        VISIT("Dérfalva","Itt mindenki ugyanazt a táncot járja.","Juss el Dérfalvára.",252,124,2000,120,GIFT_GEAR),
        KILL("A vak kertész","Négyezer gyereke van. Egyik sem ír neki.","Győzd le a Spóraanyát.",MOTHER,1,84,28,1800,150,GIFT_UNIQUE),
        VISIT("Ahol nem lesz reggel","Lidércfalván mindenki a reggelre vár.","Juss el Lidércfalvára az Éjerdőben.",51,236,2200,130,GIFT_GEAR),
        VISIT("Befagyott flotta","A hajók tudták, hová mennek. A tél is.","Keresd meg az Utolsó Tükröt.",240,227,3200,200,GIFT_UNIQUE),
        VISIT("A malom árnyéka","Az erdő közepén liszt helyett fény hull.","Érd el Szarvasliget főútját.",104,176,1600,130,GIFT_GEAR),
        KILL("Eloltani a fényt","A molyok megették a lámpás kanócát.","Győzz le 2 Lámpásmolyt.",LANTERN,2,104,176,2300,210,GIFT_UNIQUE),
    },
    [LINE_HUNT]={
        KILL("Forog az erdő","A farkasok csendet kérnek. Kissé harapnak.","Győzz le 3 Farkast.",WOLF,3,52,52,300,40,0),
        LOOT("Rendezetlen iratok","A csontváz aláírna, csak szétesett a keze.","4 Adós csontváz. Egyet rakj is össze!",BONES,4,BONES,12,100,650,60,GIFT_GEAR),
        KILL("Nehéz műszak","A helyettes is lekéste a budit.","Győzz le 2 Bányarémet.",MINE_BRUTE,2,68,10,900,100,0),
        LOOT("Ollótörés","A rákok idegen poggyászban pózolnak.","3 Zátonyolló. Nyisd ki a bőröndjüket!",REEF_CRAB,3,LOCK,108,44,800,70,0),
        KILL("Zúgó panasz","Apálykor járható a híd. Lakójával együtt.","Győzd le Zúgót a Mélyharangban.",TIDE,1,116,68,2600,160,GIFT_GEAR),
        KILL("Hamu és vas","A titán a hivatali időt sem tartja be.","Teríts le egy Kohótitánt.",LAVA_GIANT,1,172,52,950,90,0),
        KILL("A hetedik kalapács","Hat kalapácsát elhagyta. Kérvényt nem írt.","Győzd le az Üllőkirályt.",ANVIL,1,172,44,2400,180,GIFT_GEAR),
        KILL("Négy izzó út","Az utak mentén csap fel a tűz.","Győzd le az Izzóőrt.",CINDER,1,180,60,3500,200,0),
        LOOT("A fagy őre","A kapu őrének jégbe fagyott a szíve.","2 Jégőr. Az egyik szívét olvaszd ki!",WARDEN_ICE,2,ICE,260,52,2600,200,GIFT_UNIQUE),
        KILL("Rossz alvók","Az Éjlidérc nem gonosz. Csak kialvatlan.","Győzz le 5 Éjlidércet az Éjerdőben.",SHADE,5,58,203,2300,160,GIFT_GEAR),
        LOOT("Csúszós üzlet","Bőrnek jó volna. Csak leég a cipész.","5 Magmakígyó. Egyet nyúzz is meg!",MAGMA,5,PEEL,166,203,3000,220,GIFT_GEAR),
        KILL("Hideg fogadtatás","A flotta legénysége még szolgálatban van.","Győzz le 5 Jégkísértetet.",FROST,5,250,187,3600,260,GIFT_UNIQUE),
        KILL("Az arany hátán","A páncél alatt él a valódi bogár.","Győzz le 3 Borostyánbogarat.",SCARAB,3,108,240,3100,250,GIFT_GEAR),
        KILL("Homokóra","A jós már megírta a jelentésedet.","Győzz le 2 Homokjóst.",SANDMAGE,2,108,240,3800,290,GIFT_UNIQUE),
    },
    [LINE_SQUAD]={
        SQUAD("Írjátok a többihez","Közös adósság, közös élmény.","Egy társsal: 6 bármilyen szörny.",KILL_ANY,6,52,52,500,50,GIFT_GEAR),
        SQUAD("Létszámleépítés","A libák hárman járnak. Ti is.","Egy társsal: 6 Behajtó liba.",MOB_GOOSE,6,44,132,900,80,0),
        SQUAD("Csoportos vécészünet","A Bányarém társaságra vágyik.","Egy társsal: a Bányarém.",MOB_MINE_BRUTE,1,68,10,1500,150,GIFT_GEAR),
        SQUAD("Aláírás két tanúval","A Gúnár csak pecsétre hallgat.","Egy társsal: Gúnár, Behajtóiroda.",MOB_GANDER,1,44,140,3000,200,GIFT_UNIQUE),
        SQUAD("Utolsó kör","A céhből eddig senki nem jött vissza.","Egy társsal: A Záróra.",MOB_CLOSING,1,60,62,8000,500,GIFT_UNIQUE),
        SQUAD("Hídőrség","Ketten keljetek át a Szélhídon.","Egy társsal: 3 Dérfarkas.",MOB_RIMEWOLF,3,108,280,4200,300,GIFT_GEAR),
        SQUAD("A vihar szeme","A villám tollat hagyott a hóban.","Egy társsal: 2 Viharsólyom.",MOB_THUNDERBIRD,2,108,280,5100,450,GIFT_UNIQUE),
        SQUAD("Bajban a szomszéd","Akit kirabolnak, az utána fizet. Néha.","Egy társsal: győztes világesemény.",KILL_EVENT,1,52,60,5600,500,GIFT_UNIQUE),
    },
    [LINE_VELVET]={
        LOOT("Férfi a gatyában","Egy vendég gatyáját megette egy nyálka.","3 Nyálka. Halászd ki a gatyát!",SLIME,3,SCRUB,52,108,450,50,0),
        PLAY("Csak bőgni járok","Egy vendég a Dőlt toronynál aludt el.","Lopd vissza tőle a szobakulcsot!",SNEAK,12,124,700,60,0),
        KILL("Csendes estét","A spóramanók az ablak alatt szerenádoznak.","Győzz le 4 Spóramanót.",SPORE,4,60,108,900,80,GIFT_GEAR),
        KILL("Pontos könyvelés","A Fővámos a szomorúságot is megvámolta.","Győzd le a Fővámost.",TOLLMAN,1,68,108,1800,180,0),
        KILL("Diszkréció","A Gúnár mindent látott, és mindent leírt.","Győzd le a Gúnárt.",GANDER,1,44,140,2800,250,GIFT_UNIQUE),
        KILL("Csendrendelet","Rudi harangja az Alvilágban kong.","Győzd le Kongót a Visszhangaknában.",ECHO,1,350,390,4800,350,GIFT_GEAR),
        KILL("Ezüstleves","Lili kanalát is megette a szakács.","Győzd le Sómarót a Sókatlanban.",BRINE,1,394,403,6200,500,GIFT_UNIQUE),
        KILL("A lopott csillag","Pál lencséje a mélybe mutat.","Öld meg Szilánkurat a Törött Égbolton.",PRISM,1,442,416,8500,750,GIFT_UNIQUE),
    },
    [LINE_GOOSE]={
        VISIT("Gá.","Gá.","Gá? (Valami tó. Talán.)",44,116,300,1,0),
        TRAIL("Gá!","Gá, gá.","Gá... (Kövesd a tollakat?)",feathers,400,2,0),
        KILL("Gá gá gá","Gá.","Gá! (Rákokra mutat. 2 darab.)",REEF_CRAB,2,108,44,700,3,GIFT_GEAR),
        VISIT("...","Kampó könnyezik.","(Egy sírra néz a temetőben.)",12,100,1200,3412,GIFT_UNIQUE),
        {"Gá, gá!","Kampó megtörli a szemét. Szolgálatban van.","Gá! (Segíts egy világeseményben.)",KILL_EVENT,1,1500,52,60,4,GIFT_GEAR,false,TASK_NONE,NULL},
    },
};

const Quest *journal_current(const Journal *j,int line)
{
    if(line<0 || line>=LINES || j->stage[line]>=STAGES) return NULL;
    const Quest *q=&quests[line][j->stage[line]];
    return q->title?q:NULL;
}

void journal_init(void)
{
    static bool ready;
    if(ready) return;
    ready=true;
    for(int i=0;i<LINES;i++)
        for(int k=0;k<STAGES && quests[i][k].title;k++) LAND_FIX(quests[i][k]);
    for(unsigned k=0;k<sizeof(feathers)/sizeof(feathers[0]);k++)
    {
        int x,z;
        land_from_plan(feathers[k][0],feathers[k][1],&x,&z);
        feathers[k][0]=x;
        feathers[k][1]=z;
    }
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
    if(!journal_current(j,line) || journal_taken(j,line)) return false;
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

const Quest *journal_claim(Journal *j,int line)
{
    if(!journal_ready(j,line)) return NULL;
    const Quest *q=journal_current(j,line);
    ++j->stage[line];
    j->count[line]=0;
    j->taken&=~(1<<line);
    return q;
}
