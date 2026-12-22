#include "journal.h"
#include "content.h"
#include <stddef.h>

// A térképi célok mezőben, a hálózati pozíciók 1/16 mezőben vannak.
static const Quest quests[LINES][STAGES]={
    {
        {"A kurva nagy számla","Bögre Mama két zongorát is felszámolt.","Menj a tábor tüzéhez.",0,1,120,52,44},
        {"A hányás vámot szed","A tegnapi vacsora ma visszaüt.","Győzz le 3 Nyálkát.",MOB_SLIME,3,420,52,52},
        {"Kilenc nap","A szilánkot egy bányász nyelte le.","Győzd le a Bányarémet.",MOB_MINE_BRUTE,1,900,68,10},
        {"A második zongora","Mama a pad alá rejtett egy térképet.","Lépj be Alsókorty fogadójába.",0,1,500,28,149},
        {"Vasba zárt láng","A hamu alatt még lélegzik a kohó.","Keresd fel az üstvárosi kohót.",0,1,850,92,149},
        {"Az északi lencse","A lencse megmutatja a következő jelet.","Lépj be Dértorony csillagdájába.",0,1,1300,156,149},
        {"Az üveg alatti hang","A lencse alatt egy sír énekel.","Öld meg a Dérkántort.",MOB_CANTOR,1,3100,276,44},
        {"A második hold","A Holdfaló a sebedből gyógyul.","Öld meg a Holdfalót.",MOB_MOON,1,4400,268,60}
    },{
        {"Elágazás","A keréknyomok keletre vezetnek.","Keresd a keleti keresztutat.",0,1,250,68,44},
        {"Füstös falu","Délre füst száll a háztetők fölé.","Érd el a délkeleti falut.",0,1,400,76,68},
        {"Az elhagyott bánya","Az ércszállító innen indult.","Keresd meg északon a bányát.",0,1,800,68,4},
        {"A negyedik tárna","Fény pislákol a bánya mélyén.","Lépj be a Harmadik Műszakba.",0,1,450,220,149},
        {"Gyöngyvám","A révész elvesztette az iránytűjét.","Ússz ki a Gyöngyzátony tüzéhez.",0,1,720,108,44},
        {"A kapu emléke","A kőoszlopok éjjel is világítanak.","Járd be a keleti romokat.",0,1,1050,276,44},
        {"A vak kertész","A gombák egyetlen agyból nőnek.","Öld meg a Spóraanyát.",MOB_MOTHER,1,1800,84,28},
        {"A néma harang","Apálykor járható a nyugati híd.","Bújj a hullám alá. Öld meg Zúgót.",MOB_TIDE,1,2600,116,68}
    },{
        {"Forog az erdő","Vazul szerint a farkasok csendet kérnek.","Győzz le 2 Farkast.",MOB_WOLF,2,300,52,52},
        {"Nehéz műszak","A műszakvezető nem enged haza.","Győzz le 2 Bányarémet.",MOB_MINE_BRUTE,2,600,68,10},
        {"Hazatérés","Vazul a tűznél várja a jelentést.","Térj vissza a tábor tüzéhez.",0,1,500,52,44},
        {"Ollótörés","A rákok feltörték a ládákat.","Győzz le 2 Zátonyollót.",MOB_REEF_CRAB,2,600,108,44},
        {"Hamu és vas","A kohó füstjét ő fújja.","Teríts le egy Kohótitánt.",MOB_LAVA_GIANT,1,950,172,44},
        {"A fagy őre","A kapu őrének jégből van a szíve.","Teríts le egy Jégőrt.",MOB_WARDEN_ICE,1,1300,260,44},
        {"A hetedik kalapács","Minden csapásra megremeg a föld.","Győzd le az Üllőkirályt.",MOB_ANVIL,1,2400,172,44},
        {"Négy izzó út","Az utak mentén csap fel a tűz.","Győzd le az Izzóőrt.",MOB_CINDER,1,3500,180,60}
    }
};
const Quest *journal_current(const Journal *j,int line)
{
    if(line<0 || line>=LINES || j->stage[line]>=STAGES) return NULL;
    return &quests[line][j->stage[line]];
}

void journal_update(Journal *j,int x,int z,int kill)
{
    for(int i=0;i<LINES;i++)
    {
        const Quest *q=journal_current(j,i);
        if(!q || q->mob!=kill || j->count[i]>=q->count) continue;
        int dx=x-q->x*16,dz=z-q->z*16;
        if(kill || dx*dx+dz*dz<=32*32) ++j->count[i];
    }
}

int journal_claim(Journal *j,int line)
{
    const Quest *q=journal_current(j,line);
    if(!q || j->count[line]<q->count) return 0;
    ++j->stage[line];
    j->count[line]=0;
    return q->xp;
}
