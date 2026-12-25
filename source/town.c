#include "town.h"

#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "daily.h"
#include "content.h"
#include "craft_work.h"
#include "folk.h"
#include "gfx.h"
#include "jobs_ui.h"
#include "prizes.h"
#include "quests.h"
#include "kobold.h"
#include "land.h"
#include "list.h"
#include "mafia_ui.h"
#include "market.h"
#include "marks.h"
#include "menu_style.h"
#include "orders.h"
#include "nameplate.h"
#include "panel.h"
#include "regions.h"
#include "renown.h"
#include "talk.h"
#include "voice.h"
#include "world.h"

#define KOBOLD(breed, hair, skin, coat, body, head) \
    LOOK_KOBOLD, BREED_##breed, STYLE_##hair, skin, coat, body, head
#define THING LOOK_NONE, 0, 0, 0, 0, 0, 0
#define TOWNSFOLK 0, TRADE_NONE, -1

Npc npcs[] = {
    { "Bögre Mama", IN_ROOM(TAVERN, 7, 2), KOBOLD(EARED, DREADS, 2, 0, ITEM_CLOTH_BODY, 0), 1, TRADE_NONE, -1,
      { { "Felébredtél, baszd meg. Reggel óta", "a te lábad támasztja az ajtót." },
        { "Kaja nincs. Pia van. A kettő közti", "különbség filozófia." },
        { "Ülj le, drágám. Arra ne. Arra se.", "Tudod mit? Állj." } } },
    { "Öreg Csikk", IN_ROOM(TOBACCO, 7, 1), KOBOLD(SHAGGY, BEANIE, 4, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 1, TRADE_DRINK, -1,
      { { "Van tüzed? Nekem van. Csak azt", "felejtettem el, minek kellett." },
        { "A sör öt garas, a szenteltvíz is.", "Ugyanabból a hordóból jön." },
        { "Egyszer a Lángról gyújtottam rá.", "Aznap született a fiam. Szarabb volt." } } },
    { "Tiszta Vazul", IN_ROOM(OFFICE, 7, 2), KOBOLD(HORNED, BEANIE, 0, 1, ITEM_LEATHER_BODY, 0), 1, TRADE_NONE, -1,
      { { "Jó napot. A lábát, ha kérhetem.", "Reggel óta harmadszor mosok fel." },
        { "Teát? Van kamilla, menta és csend.", "A csendet ajánlom." },
        { "Ez itt Etelka, a növényünk.", "Tizenkét év múlva megy nyugdíjba." } } },
    { "Magányos Dezső", IN_ROOM(GUILD, 7, 1), KOBOLD(HORNED, MOHAWK, 3, 3, ITEM_PLATE_BODY, 0), 1, TRADE_NONE, -1,
      { { "Üdv a Társas Kalandorok Céhében!", "Egyedül alapítottam. Egyedül vagyok." },
        { "Ketten sokkal többet bírtok.", "Olvastam. Nekem nem volt kivel." },
        { "Ha eldőlsz, a társad állva felsegít.", "Én egyszer négy napig feküdtem." } } },
    { "Madame Puszedli", IN_ROOM(VELVET, 11, 7), KOBOLD(EARED, DREADS, 5, 3, ITEM_CLOTH_BODY, 0), 1, TRADE_NONE, -1,
      { { "Üdvözlöm. A vécé balra, a sírószoba", "jobbra. Ön, látom, jobbra jött." },
        { "Nálunk mindenki mindent elmond.", "Többnyire az anyjáról." },
        { "A könyvelésünk makulátlan.", "A vendégeinkről ugyanezt nem mondhatom." } } },
    { "Kormos Ilka", IN_ROOM(SMITHY, 8, 4), KOBOLD(SHAGGY, MOHAWK, 1, 2, ITEM_LEATHER_BODY, 0), 0, TRADE_SMITH, -1,
      { { "A tűz csak díszlet. Ordítok", "a vassal, amíg meg nem hajlik." },
        { "Add ide a fegyvered. Visszaadom.", "A múltkorit is vissza akartam." },
        { "Minél ritkább, annál drágább.", "Ez a fegyverre is igaz, meg rám is." } } },
    { "Kampó", 66, 47, LOOK_GOOSE, 0, 0, 0, 0, 0, 0, 1, TRADE_NONE, -1,
      { { "Gá.", "" }, { "Gá, gá.", "" }, { "Gá?", "" } } },

    // A Lángoszlop körül mindig áll valaki, akinek épp kialudt.
    { "Rekedt Tódor", 71, 44, KOBOLD(SHAGGY, BEANIE, 3, 1, ITEM_LEATHER_BODY, 0), TOWNSFOLK,
      { { "Őrzöm a tüzet. Ha elalszik,", "én is elalszom. Szolidaritásból." },
        { "Az oszlopról gyújtok rá.", "Szemöldököm azért nincs." },
        { "Ne állj a szélbe.", "Milyen szél? Hát az enyém." } } },
    { "Füstös Mariska", 72, 43, KOBOLD(EARED, MOHAWK, 2, 0, ITEM_CLOTH_BODY, 0), TOWNSFOLK,
      { { "Ez nem sorállás. Ez hit.", "De én vagyok az első." },
        { "Az asszony otthon azt hiszi,", "dolgozom. Én vagyok az asszony." },
        { "Láttad a libát? Nekem is küldött", "levelet. Az állt benne: gá." } } },
    { "Álmos Benő", 66, 35, KOBOLD(HORNED, BEANIE, 5, 1, ITEM_MAIL_BODY, ITEM_PLATE_HEAD), TOWNSFOLK,
      { { "Állj! Ki vagy? Jól van, menjél.", "Nekem csak az első felét tanították." },
        { "Északra bánya, délre temető.", "A legtöbben mindkettőt megjárják." },
        { "Nem alszom. Befelé őrködöm.", "" } } },
    { "Szotyis Terka", 63, 44, KOBOLD(EARED, BEANIE, 4, 2, ITEM_LEATHER_BODY, 0), TOWNSFOLK,
      { { "Friss gomba! Tegnap még beszélt.", "Ma már csak morog." },
        { "Kóstoló nincs. Aki kóstolt,", "az azóta a pult alatt lakik." },
        { "Ha venni nem akarsz, állj odébb.", "Eltakarod a legyeket." } } },

    // A mesterek a műhelyük mellett, lásd nodes.c.
    { "Süket Kázmér", 71, 58, KOBOLD(HORNED, MOHAWK, 1, 0, ITEM_LEATHER_BODY, 0), 0, TRADE_MASTER + PROF_SMITH, -1,
      { { "MIT MONDASZ? KOVÁCS AKARSZ LENNI?", "NEKEM IS OLYAN VOLT, HOGY EZT MONDTAD!" },
        { "HARMINC ÉVE ÜTÖM A VASAT!", "AZÓTA MINDENKI ILYEN HALKAN BESZÉL!" },
        { "NE KIABÁLJ, NEM VAGYOK SÜKET!", "NA, MIT KÉRSZ? HÁROM SÖRT?" } } },
    { "Nyolcujjú Edit", 75, 58, KOBOLD(EARED, MOHAWK, 4, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_MASTER + PROF_TINKER, -1,
      { { "Tíz ujjal kezdtem a szakmát.", "Szerintem ez nagyon jó arány." },
        { "Ha sistereg, dobd el.", "Ha nem sistereg, akkor már késő." },
        { "Láttad a bal cipőmet?", "Benne van a lábam is." } } },
    { "Csillogó Barna", 79, 58, KOBOLD(SHAGGY, DREADS, 5, 1, ITEM_CLOTH_BODY, 0), 0, TRADE_MASTER + PROF_JEWELER, -1,
      { { "Ezt a követ lenyeltem, hogy ellopjam.", "Most várunk. Üljél le." },
        { "A gyűrű örök. A házasság tizenegy nap.", "Visszaváltani nem lehet." },
        { "Ne lihegj az áruba!", "Jó, a zöldbe lehet. Az úgyis üveg." } } },
    { "Öltés Rozi", 84, 58, KOBOLD(EARED, DREADS, 2, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_MASTER + PROF_TAILOR, -1,
      { { "Állj egyenesen, méretet veszek.", "Te jó ég. Te tényleg így nézel ki?" },
        { "Ezt a nadrágot egy halott hordta.", "Még életében, nyugi. Mondjuk, abban halt meg." },
        { "Összevarrom, ami szétment.", "Házasságot nem vállalok." } } },
    { "Doktor Bugyborék", 69, 55, KOBOLD(HORNED, DREADS, 0, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_MASTER + PROF_ALCHEMIST, -1,
      { { "Ez gyógyital. Az meg vécétisztító.", "Vagy fordítva. Az egyiktől élsz." },
        { "Nem vagyok igazi doktor.", "A bugyborék viszont igazi." },
        { "Kóstold meg! Ha kék leszel,", "akkor sikerült a kék." } } },
    { "Véső Ödön", 78, 55, KOBOLD(SHAGGY, BEANIE, 3, 0, ITEM_CLOTH_BODY, 0), 0, TRADE_MASTER + PROF_RUNECARVER, -1,
      { { "Ez az ősi jel azt jelenti: HATALOM.", "Vagy azt, hogy FÜRDŐ. Kopott volt." },
        { "Rossz helyre ne véss vonalat.", "A sógorom azóta tyúk." },
        { "A rúna örök igazságot mond.", "Ezt a kocsmaajtóról másoltam." } } },
    { "Pacás Pista", 88, 57, KOBOLD(SHAGGY, BEANIE, 5, 1, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_PAINT, -1,
      { { "Ne dőlj neki. Az is friss. Az is.", "Az nem festék, az a kecske." },
        { "A Hősvér? Nem, azt nem árulom.", "Az a másik fickóban van. Szedd ki." },
        { "Kifestettem az egész házamat.", "Kiderült, hogy a szomszédé." } } },
    { "Zaftos Gizi", 62, 54, KOBOLD(SHAGGY, MOHAWK, 1, 2, ITEM_LEATHER_BODY, 0), 0, TRADE_MASTER + PROF_COOK, -1,
      { { "Mi van benne? Hús.", "Ne kérdezd, kié volt." },
        { "Aki az én főztömet túléli,", "azt már semmi nem öli meg." },
        { "Kóstold meg, kell bele só?", "Köpd vissza, ha igen." } } },

    // A negyedek, a belső terek és a távoli települések lakói
    { "Révész Rezső", 90, 46, KOBOLD(SHAGGY, BEANIE, 3, 2, ITEM_LEATHER_BODY, 0), TOWNSFOLK,
      { { "Hamuföldre csak akkor viszlek,", "ha délen lement a második hold." },
        { "Az iránytűm mindig rám mutat.", "Hízelgő, de nem segít." },
        { "Két hajóm van. Az egyik úszik.", "Találd ki, melyiken ülünk." } } },
    { "Kapitány Manci", IN_ROOM(SHIPBAR, 6, 1), KOBOLD(EARED, MOHAWK, 1, 3, ITEM_CLOTH_BODY, 0), TOWNSFOLK,
      { { "Ez a hajó háromszor süllyedt el.", "Kétszer a szárazon." },
        { "A rum elfogyott. A bánat van még,", "azt korsóval mérem." },
        { "Hajózni nem tudok. Süllyedni igen.", "Abban verhetetlen vagyok." } } },
    { "Harangozó Piri", IN_ROOM(CATHEDRAL, 14, 4), KOBOLD(HORNED, DREADS, 4, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_SHOP + SHOP_CATHEDRAL, -1,
      { { "A Láng házában vagy. Halkan köhögj.", "Az orgona is asztmás." },
        { "Itt mindenki letérdel. Van, aki hisz,", "van, aki csak elejtette a csikket." },
        { "Az oltáron ma füstölő van.", "A perselyben gomb. Sokadszor." } } },
    { "Részletes Lajos", 48, 81, KOBOLD(SHAGGY, DREADS, 5, 1, ITEM_CLOTH_BODY, 0), TOWNSFOLK,
      { { "Ez az Adósnegyed. Itt a szél is", "kölcsönbe fúj." },
        { "Csizmában lakom. Bal lábas.", "A jobbost elárverezték." },
        { "A Füstkapu magától nyílt a falban.", "Lakbért kértem tőle. Köhögött." } } },
    { "Iktató Olga", IN_ROOM(ARCHIVE, 12, 8), KOBOLD(EARED, BEANIE, 0, 2, ITEM_LEATHER_BODY, 0), TOWNSFOLK,
      { { "Itt minden papír megvan.", "Csak azt nem tudjuk, melyik mi." },
        { "Csendet kérek. Az akták alszanak.", "Ha felébrednek, kamatoznak." },
        { "Volt egy tűzeset. Semmi nem égett.", "A tűz meglátta a papírmunkát." } } },
    { "Vak Vilmos", IN_ROOM(SEWER, 4, 13), KOBOLD(SHAGGY, BEANIE, 2, 3, ITEM_LEATHER_BODY, 0), TOWNSFOLK,
      { { "Nem vagyok vak. Csak amióta itt", "lakom, nem nézek oda." },
        { "A víz lefelé folyik. Itt ez", "a legjobb hír." },
        { "Találtam egy koronát. Nem kérdeztem,", "kiből jött ki." } } },
    { "Krupié Kornél", IN_ROOM(CASINO, 10, 3), KOBOLD(HORNED, MOHAWK, 1, 1, ITEM_LEATHER_BODY, 0), TOWNSFOLK,
      { { "Tegyék meg tétjeiket! Feketére is", "lehet. Sajnos." },
        { "Tizenhárom évig nem volt fekete.", "Aztán valaki megnézte a kereket." },
        { "A ház mindig nyer. Aztán", "az egészet elissza." } } },
    { "Táncos Tihamér", IN_ROOM(BALLROOM, 9, 6), KOBOLD(EARED, MOHAWK, 3, 0, ITEM_CLOTH_BODY, 0), TOWNSFOLK,
      { { "Kedd óta járom. A bal lábam", "már felmondott." },
        { "Ha megállok, a zene elölről kezdi.", "Ezt senki nem akarja." },
        { "Tapsolj! Ne! Ne tapsolj!", "Akkor jön a ráadás." } } },
    { "Néma Gizi", 49, 237, KOBOLD(SHAGGY, DREADS, 0, 1, ITEM_CLOTH_BODY, 0), TOWNSFOLK,
      { { "Nem vagyok néma. Csak itt eddig", "nem volt kihez szólni." },
        { "Az Éjerdőben nincs reggel.", "Másnaposnak viszont lehet lenni." },
        { "A virágok pislognak. Ne pislogj", "vissza. Elkezdenek udvarolni." } } },
    { "Fagyos Berci", 235, 226, KOBOLD(HORNED, BEANIE, 5, 2, ITEM_MAIL_BODY, ITEM_PLATE_HEAD), TOWNSFOLK,
      { { "A flotta nyáron indult.", "A tenger nem várta meg." },
        { "Itt a pisa hamarabb ér földet,", "mint a gondolat. És koppan." },
        { "A kapu túloldalán meleg van.", "Túl meleg. Egy hamutálban vagy." } } },
    { "Kifújt Etus", 345, 83, KOBOLD(EARED, DREADS, 5, 0, ITEM_CLOTH_BODY, 0), TOWNSFOLK,
      { { "Ide száll minden füst, amit valaha", "kifújtak. Én is így jöttem." },
        { "Ami itt lebeg, azt elfelejtették.", "A zongorát szándékosan." },
        { "Köszönni kell, amikor kifújod.", "Valaki mindig pont ott áll." } } },
    { "Csikkszedő Géza", 345, 243, KOBOLD(SHAGGY, MOHAWK, 1, 1, ITEM_LEATHER_BODY, 0), TOWNSFOLK,
      { { "Üdv a világ hamutáljában.", "Ide nyomtak el mindenkit." },
        { "Ezt a csikket egy isten szívta.", "A rúzs nem az övé." },
        { "Lávában fürdeni egyszer lehet.", "De az emlékezetes." } } },

    // A kontinensek boltosai, papjai és kocsmárosai a pultjuk mögött.
    { "Nyihaha Ubul", 79, 47, KOBOLD(SHAGGY, DREADS, 1, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_PETS, -1,
      { { "Mind szelíd. Amelyik nem az,", "azt sárkányként árulom." },
        { "Próbakör nincs. A legutóbbi", "vevő azóta is köröz." },
        { "A gúnárt ne nézd a szemébe.", "Kampó sógora. Nyilvántart." } } },
    { "Rozsdás Rudi", IN_ROOM(SMITHY, 11, 8), KOBOLD(SHAGGY, BEANIE, 3, 0, ITEM_PLATE_BODY, 0), 0, TRADE_SHOP + SHOP_SMITHY, -1,
      { { "Ilka kalapál, én eladom.", "Fordítva egyszer próbáltuk. Leégtünk." },
        { "Ez a kard egy hősé volt.", "Vigyázz, a nyele még ragad tőle." },
        { "Garancia van. Ha meghalsz benne,", "hozd vissza." } } },
    { "Cérna Tivadar", IN_ROOM(TAILOR, 7, 4), KOBOLD(EARED, BEANIE, 0, 3, ITEM_CLOTH_BODY, 0), 0, TRADE_SHOP + SHOP_TAILOR, -1,
      { { "Ez a kabát öltöztet.", "A nadrágot külön kell megkérni." },
        { "Van kisebb is. Van nagyobb is.", "A te méreted sajnos nincs." },
        { "Hetek óta varrom ezt a zsebet.", "Már nem tudom, melyik oldala a kint." } } },
    { "Félszemű Janka", IN_ROOM(BOWYER, 7, 4), KOBOLD(HORNED, MOHAWK, 4, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_SHOP + SHOP_BOWYER, -1,
      { { "Célozni egy szemmel kell.", "Én ezt túl komolyan vettem." },
        { "Ez az íj magától céloz.", "Csak azt nem mondja meg, mire." },
        { "Ne pengesd! Megsértődik,", "és utána csak balra lő." } } },
    { "Szikra Aladár", IN_ROOM(MAGIC, 7, 4), KOBOLD(EARED, DREADS, 5, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_SHOP + SHOP_MAGIC, -1,
      { { "Ez a pálca kívánságot teljesít.", "Nem a tiédet." },
        { "Ne szólj hozzá a gömbhöz!", "Most békült ki a polccal." },
        { "A szemöldököm? Tegnap még megvolt.", "Ott a plafonon." } } },
    { "Karátos Gréta", IN_ROOM(JEWELER, 7, 4), KOBOLD(HORNED, DREADS, 2, 0, ITEM_CLOTH_BODY, 0), 0, TRADE_SHOP + SHOP_JEWELER, -1,
      { { "Valódi gyémánt. Nézd, karcolja", "az üveget. Jó, az én üvegszemem." },
        { "Ezt a gyűrűt négyszer hozták vissza.", "Mindig más ujjal." },
        { "Az amulett megvéd az átoktól.", "Az átok tartozék." } } },
    { "Lángos Atya", IN_ROOM(FIRE_TEMPLE, 14, 5), KOBOLD(HORNED, BEANIE, 1, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_SHOP + SHOP_FIRE_TEMPLE, -1,
      { { "Áldás, fiam. Az áldás ingyen van,", "a hozzá járó bot nem." },
        { "A láva szent. Egyszer beleléptem,", "azóta csak az egyik lábam hívő." },
        { "Gyónni jöttél? Várj, hívom", "a többieket is." } } },
    { "Üllő Bandi", IN_ROOM(FIRE_SMITH, 7, 4), KOBOLD(SHAGGY, MOHAWK, 5, 0, ITEM_PLATE_BODY, 0), 0, TRADE_SHOP + SHOP_FIRE_SMITH, -1,
      { { "Itt olyan meleg van, hogy a kard", "magától hajlik. Mindig rosszfelé." },
        { "Ezt lávában edzettem.", "A segédemet is. Egyik jobban sikerült." },
        { "Ne támaszkodj oda!", "Na. Most már támaszkodj." } } },
    { "Vegyes Vilma", IN_ROOM(FIRE_GOODS, 7, 4), KOBOLD(EARED, MOHAWK, 3, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_SHOP + SHOP_FIRE_GOODS, -1,
      { { "Van minden. Ami nincs,", "az a hátsó sorban nincs." },
        { "Ezt cserébe kaptam egy fogért.", "Nem az enyémért." },
        { "Lejárt? Ez egy sisak.", "Jó, akkor féláron. Nem." } } },
    { "Halk Emánuel", IN_ROOM(ICE_TEMPLE, 14, 5), KOBOLD(SHAGGY, DREADS, 0, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_SHOP + SHOP_ICE_TEMPLE, -1,
      { { "Pszt. Itt csendben imádkozunk.", "A múltkori hangos még jégcsap." },
        { "Ez a buzogány a béke jelképe.", "Aki látta, utána csendben volt." },
        { "Tüsszenteni kint kell.", "A plafon is csak megfagyott víz." } } },
    { "Dermedt Dénes", IN_ROOM(ICE_SMITH, 7, 4), KOBOLD(HORNED, MOHAWK, 2, 1, ITEM_MAIL_BODY, ITEM_MAIL_HEAD), 0, TRADE_SHOP + SHOP_ICE_SMITH, -1,
      { { "Ne nyald meg a kardot!", "Kettő vevőm még mindig itt áll." },
        { "Hidegen edzett acél.", "Melegen nem is tudnám, nincs meleg." },
        { "A kalapács a kezemhez fagyott.", "Így legalább nem veszik el." } } },
    { "Prémes Piroska", IN_ROOM(FURRIER, 7, 4), KOBOLD(SHAGGY, BEANIE, 4, 3, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_SHOP + SHOP_FURRIER, -1,
      { { "Ez a bunda még szuszog.", "Az a jó bunda." },
        { "Saját szőr. Mármint az enyém.", "Tavasszal van leárazás." },
        { "Ebben nem fázol.", "Az előző gazdája sem panaszkodott." } } },
    { "Zúzmara Zita", IN_ROOM(HUT, 7, 4), KOBOLD(EARED, DREADS, 1, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_SHOP + SHOP_HUT, -1,
      { { "Csukd be az ajtót! Kiment", "a hideg, most hozhatom vissza." },
        { "Leves is van. Szeletelve adom.", "" },
        { "Tegnap járt itt valaki. Aztán", "kiderült, hogy tükör." } } },
    { "Bibircsók Böske", IN_ROOM(WITCH, 7, 4), KOBOLD(HORNED, DREADS, 3, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_SHOP + SHOP_WITCH, -1,
      { { "Nem vagyok banya. A cégtábla", "volt ennyiért." },
        { "Ettől szerelmes lesz beléd.", "A bot. A bot lesz szerelmes." },
        { "Az üstben? Mosás van.", "Kóstolni azért lehet." } } },
    { "Salak Samu", IN_ROOM(LAVA_SMITH, 7, 4), KOBOLD(SHAGGY, MOHAWK, 2, 3, ITEM_PLATE_BODY, ITEM_PLATE_HEAD), 0, TRADE_SHOP + SHOP_LAVA_SMITH, -1,
      { { "Kemence nincs. Kinyitom az ablakot,", "és bejön a láva." },
        { "Ezt a páncélt még forrón vedd fel.", "Utána már nem jön le." },
        { "Három segédem volt.", "A meleg elvette a kedvüket." } } },
    { "Nyílhegy Nelli", IN_ROOM(GOLD_BOWS, 7, 4), KOBOLD(EARED, MOHAWK, 0, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_SHOP + SHOP_GOLD_BOWS, -1,
      { { "Arany nyílvessző nincs.", "Mind visszajött, de nem kérdem honnan." },
        { "A mókusokra ne lőj.", "Ők itt a törzsvendégek." },
        { "Ez az íj háromszáz éves.", "A húrja tegnapi. A nadrágomból van." } } },
    { "Aranykezű Ottó", IN_ROOM(GOLD_SMITH, 7, 4), KOBOLD(HORNED, BEANIE, 4, 2, ITEM_MAIL_BODY, 0), 0, TRADE_SHOP + SHOP_GOLD_SMITH, -1,
      { { "Aranykezű? Bearanyoztattam.", "Azóta fogni nem tudok vele." },
        { "Itt még a levél is arany.", "Megpróbáltam vele fizetni. Kinevettek." },
        { "Ez a pajzs hívogatja a villámot.", "Nagyon jó a kapcsolatuk." } } },
    { "Pergő Pongrác", IN_ROOM(SAND_SMITH, 7, 4), KOBOLD(SHAGGY, DREADS, 1, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_SHOP + SHOP_SAND_SMITH, -1,
      { { "Homok van a kardban, a levesben", "és a házasságomban is." },
        { "Ez a penge a sivatagban edződött.", "Ott felejtettem. Három évre." },
        { "Rázd ki a csizmád, mielőtt fizetsz.", "A homok is az enyém." } } },
    { "Szikkadt Szerafin", IN_ROOM(SAND_TEMPLE, 14, 5), KOBOLD(EARED, BEANIE, 5, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_SHOP + SHOP_SAND_TEMPLE, -1,
      { { "Az esőért imádkozunk. Sörért is,", "mert arra nagyobb az esély." },
        { "A szentelt víz elfogyott.", "Szentelt homok van. Dörzsöld be." },
        { "Negyven napja nem ittam.", "Vizet. Vizet nem ittam." } } },
    { "Alkudozó Ali", IN_ROOM(BAZAAR, 8, 6), KOBOLD(HORNED, MOHAWK, 0, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_SHOP + SHOP_BAZAAR, -1,
      { { "Neked, barátom, féláron!", "Az egész ár a duplája volt." },
        { "Ha most nem veszed meg, elviszi", "más. Ott áll. Az az unokaöcsém." },
        { "Ez a szőnyeg repül.", "Le kell dobni valahonnan." } } },
    { "Csepp Csongor", IN_ROOM(DEEP_SMITH, 7, 4), KOBOLD(EARED, DREADS, 2, 2, ITEM_PLATE_BODY, ITEM_PLATE_HEAD), 0, TRADE_SHOP + SHOP_DEEP_SMITH, -1,
      { { "Csepp. Csepp. Hallod?", "Hat éve hallom. Vegyél valamit." },
        { "Itt lent a rozsda is értékesebb.", "Rozsdásat kérsz, vagy nagyon rozsdásat?" },
        { "Világos van odafent?", "Ne mondd el. Csak elszomorít." } } },
    { "Spórás Sára", IN_ROOM(JUNGLE_SHOP, 7, 4), KOBOLD(SHAGGY, DREADS, 4, 0, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_SHOP + SHOP_JUNGLE_SHOP, -1,
      { { "Vettem egy mély levegőt a gombánál.", "Azóta ketten vagyunk idebent." },
        { "Ami pöttyös, azt ne edd meg.", "Ami nem, az meg fog téged." },
        { "Ez a tőr magától nőtt.", "Locsolni kell." } } },
    { "Emlék Elemér", IN_ROOM(SMOKE_SHOP, 7, 4), KOBOLD(HORNED, DREADS, 5, 3, ITEM_CLOTH_BODY, 0), 0, TRADE_SHOP + SHOP_SMOKE_SHOP, -1,
      { { "Emléket árulok. Ezt például", "te hagytad itt. Nem emlékszel?" },
        { "Minden darab füstből van.", "A pénzed is olyan lesz." },
        { "Voltál már itt. Vettél valamit.", "Vissza is hoztad." } } },
    { "Hamvas Hedvig", IN_ROOM(EMBER_SHOP, 7, 4), KOBOLD(SHAGGY, BEANIE, 1, 2, ITEM_MAIL_BODY, 0), 0, TRADE_SHOP + SHOP_EMBER_SHOP, -1,
      { { "Porolj le, mielőtt bejössz.", "Ne ide! Az a nagyapám." },
        { "Ez még langyos. A gazdája is.", "" },
        { "Itt minden leégett már egyszer.", "Ezért ilyen strapabíró." } } },
    { "Kormos Kata", IN_ROOM(FIRE_INN, 8, 2), KOBOLD(EARED, MOHAWK, 4, 2, ITEM_CLOTH_BODY, 0), 0, TRADE_DRINK, -1,
      { { "Megégett Macska, jó napot.", "A macska jól van. A konyha nem." },
        { "A sör itt magától forr.", "Fújd, mielőtt iszod." },
        { "Szoba van. Az ágy meleg.", "Az a baj, hogy nagyon." } } },
    { "Jégcsap Jenő", IN_ROOM(ICE_INN, 17, 2), KOBOLD(HORNED, BEANIE, 3, 1, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_DRINK, -1,
      { { "Lefagyott Farok. Ne kérdezd.", "Az enyém volt." },
        { "A pálinka nem fagy meg.", "Ezért tisztelem jobban, mint anyámat." },
        { "Ha ülve maradsz, odafagysz.", "Az ott a törzsasztal. Szó szerint." } } },
    { "Mókus Mihály", IN_ROOM(GOLD_INN, 11, 2), KOBOLD(SHAGGY, DREADS, 0, 0, ITEM_LEATHER_BODY, 0), 0, TRADE_DRINK, -1,
      { { "Részeg Mókus. A mókus lépett le", "a kasszával, én csak bérlem." },
        { "Makkpálinka. Az első pohár keserű.", "A másodikra nem emlékszik senki." },
        { "Fizetni lehet dióval is.", "Csak akkor harapni kell." } } },
    { "Száraz Szilvi", IN_ROOM(SAND_INN, 7, 2), KOBOLD(EARED, BEANIE, 2, 3, ITEM_CLOTH_BODY, 0), 0, TRADE_DRINK, -1,
      { { "Száraz Torok, tessék. Víz nincs.", "Kértek már. Kinevettük." },
        { "A teve is itt iszik.", "Kulturáltabban, mint te." },
        { "Árnyékért külön kell fizetni.", "A tiéd is az enyém itt." } } },
    { "Nyirkos Nándor", IN_ROOM(DEEP_INN, 16, 2), KOBOLD(HORNED, DREADS, 1, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_DRINK, -1,
      { { "Csepegő Csap. Nem javítjuk meg.", "Az az egyetlen zene idelent." },
        { "Sötét sör van. Honnan tudnám,", "hogy tényleg az?" },
        { "Zárva tartani nem szoktunk.", "Nem tudjuk, mikor van este." } } },
    { "Kovász Karcsi", IN_ROOM(BAKERY, 7, 4), KOBOLD(SHAGGY, BEANIE, 5, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "Friss kenyér! Múlt héten is az volt.", "Fegyvernek is jó." },
        { "A mai tészta nem kelt meg.", "Azt mondta, még öt perc." },
        { "Ez a kifli rád nézett.", "Mazsola. Remélem." } } },
    { "Gőzös Gedeon", IN_ROOM(BATH, 12, 11), KOBOLD(HORNED, MOHAWK, 2, 0, 0, 0), 0, TRADE_NONE, -1,
      { { "Törülköző nincs. Szemérem sincs.", "A gőz mindent eltakar." },
        { "A víz tiszta volt.", "Aztán bejött Nándi." },
        { "Buborékol? Az nem a víz.", "Az én hibám, elnézést." } } },
    { "Szomjas Szultán", IN_ROOM(PALACE, 12, 3), KOBOLD(EARED, DREADS, 3, 2, ITEM_CLOTH_BODY, ITEM_PLATE_HEAD), 0, TRADE_NONE, -1,
      { { "Én vagyok a sivatag ura!", "Ami azt illeti, homok ura vagyok." },
        { "Kétszáz szobám van. A vécét", "még mindig nem találom." },
        { "Kiürítettük a kincstárat.", "Kellett a hely a hordóknak." } } },
    { "Ezeréves Eugénia", IN_ROOM(OLD_TREE, 12, 7), KOBOLD(SHAGGY, DREADS, 4, 1, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1,
      { { "Ez a fa ezeréves. Én is.", "Együtt jártunk iskolába." },
        { "A fa suttog. Többnyire", "a szomszéd fát szidja." },
        { "Ne vésd bele a neved.", "Ő is beléd véste a magáét." } } },

    { "Pernye Bódog", IN_ROOM(TAVERN, 4, 10), KOBOLD(SHAGGY, BEANIE, 5, 2, ITEM_LEATHER_BODY, 0), TOWNSFOLK,
      { { "A bányában nincs semmi baj.", "A baj feljött, itt iszik velem." },
        { "Harminc évig fúrtam lefelé.", "Egyszer csak kék lett az ég." },
        { "Én fizetek! Mondta a sógorom.", "Azóta nem láttuk." } } },
    { "Koldus", 66, 44, KOBOLD(SHAGGY, BEANIE, 2, 2, 0, 0), TOWNSFOLK,
      { { "Egy garast, jó kobold! Kettőért", "elmondom, hol lakom. Nálad." },
        { "Nem koldulok, befektetőt keresek.", "Egy sör a tőkeigény." },
        { "Köszönöm, ma már adtak.", "Pofont, de szívből." } } },
    { "Kidobó", 79, 43, KOBOLD(HORNED, MOHAWK, 0, 0, ITEM_PLATE_BODY, 0), TOWNSFOLK,
      { { "Bejönni szabad. Kimenni is.", "A kettő közt én vagyok." },
        { "Ma már három embert kidobtam.", "Kettő be se jött még." },
        { "Szép cipő. Úgy értem, meneküléshez.", "" } } },

    { "Sztrájkoló Sanyi", IN_ROOM(FORGE, 7, 5), KOBOLD(HORNED, MOHAWK, 1, 2, ITEM_LEATHER_BODY, ITEM_PLATE_HEAD), TOWNSFOLK,
      { { "Amíg élek, itt senki nem dolgozik!", "Előtte se nagyon szoktunk." },
        { "Három követelésünk van. A másodikat", "elfelejtettük. Azt különösen kérjük." },
        { "A sztrájk lényege a pihenés.", "Halálra dolgozom magam vele." } } },
    { "Hívő Huba", IN_ROOM(LOST_TEMPLE, 15, 14), KOBOLD(SHAGGY, BEANIE, 0, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), TOWNSFOLK,
      { { "Tisztaság veled, testvérem!", "Azért arra a szőnyegre ne lépj." },
        { "Naponta hétszer söprünk kelet felé.", "A szél nyugatról fúj. Ez a hit." },
        { "Az Írás szerint: Kérem a lábát.", "Kétezer oldalon át vitatjuk." } } },

    // A panel.c külön képernyőt nyit hozzá, lásd chest.h
    { "Közös láda", 64, 51, LOOK_CHEST, 0, 0, 0, 0, 0, 0, 0, TRADE_CHEST, -1,
      { { "Zárva. Belülről.", "" }, { "Zárva. Belülről.", "" }, { "Zárva. Belülről.", "" } } },

    // Titkok
    { "A kecske", IN_ROOM(TAVERN, 14, 11), LOOK_GOAT, 0, 0, 0, 0, 0, 0, 0, TRADE_NONE, 0,
      { { "(Néz.)", "" }, { "(Még mindig néz.)", "" }, { "(Pislogott. Vagy te pislogtál.)", "" } } },
    { "Nedves harmonika", IN_ROOM(TAVERN, 19, 7), LOOK_HARMONICA, 0, 0, 0, 0, 0, 0, 0, TRADE_NONE, 1,
      { { "Nedves. Nem kérdezed, mitől.", "Megkérdezed. Senki nem válaszol." },
        { "Magától szólt egyet.", "Mindenki elfordult." },
        { "Valaki kimosta.", "Azóta nedvesebb." } } },
    { "Feri, a gyakorlóbábu", 55, 46, THING, 0, TRADE_NONE, 2,
      { { "Feri rezzenéstelenül állja.", "Kilenc éve ő a hónap dolgozója." },
        { "A mellén cetli: ÜSS, DE KÖSZÖNJ.", "" },
        { "Szalmából van. Az öve valódi.", "Valaki hiányolja." } } },
    { "Lángoszlop", 70, 43, THING, 0, TRADE_NONE, 3,
      { { "Ég. A tövében 2311 csikk van.", "Mindegyik innen kapott tüzet." },
        { "Odatartod a cigid. Leégett.", "Az oszlop mintha röhögne." },
        { "Rákarcolták: ITT JÁRT A SÖTÉT.", "Alatta: ÉS SZARUL ÉREZTE MAGÁT." } } },
    { "A második zongora", 81, 46, THING, 0, TRADE_NONE, 4,
      { { "Ezen még van egy ép billentyű.", "Az is hamis." },
        { "Az első esett. Ezt utána dobták,", "hogy ne legyen egyedül." },
        { "A húrok közt valaki alszik.", "Letakarod." } } },
    { "Budi", 70, 3, THING, 0, TRADE_NONE, 5,
      { { "FOGLALT! TEGNAP IS MONDTAM!", "" },
        { "Bent valaki lapoz.", "Vastag könyv." },
        { "Az ajtón belülről felirat:", "SEGÍTSÉG, NINCS PAPÍR." } } },
    { "Hirdetőtábla", 67, 41, THING, 0, TRADE_BOARD, 6,
      { { "ELADÓ: fél zongora. A másik fele", "a szomszédnál, magától ment át." },
        { "ELVESZETT: becsület. A megtaláló", "tartsa meg. Bögre Mama" },
        { "TÁNCPARTNERT KERES egy kecske.", "Nem ő írta." } } },
    { "Etelka", IN_ROOM(OFFICE, 1, 2), THING, 0, TRADE_NONE, 7,
      { { "Páfrány. A névtábláján: főelőadó.", "" },
        { "A levelén pecsét: BEÉRKEZETT.", "" },
        { "Mintha intett volna.", "Hivatalosan nem tehet ilyet." } } },
    { "Réz Rudi", IN_ROOM(BELLS, 7, 3), KOBOLD(HORNED, MOHAWK, 3, 3, ITEM_PLATE_BODY, 0), TOWNSFOLK,
      { { "Ez a harang magától kong.", "Mi is szoktunk." },
        { "Öntés közben ne tüsszents.", "Az ott a bátyám orra, bronzból." },
        { "MI? A harang miatt nem hallom.", "Tegnapelőtt szólt." } } },
    { "Sós Lili", IN_ROOM(SALTS, 7, 3), KOBOLD(EARED, DREADS, 2, 0, ITEM_CLOTH_BODY, 0), TOWNSFOLK,
      { { "A só tartósít. Hány évesnek", "nézel? Na, látod." },
        { "Sírtam a lepárlóba. Azóta", "háromszoros a termelés." },
        { "Ne nyald meg a falat!", "Mindenki megnyalja a falat." } } },
    { "Fényes Pál", IN_ROOM(PRISMS, 7, 3), KOBOLD(SHAGGY, BEANIE, 4, 2, ITEM_CLOTH_BODY, 0), TOWNSFOLK,
      { { "Ez a prizma hét színre bont.", "Engem kettőre bontott." },
        { "Belenéztem a fénybe.", "Visszanézett, és ő pislogott előbb." },
        { "A nyolcadik szín a barna.", "Senki nem akarja elfogadni." } } },
    { "Hatszoros Hugó", IN_ROOM(GUILD, 11, 6), KOBOLD(SHAGGY, MOHAWK, 5, 1, ITEM_MAIL_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "Mind a hat kasztot kitanultam.", "Mind a hatból kirúgtak." },
        { "Hat oklevelem van. Az egyik", "még meg is van." },
        { "Kasztot nem választ az ember.", "Rajta marad, mint a szag." } } },
    { "Zseton Zita", IN_ROOM(GOLDBUTT, 12, 1), KOBOLD(EARED, DREADS, 3, 3, ITEM_CLOTH_BODY, 0), TOWNSFOLK,
      { { "Garasból zseton, zsetonból könny.", "Mindkét irányba váltok." },
        { "Aki lenullázódik, naponta kap", "egy marékkal. Nem jóságból." },
        { "A plafonról hulló vakolat nem érme.", "Naponta többször kérdezik." } } },
    { "Pörgő Pali", IN_ROOM(GOLDBUTT, 14, 6), KOBOLD(HORNED, MOHAWK, 1, 2, ITEM_LEATHER_BODY, 0), TOWNSFOLK,
      { { "Semmi sem megy többet! Én sem.", "Hétfő óta itt állok." },
        { "A golyó oda esik, ahova akar.", "Irigylem érte." },
        { "Három nullát szerettem volna.", "Egyet engedélyeztek." } } },
    { "Másnapos Manci", IN_ROOM(GOLDBUTT, 3, 6), KOBOLD(SHAGGY, DREADS, 4, 0, ITEM_CLOTH_BODY, 0), TOWNSFOLK,
      { { "Huszonegyig játsszuk. Halkan,", "ha kérhetem." },
        { "Tizenhétnél megállok. Tizenhat", "volt tegnap, abból is megártott." },
        { "Lapot? Vizet? Nekem vizet.", "" } } },
    { "Blöff Bianka", IN_ROOM(GOLDBUTT, 21, 6), KOBOLD(EARED, MOHAWK, 5, 1, ITEM_LEATHER_BODY, 0), TOWNSFOLK,
      { { "Rossz lapod van. Ezt mindenkinek", "mondom, és többnyire bejön." },
        { "Az asztalnál négy szék van és", "kilenc rokon. Válassz ellenfelet." },
        { "Ha nem tudod, ki a balek,", "ülj le bátran. Majd kiderül." } } },

    // Zsebváros, a három család közös városa.
    { "Suttogó Szilárd", 86, 117, KOBOLD(HORNED, BEANIE, 0, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_FAMILY + FAMILY_HAND, -1,
      { { "Közelebb. Még. Most túl közel.", "A Csendes Kéz mindent hall." },
        { "Mi nem fenyegetünk senkit.", "Csak hangosan aggódunk érte." },
        { "Kézfogás van, nyugta nincs.", "A kezet néha visszaadjuk." } } },
    { "Kanalas Keresztély", 84, 130, KOBOLD(SHAGGY, MOHAWK, 1, 2, ITEM_LEATHER_BODY, 0), 0, TRADE_FAMILY + FAMILY_SPOON, -1,
      { { "Kóstold meg! A séf is ebben van.", "Mármint a keze munkája." },
        { "Az Olajos Kanál mindenhova befér.", "Kérdezd a polgármestert. Már nem ül." },
        { "Nagyanyám receptje szerint verünk:", "lassú tűzön, sokáig." } } },
    { "Selyem Szidónia", 97, 117, KOBOLD(EARED, DREADS, 5, 3, ITEM_CLOTH_BODY, 0), 0, TRADE_FAMILY + FAMILY_SOCK, -1,
      { { "Fél pár zoknit talált az ágyában?", "Az tőlünk volt. Az első levél." },
        { "Négy férjem volt, mind elesett.", "Ugyanazon a lépcsőn." },
        { "A Selyemzokni finom társaság.", "Nálunk a hullának is vasalt a gallérja." } } },
    { "Ponyva Pongrác", 97, 130, KOBOLD(HORNED, DREADS, 3, 1, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_SHOP + SHOP_BLACK, -1,
      { { "Ez? Leesett egy szekérről.", "A szekér is leesett. Eladó." },
        { "Garancia van. Garantálom,", "hogy nem láttál itt." },
        { "Ha a gazdája keresi, ne add oda.", "Még egyszer nem lopom el." } } },
    { "Vaksi Tanú", 90, 121, KOBOLD(SHAGGY, BEANIE, 4, 2, ITEM_CLOTH_BODY, 0), TOWNSFOLK,
      { { "Nem láttam semmit. Kétszer sem.", "Harmadszor is a kék kabátos volt." },
        { "Itt mindenki zsebe közös.", "A te erszényed épp nálam van. Volt." },
        { "Tizenhat perben tanúskodtam.", "Mindig a rossz oldalon ültem." } } },
    // Alsókorty főterén, a Lángoszloptól délre
    { "Batyus Böbe", 71, 49, KOBOLD(EARED, DREADS, 3, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_BAGS, -1,
      { { "Minden belefér. A férjem is.", "Kedd óta keresem benne." },
        { "Ez a zsák vízálló, tűzálló.", "Csak a cipzár nem. Meg az alja." },
        { "Nagyobb kell? Mindenkinek azt mondják.", "Nekem bezzeg elhiszik." } } },
    { "Hókusz Hubert", 65, 50, KOBOLD(HORNED, BEANIE, 5, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_TOOLS, -1,
      { { "A köpeny láthatatlanná tesz.", "Hármat adtam el. Egyet se láttam azóta." },
        { "A patkó mindent odahúz hozzád.", "A volt nejemet is. Vigyázz vele." },
        { "Az Ugrókő garantáltan előre visz.", "Hogy ott mi van, az a te bajod." } } },

    // Szarvasliget: itt mindenki beszél a fákkal, és a fák vissza.
    { "Motyogó Matild", 107, 170, KOBOLD(HORNED, DREADS, 3, 1, ITEM_CLOTH_BODY, 0), 1, TRADE_NONE, -1,
      { { "Pszt. A nyír épp a tölgyről beszél.", "Nem fogod elhinni." },
        { "Fatolmács vagyok. Bükkül folyékonyan,", "fenyőül csak káromkodni tudok." },
        { "Ne dőlj neki! Ő házas.", "" } } },
    { "Agancs Aurél", 101, 174, KOBOLD(HORNED, MOHAWK, 1, 0, ITEM_LEATHER_BODY, 0), 1, TRADE_NONE, -1,
      { { "Tizennégy ágam van. Kettő rajzolt.", "Ne mondd el a zsűrinek." },
        { "A verseny tiszta. A versenyzők", "sajnos nem." },
        { "Aki az ajtón oldalazva jön be,", "azt itt tisztelik." } } },
    { "Kérges Kelemen", 97, 173, KOBOLD(HORNED, BEANIE, 5, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 1, TRADE_NONE, -1,
      { { "Üdv a Nagy Törzs Testvériségében!", "Öleld meg a fát. Ne azt. Azt se." },
        { "Mi nem szekta vagyunk. Egy szektának", "van tagdíja. Mennyi van nálad?" },
        { "Hét éve állok egy lábon.", "Másnaponként cserélem." } } },
    { "Dühöngő Dorka", 111, 177, KOBOLD(HORNED, MOHAWK, 2, 3, ITEM_LEATHER_BODY, 0), 1, TRADE_NONE, -1,
      { { "Az Egyenes Ág az igaz hit!", "A görbe ág eretnek. Meg a fűz is." },
        { "Kelemen fája korhadt. A tanai is.", "A nadrágja meg pláne." },
        { "Imádkozz velünk! Hangosan!", "Hogy odaát is hallják!" } } },
    { "Zuzmó Zsófi", 109, 173, KOBOLD(HORNED, DREADS, 4, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1,
      { { "Ezt a gombát megeheted.", "Mindegyiket meg lehet. Egyszer." },
        { "A zuzmó lassan nő. Reggel óta", "nézem. Vagy tavaly óta." },
        { "Ha zöldet látsz, az jó.", "Ha a zöld lát téged, fuss." } } },
    { "Makk Marci", 113, 178, KOBOLD(HORNED, BEANIE, 0, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_DRINK, -1,
      { { "Kocsma nincs, a fák nem engedték.", "Tűz van, én vagyok, meg a hordó." },
        { "Makksör. Az első korty makk,", "a második már te vagy a makk." },
        { "Csendesebben, a bokor alszik.", "Tegnap sokat ivott." } } },
    { "Tompa Titusz", 102, 178, KOBOLD(HORNED, MOHAWK, 3, 0, ITEM_LEATHER_BODY, 0), 0, TRADE_SHOP + SHOP_HART, -1,
      { { "Fakard nincs. Megkérdeztem a fát,", "és nemet mondott." },
        { "Vasat árulok, mert a vas nem beszél.", "Na, ez itt egyszer köhintett." },
        { "Tompa? Az csak a nevem.", "Meg a kések. Meg tegnap én is." } } },
    { "Révész Rémusz", 93, 173, KOBOLD(HORNED, BEANIE, 5, 3, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1,
      { { "A csónakom fából van. Egész úton", "a gyerekkoráról mesél." },
        { "Zöldhon arra van. Mindenki nevet ott.", "Rajtunk, azt hiszem." },
        { "Nem vagyok tengeribeteg.", "A tenger lett tőlem beteg." } } },
    { "Hirdetőtábla", 102, 174, THING, 0, TRADE_BOARD, -1,
      { { "A tábla él, és nem szereti", "a rajzszöget. Nyállal ragasztják." },
        { "KERESEM a fát, akivel tegnap", "beszéltem. Magas volt, barna." },
        { "TILOS a táblára írni!", "Aláírás: a tábla." } } },

    // Dérfalva: a füst mindent lelassít.
    { "Lassú Lőrinc", 253, 119, KOBOLD(SHAGGY, DREADS, 2, 1, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 1, TRADE_NONE, -1,
      { { "Szeeervusz. Már tegnap láttam,", "hogy jössz. Most integetek." },
        { "Én tartom a lassúsági rekordot.", "Még tart a futam." },
        { "Ne siess. Aki siet, az odaér,", "aztán ott mi lesz?" } } },
    { "Répa Rezső", 247, 119, KOBOLD(SHAGGY, BEANIE, 0, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 1, TRADE_NONE, -1,
      { { "A hóemberek jogaiért harcolok.", "Napi nyolc óra állás, és semmi zsebpénz." },
        { "Nem vagyok hóember. De lélekben", "három gombóc vagyok." },
        { "A répa nem orr. A répa jelkép.", "Meg vacsora." } } },
    { "Bunda Berta", 255, 113, KOBOLD(SHAGGY, MOHAWK, 4, 2, ITEM_LEATHER_BODY, 0), 0, TRADE_DRINK, -1,
      { { "Forralt sör. Mire odaadom,", "hideg. Mire megiszod, tavasz." },
        { "Egy pillanat. Mondtam ezt már?", "Akkor az még ugyanaz a pillanat." },
        { "A szőröm alatt van egy másik kocsma.", "Oda csak törzsvendég jöhet." } } },
    { "Ásító Ági", 246, 113, KOBOLD(SHAGGY, DREADS, 5, 3, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1,
      { { "Posta! Ez a leveled három éve", "elindult. Én is." },
        { "Expressz küldemény? Az a lassúbb.", "Azon több a pecsét." },
        { "Alszom? Nem. Lassan pislogok.", "" } } },
    { "Jégtörő Jákób", 258, 121, KOBOLD(SHAGGY, BEANIE, 1, 2, ITEM_LEATHER_BODY, 0), 0, TRADE_NONE, -1,
      { { "Fejjel töröm a jeget. Szerszám", "is volt, de azt sajnálom." },
        { "A hajó a part mellett áll.", "Vagy a part áll a hajó mellett." },
        { "Kimondtam egy szót tegnap.", "Ma reggel esett le. Koppant." } } },
    { "Hirdetőtábla", 254, 116, THING, 0, TRADE_BOARD, -1,
      { { "GYORSÚSZÓ TANFOLYAM indul,", "amint kiolvadt a víz." },
        { "FRISS HÍREK a tavalyi évből!", "" },
        { "MA este tánc. A tegnapi tánc", "még tart, kérjük, várjanak." } } },

    // Éjerdő, Lidércfalva: mindenki fél mindenkitől
    { "Rezzenő Regő", 56, 228, KOBOLD(EARED, DREADS, 2, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "Állj! Te is állj! Ti ketten!", "Ja, csak egyedül vagy? Biztos?" },
        { "Nem félek. Csak folyamatosan", "meglepődöm." },
        { "Minden fának van árnyéka.", "Az enyémnek kettő." } } },
    { "Kukucs Kálmán", 46, 237, KOBOLD(HORNED, BEANIE, 4, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_NONE, -1,
      { { "Láttalak ma reggel fogat mosni.", "Vagyis nem láttalak. Ez baj." },
        { "Nem leselkedem. Biztonsági okból", "érdeklődöm." },
        { "Az ablakod koszos. Kívülről", "már megtöröltem." } } },
    { "Sírásó Simon", 60, 246, KOBOLD(SHAGGY, BEANIE, 5, 3, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1,
      { { "Nálam mindenki lent van.", "A hangulat mégis élő." },
        { "Méret szerint ások. Ne ijedj meg,", "csak szemmel mérek." },
        { "Halk szakma. A visszajelzés", "kopogás formájában jön." } } },
    { "Rettegő Renáta", 49, 243, KOBOLD(EARED, MOHAWK, 3, 2, ITEM_CLOTH_BODY, 0), 0, TRADE_DRINK, -1,
      { { "Félős Fogadó. Te kopogtál?", "Akkor ki volt az?!" },
        { "A sör jó. Elsőnek én iszom belőle.", "Ha megélem, tiéd a többi." },
        { "Szoba van. Az ágy alatt nincs", "semmi. Kétszer mondta is." } } },
    { "Hirdetőtábla", 55, 239, THING, 0, TRADE_BOARD, -1,
      { { "KERESEM azt, aki engem keres.", "Hagyjon békén. R." },
        { "EZT NE OLVASD EL!", "Látod? Most már tudják." },
        { "KÖZGYŰLÉS a téren, álruhában.", "Tavaly senki sem ismert meg senkit." } } },

    // Aranyág: mindenki éhes
    { "Dagadt Dömötör", 46, 367, KOBOLD(SHAGGY, BEANIE, 1, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "Diétázom. Csak evések között.", "Az négy perc naponta." },
        { "Ez nem has. Ez éléskamra,", "csak hordozható." },
        { "Megennéd a maradékot?", "Vicc volt. Nincs maradék." } } },
    { "Hordós Hortenzia", 57, 384, KOBOLD(HORNED, DREADS, 3, 2, ITEM_LEATHER_BODY, 0), 0, TRADE_NONE, -1,
      { { "Egy pohár bor az egészségre.", "Kettő az enyémre." },
        { "Ez a hordó szárazabb,", "mint a humorom." },
        { "Kóstolni ingyen lehet.", "Megállni fizetős." } } },
    { "Makkos Márió", 44, 376, KOBOLD(EARED, BEANIE, 0, 1, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1,
      { { "Halkan. A mókusoknál van fülem.", "Mármint nálam van fülük." },
        { "Tavaly nem fizettem. Reggelre", "egy dió feküdt a párnámon." },
        { "Makkot veszek, makkot adok.", "A többit nem láttad." } } },
    { "Vadkörte Vali", 56, 358, KOBOLD(SHAGGY, DREADS, 4, 0, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1,
      { { "Itt minden érett, csak én nem.", "Büszke is vagyok rá." },
        { "Fára mászni könnyű. Lejönni", "szintén. Csak gyorsabb." },
        { "A körte nem alma. Ezt a körte", "egész nap mondja." } } },
    { "Hirdetőtábla", 49, 363, THING, 0, TRADE_BOARD, -1,
      { { "SÜTŐVERSENY! A zsűri éhes.", "A zsűri mindig éhes." },
        { "ELTŰNT nyolc tábla erről a helyről.", "Mézeskalácsból voltak." },
        { "DIÓ felvásárlás. Név nélkül.", "Farok nélkül kizárva." } } },

    // Zsebváros többi lakója
    { "Kopó Kornél", 85, 121, KOBOLD(HORNED, BEANIE, 5, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1,
      { { "Kopó. Kornél Kopó. Magánnyomozó.", "Annyira magán, hogy ügyfelem sincs." },
        { "Az éj sötét volt. Dél van.", "Ne zavarj a tényekkel." },
        { "Mindenki hazudik, kölyök.", "Én is. Például most." } } },
    { "Pletyi Panna", 94, 130, KOBOLD(EARED, DREADS, 1, 3, ITEM_CLOTH_BODY, 0), 0, TRADE_DRINK, -1,
      { { "Mondd csak, szívem. Másnak", "úgysem adom tovább. Fejenként." },
        { "A sör negyven garas. Hogy ki ivott", "melletted, az hatvan." },
        { "Nem pletykálok. Tájékoztatom", "a várost." } } },
    { "Zálogos Zénó", 86, 132, KOBOLD(SHAGGY, MOHAWK, 2, 1, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1,
      { { "Csak a gatyám nincs zálogban.", "Az is csak hétfőig." },
        { "Kölcsön? Tőled? Vagy tőlem?", "Mindkettő rossz ötlet." },
        { "Hallod? Szárnycsapás! Bújj el!", "Ja, csak a szemhéjam." } } },
    { "Hirdetőtábla", 95, 121, THING, 0, TRADE_BOARD, -1,
      { { "EZ NEM TITKOS ÜZENET.", "A padnál, este nyolckor." },
        { "KERESÜNK megbízható embert.", "Aki tud egyet, hallgasson." },
        { "A tegnapi hirdetés nem létezett.", "Aki látta, jelentkezzen." } } },

    // Üstváros feltalálói: senki nem alszik
    { "Pörgő Pepita", 149, 57, KOBOLD(EARED, MOHAWK, 3, 1, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1,
      { { "Szia-szia-szia! Gyorsan mondd!", "Már el is felejtettem! Mondd újra!" },
        { "Aludni? Azt a múlt évben", "kipróbáltam! Lassú!" },
        { "Hallod ezt a zümmögést?", "Én vagyok!" } } },
    { "Csavar Csenge", 143, 36, KOBOLD(HORNED, DREADS, 1, 3, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1,
      { { "Ha felrobban, akkor működött.", "Ha nem, akkor még fog." },
        { "Kilenc ujjam van. Tízből kilenc", "kísérlet sikerült." },
        { "A gravitáció csak javaslat.", "Kicsit erőszakos javaslat." } } },
    { "Tikkadt Tibor", 155, 44, KOBOLD(SHAGGY, BEANIE, 4, 2, ITEM_MAIL_BODY, 0), 0, TRADE_NONE, -1,
      { { "N-ne érj hozzá! Az a gép...", "vagy az én vagyok. Már nem tudom." },
        { "Feltaláltam a k-kereket!", "Szögletes, így nem gurul el." },
        { "Remegek? Á, ez csak", "üzemi hőmérséklet." } } },
    { "Hirdetőtábla", 151, 41, THING, 0, TRADE_BOARD, -1,
      { { "ELADÓ időgép. Csak előre megy,", "normál sebességgel." },
        { "FIGYELEM! A tegnapi robbanás", "holnapra halasztva." },
        { "SEGÉDET keresek. Ujjak száma", "nem számít." } } },

    // Cseppfalva gondolkodói
    { "Fejjel Lefelé Frigyes", 401, 406, KOBOLD(EARED, DREADS, 5, 0, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1,
      { { "Ha a világ fordított, akkor én", "vagyok az egyetlen, aki áll." },
        { "Mi volt előbb: a tojás, vagy", "az, hogy éhes lettem?" },
        { "Lent is van fent. Csak várni kell,", "míg valaki megfordít." } } },
    { "Barlangi Benedek", 396, 410, KOBOLD(SHAGGY, DREADS, 0, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "Szép fal, ugye? Én is így", "ismertem meg." },
        { "Az árnyékom szerint", "túl sokat gondolkodom." },
        { "Van-e hangja a kidőlő fának,", "ha épp sört iszom?" } } },
    { "Irattári Irma", 408, 415, KOBOLD(HORNED, BEANIE, 2, 3, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1,
      { { "Sorszámot húzott? Nem baj.", "Azt is mindenki elfelejti." },
        { "Amiért bejött egy szobába,", "de nem jut eszébe: nálam van." },
        { "Az Ön neve megvan. Az arcát", "tavaly elhagyta valahol." } } },
    { "Spóra Soma", 397, 419, KOBOLD(SHAGGY, MOHAWK, 4, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_NONE, -1,
      { { "A gomba nem beszél. Csak te", "hallgatsz túl hangosan." },
        { "Ezt ne edd meg. Azt se.", "Amazt megetted? Szép utat!" },
        { "Gyökere nincs, mégis itt marad.", "Tőle tanultam." } } },
    { "Hirdetőtábla", 401, 413, THING, 0, TRADE_BOARD, -1,
      { { "Ha senki nem olvassa,", "tábla-e a tábla?" },
        { "ELVESZTETTEM egy gondolatot.", "Ha megvan, ne mondd el." },
        { "FELOLVASÓEST a sötétben.", "Emlékezetből. Vagy anélkül." } } },

    // Borostyánlépcső és Vihartű: rossz az idő, minden értelemben
    { "Tegnapi Tódor", 106, 243, KOBOLD(SHAGGY, BEANIE, 3, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "Örültem, hogy találkoztunk!", "Várj, most jössz vagy mész?" },
        { "Holnap ezt már megbeszéltük.", "Neked volt igazad." },
        { "A tegnap jobb volt. Pontosabban", "jobb lesz." } } },
    { "Jövendő Julis", 114, 239, KOBOLD(EARED, DREADS, 2, 1, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1,
      { { "Tudtam, hogy jössz. Azt nem,", "hogy így nézel ki." },
        { "Megjósolom, hogy megkérdezed:", "mennyibe kerül. Húsz garas." },
        { "A jövőd fényes. Az az izé,", "lehet, hogy tűz." } } },
    { "Hirdetőtábla", 111, 243, THING, 0, TRADE_BOARD, -1,
      { { "TEGNAP este tánc lesz.", "Aki ott volt, jöjjön el!" },
        { "Ez a hirdetés lejár:", "tavaly." },
        { "ÓRÁT javítok. Tegnapra kész.", "A minőség majd kiderül." } } },
    { "Villám Vilmos", 111, 286, KOBOLD(HORNED, MOHAWK, 4, 3, ITEM_MAIL_BODY, ITEM_PLATE_HEAD), 0, TRADE_NONE, -1,
      { { "Mit mondasz? A harmadik óta", "csak málnát hallok." },
        { "Fémsisak, vizes csizma, hegytető.", "Megvan minden." },
        { "Az ég is néha odavág annak,", "akit szeret." } } },
    { "Viharvert Vanda", 105, 282, KOBOLD(SHAGGY, DREADS, 1, 2, ITEM_LEATHER_BODY, 0), 0, TRADE_NONE, -1,
      { { "Ez nem frizura. Ez éjszaka volt.", "Északnyugati, erős." },
        { "Vilmost onnan ismerem meg,", "hogy füstöl." },
        { "Ha esik, táskát teszek a fejemre.", "Ha villámlik, Vilmost." } } },

    // Szomjas-sivatag: aki lát valamit, az biztosan nincs ott
    { "Délibáb Dezső", 157, 374, KOBOLD(SHAGGY, DREADS, 3, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "Látod azt a tavat? Én se,", "de ott van." },
        { "Megittam egy délibábot.", "Kicsit pezsgett." },
        { "Te igazi vagy? Mindegy,", "jó fejnek képzellek." } } },
    { "Csali Csilla", 187, 370, KOBOLD(EARED, MOHAWK, 1, 3, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1,
      { { "Nem vagyok rabló. Ezt a", "névjegyem is írja: NEM RABLÓ." },
        { "Álcázom magam. Látod?", "Akkor rosszul nézed." },
        { "A terv tökéletes. Csak még", "nem jutott eszembe." } } },
    { "Teve Teodóra", 161, 380, KOBOLD(HORNED, DREADS, 2, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_NONE, -1,
      { { "Ne állj a teve mögé. Elé se.", "Mellé meg minek." },
        { "Gömböc szeret téged. Azért", "köpött csak egyet." },
        { "Két púp: egyikben víz,", "másikban sértettség." } } },
    { "Vizes Vendel", 185, 377, KOBOLD(HORNED, BEANIE, 4, 0, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1,
      { { "Friss homok! Vagyis víz!", "Szárazon szállítva!" },
        { "Ha szomjas maradsz, jár", "a pénzed fele. Szóban." },
        { "A pohár félig tele van.", "Homokkal. De félig." } } },
    { "Hirdetőtábla", 176, 376, THING, 0, TRADE_BOARD, -1,
      { { "REJTETT kincs eladó. Aki", "megtalálja, azé a számla." },
        { "A TEVÉK kérik: ne etessék", "őket viccel." },
        { "ESŐ LESZ. Áthúzva:", "a hirdetés elgépelés volt." } } },

    // Lángtorok: mindenki biztos a dolgában, és mindenkinek ég a haja
    { "Zuhanó Zoli", 166, 230, KOBOLD(SHAGGY, MOHAWK, 5, 3, ITEM_LEATHER_BODY, ITEM_MAIL_HEAD), 0, TRADE_NONE, -1,
      { { "Nézd ezt! Várj. Nem így.", "Hívj egy orvost, és nézd ezt!" },
        { "A gravitáció csak egy vélemény.", "Hangos vélemény." },
        { "Kétszer nem halhatok meg.", "Egyszer se sikerült." } } },
    { "Perzselt Petra", 175, 232, KOBOLD(HORNED, DREADS, 1, 2, ITEM_MAIL_BODY, 0), 0, TRADE_NONE, -1,
      { { "Szabálytalan volt, de szép.", "Tíz pont, és tűzoltó." },
        { "A szabályzat elégett. A", "lényegre emlékszem: ne sírj." },
        { "A célvonal ott van, ahol", "a füst abbamarad." } } },
    { "Randizó Rudolf", 161, 234, KOBOLD(EARED, BEANIE, 3, 1, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1,
      { { "Neked is van valakid? Az", "enyém tüzet okád. Szó szerint." },
        { "Virágot vittem neki. Megsütötte.", "Figyelmes, nem?" },
        { "A szemöldököm? Az első", "csók vitte el." } } },
    { "Olvadt Olivér", 174, 239, KOBOLD(SHAGGY, DREADS, 0, 0, ITEM_LEATHER_BODY, 0), 0, TRADE_DRINK, -1,
      { { "Ma még nem égtünk le.", "Ülj le gyorsan!" },
        { "A sör forr, a leves hideg.", "Fordítva kértük mi is." },
        { "Biztosítás? Az volt az első,", "ami elégett." } } },
    { "Hirdetőtábla", 170, 233, THING, 0, TRADE_BOARD, -1,
      { { "KEZDŐ vulkánugrók, figyelem!", "Haladó nincs." },
        { "ELADÓ alig használt szemöldök.", "Rudolfnál." },
        { "TŰZ esetén kiabálj", "hangosabban a többinél!" } } },

    // Túlfüst: amit elengedtek, és amit elfelejtettek
    { "Elfelejtett Elek", 342, 73, KOBOLD(SHAGGY, BEANIE, 4, 2, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1,
      { { "Ne fáradj a nevemmel.", "Úgyis elszáll." },
        { "Voltam már itt? Vagy te?", "Egyikünk biztosan." },
        { "Integettem tegnap. Azt hitted,", "függöny vagyok." } } },
    { "Zongorás Zsuzsa", 350, 70, KOBOLD(EARED, DREADS, 2, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "Csak a fekete billentyű harap.", "A fehér csak morog." },
        { "A zongora nem bútor. Ezt", "mondd ki hangosan, kérlek." },
        { "Fisz-dúrban sértődött meg.", "Az a legrosszabb." } } },
    { "Álomcsősz Ábel", 352, 82, KOBOLD(HORNED, BEANIE, 0, 1, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "Hrrr... ébren vagyok! Őrzöm!", "Hrrr..." },
        { "Rólad is álmodtam. Te voltál", "a szék. Jó szék." },
        { "Ha felébresztesz, ki tudja,", "melyikünk tűnik el." } } },
    { "Hirdetőtábla", 345, 77, THING, 0, TRADE_BOARD, -1,
      { { "TALÁLTAM egy emléket. Jelige:", "nyár, lábszag, boldogság." },
        { "KERESÜNK valakit. A nevét", "elfelejtettük. Ő is." },
        { "A HIRDETÉS alja elszállt.", "Aki elkapja, olvassa" } } },

    // Pöfetegdzsungel: egy expedíció, egy kommuna, egy közös fejfájás
    { "Expedíció Ede", 266, 456, KOBOLD(HORNED, MOHAWK, 3, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1,
      { { "Eltévedni csak az tud,", "aki tudja, hová megy." },
        { "Kérsz levest? Nem marad más", "választásod, ha maradsz." },
        { "Tizenketten indultunk. Én", "vagyok az átlag." } } },
    { "Mi Mónika", 272, 455, KOBOLD(SHAGGY, DREADS, 5, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "Mi üdvözlünk. Mi mind.", "Béla is, csak alszik." },
        { "Mi nem mondjuk, hogy én.", "Az én nem mondja, hogy mi." },
        { "Mi tudjuk, mire gondolsz.", "Mi szégyelljük magunkat." } } },
    { "Micélium Misi", 262, 444, KOBOLD(EARED, BEANIE, 4, 1, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1,
      { { "Bélának fáj a térde. Nekem", "is. Ez a barátság." },
        { "Négyszázan vagyunk idebent.", "Kopogj, mielőtt gondolsz!" },
        { "Voltál már gomba? Hétvégére", "ajánlom." } } },
    { "Térkép Tamara", 271, 447, KOBOLD(HORNED, DREADS, 1, 3, ITEM_LEATHER_BODY, 0), 0, TRADE_NONE, -1,
      { { "Itt vagy. Tegnap még az", "ott volt. Ne mozogj!" },
        { "Északot elloptam. Aki kér,", "álljon sorba délen." },
        { "Nem tévedtem el. A világ", "rakta át magát." } } },
    { "Hirdetőtábla", 265, 449, THING, 0, TRADE_BOARD, -1,
      { { "TAGFELVÉTEL a közös tudatba.", "Már tudjuk, hogy jössz." },
        { "ELTŰNT tizenegy felfedező.", "Megkerültek. Gombák." },
        { "LEVES ingyen! Áthúzva:", "KÉRJÜK, ne!" } } },

    // Tengerfenék: itt minden rímel, az is, ami fáj
    { "Buborék Barnabás", 566, 81, KOBOLD(SHAGGY, MOHAWK, 2, 1, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "Lassabban lélegezz, mert", "kiesel az ütemből!" },
        { "Aki itt nem dalol, az vagy hal,", "vagy csal!" },
        { "Három, négy, és... ez csak", "bugyborékolás volt." } } },
    { "Kagyló Klára", 560, 81, KOBOLD(EARED, DREADS, 5, 3, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1,
      { { "Lááá! Nem köszönés volt.", "Skálázok." },
        { "A gyöngyöm? Drágám, az a", "torkomból jött ki." },
        { "Taps helyett ma buborékot", "is elfogadok." } } },
    { "Felügyelő Fülöp", 574, 82, KOBOLD(HORNED, BEANIE, 0, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1,
      { { "Gyanús vagy, kérem, nagyon,", "mert száraz a nyakkendőd!" },
        { "Minden nyom elúszott. Szó", "szerint, a francba." },
        { "A pipám víz alatt is füstöl.", "Ezt ne firtasd." } } },
    { "Süllyedt Szabolcs", 579, 82, KOBOLD(SHAGGY, BEANIE, 1, 0, ITEM_MAIL_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "A kapitány a hajójával süllyed.", "Senki nem mondta, meddig." },
        { "Hat éve lent, és még mindig", "nedves a zoknim." },
        { "Szárazföld, hé! Vagy mi is", "volt az a nagy barna?" } } },
    { "Hirdetőtábla", 569, 82, THING, 0, TRADE_BOARD, -1,
      { { "KÓRUSBA hal kerestetik.", "Csirke ne jelentkezzen!" },
        { "A BÁRÓ keres egy párnát.", "Sürgősen, a fenekére." },
        { "VIGYÁZAT, vizes", "a padló!" } } },

    // Fagyperem: a csillagászok várnak, a többiek hallgatnak
    { "Csillagász Csaba", 240, 42, KOBOLD(EARED, DREADS, 0, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "... Kedden vége. ... Szép", "sapka." },
        { "A csillagok nem válaszolnak.", "Ezt szeretem bennük." },
        { "Ne siess. Úgyis csak keddig", "érnél oda." } } },
    { "Unott Ursula", 248, 42, KOBOLD(HORNED, BEANIE, 3, 0, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1,
      { { "Hm.", "" },
        { "Felfedeztem egy üstököst.", "Nem szóltam neki." },
        { "A végtelen is csak hosszú.", "Unalmas, de hosszú." } } },
    { "Hallgatag Hedda", 242, 48, KOBOLD(SHAGGY, BEANIE, 5, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "...", "" },
        { "(Bólint. Hosszan.", "Szinte szónokol.)" },
        { "(Rád néz. Ezt most", "nagyon kimondta.)" } } },
    { "Hirdetőtábla", 241, 44, THING, 0, TRADE_BOARD, -1,
      { { "(Üres lap. Alatta:", "OLVASD EL FIGYELMESEN!)" },
        { "KEDDEN zárva. Szerdán is,", "ha igazunk lesz." },
        { "CSENDET adok, veszek.", "Halkan érdeklődj!" } } },

    // Feketejég: a buli nem áll meg, a vendégek meg nem élnek
    { "Házibuli Henrik", 241, 223, KOBOLD(HORNED, MOHAWK, 4, 3, ITEM_LEATHER_BODY, 0), 0, TRADE_DRINK, -1,
      { { "Érezd magad otthon! Én is", "próbálom, 1200 éve." },
        { "Hurrá! Ezt tikkelésből", "mondom, ne törődj vele." },
        { "Van még hely a táncparketten.", "Csak lépj át rajtuk." } } },
    { "Kísértet Kornélia", 244, 219, KOBOLD(SHAGGY, DREADS, 0, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "Huúú! ...Semmi? Legalább", "egy kis hidegrázás?" },
        { "Átmennék a falon, de tegnap", "festették." },
        { "Halottnak lenni jó. Csak a", "szomszédok hangosak." } } },
    { "Matróz Manó", 236, 222, KOBOLD(EARED, BEANIE, 1, 1, ITEM_LEATHER_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "Ahoj! Miért néznek át rajtam", "az emberek?" },
        { "Négyszáz éve nem kaptam", "fizetést. Szólok is a kapitánynak!" },
        { "Kicsit huzatos vagyok ma.", "Biztos az időjárás." } } },
    { "Hirdetőtábla", 238, 226, THING, 0, TRADE_BOARD, -1,
      { { "BULI ma este! Meg tegnap.", "Meg mindig. Segítség!" },
        { "ELVESZETT egy test. A gazdája", "jól van, csak átlátszó." },
        { "A TÜKRÖK véleménye", "nem a szerkesztőségé." } } },

    // Hamutál: kiégett istenek és egy nagyon nagy csikk
    { "Kiégett Kronosz", 343, 239, KOBOLD(HORNED, DREADS, 5, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "Hány óra? Ne mondd meg.", "Az én hibám." },
        { "Halhatatlan vagyok. Tudod,", "mennyi hétfő az?" },
        { "Imádkozhatsz hozzám. Majd", "visszahívlak." } } },
    { "Nihil Natasa", 353, 238, KOBOLD(EARED, BEANIE, 0, 0, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1,
      { { "Nem érdekelsz. Ne vedd", "magadra. Vagy de." },
        { "Volt egy gondolatom.", "Elmúlt. Szebb így." },
        { "Süti van? Csak kérdezem.", "Nem fontos. De van?" } } },
    { "Csikkmérő Márk", 342, 230, KOBOLD(SHAGGY, MOHAWK, 2, 3, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1,
      { { "Mekkora vagy? Ne mozdulj!", "Rekord! Vagy átlag!" },
        { "A mérőszalagom a családom.", "Ő kétméteres." },
        { "Láttál már nagy csikket?", "Nagyobbat? NAGYOBBAT?!" } } },
    { "Hirdetőtábla", 345, 237, THING, 0, TRADE_BOARD, -1,
      { { "AZ ISTENEK ma nem fogadnak.", "Tegnap se akartak." },
        { "NE HAMUZZ a padlóra! A", "padló hamu." },
        { "REKORDKÍSÉRLET vasárnap.", "Hozz nagy hamutartót!" } } },

    // A kasztok mesterei Alsókortyban
    { "Pofon Piusz", 59, 41, KOBOLD(HORNED, BEANIE, 1, 3, ITEM_PLATE_BODY, 0), 0, TRADE_NONE, -1,
      { { "Béke veled! Állj egy kicsit", "közelebb, balra. Tökéletes." },
        { "A tenyerem a szívem. Csak", "gyorsabb." },
        { "Bocsánatot kérek. Előre.", "" } } },
    { "Céltalan Celeszta", 84, 41, KOBOLD(EARED, DREADS, 4, 0, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1,
      { { "Ki az? A hordó? Szervusz,", "hordó!" },
        { "Nem vagyok vak. A világ van", "rossz helyen." },
        { "Láttál egy nyilat? Kicsit", "öregebb, felfelé tart." } } },
    { "Láng Leopold", 61, 52, KOBOLD(SHAGGY, MOHAWK, 5, 1, ITEM_CLOTH_BODY, 0), 0, TRADE_NONE, -1,
      { { "Van tüzed? Nekem van.", "A hátamon. Oltsd el, kérlek." },
        { "A füst nem árt. Csak én", "ártok, általában." },
        { "Tudomány az, ami másodszorra", "is felrobban." } } },
    { "Dobos Dorottya", 82, 52, KOBOLD(SHAGGY, DREADS, 2, 2, ITEM_LEATHER_BODY, ITEM_CLOTH_HEAD), 0, TRADE_NONE, -1,
      { { "Ülj le! Oda ne, ott ül", "a dédnagybátyám." },
        { "Dédi üzeni, hogy sovány vagy.", "Bocs, csak közvetítek." },
        { "A halál nem a vége. Vasárnap", "akkor is ebéd van." } } },
    { "Senki Szabolcs", 58, 48, KOBOLD(EARED, BEANIE, 0, 2, ITEM_CLOTH_BODY, ITEM_LEATHER_HEAD), 0, TRADE_NONE, -1,
      { { "Te... engem nézel? Biztos,", "hogy nem a falat?" },
        { "Itt se vagyok. Ezt írd le,", "hogy később elhiggyem." },
        { "Tegnap szavaztunk rólam.", "Tartózkodtam." } } },
    { "Gránit Gréta", 85, 48, KOBOLD(HORNED, DREADS, 3, 2, ITEM_PLATE_BODY, ITEM_PLATE_HEAD), 0, TRADE_NONE, -1,
      { { "Állj. Jó. Továbbmehetsz.", "Szeretem ezt mondani." },
        { "A fal a legjobb barát. Mindig", "ott van, és nem kérdez." },
        { "Kilencszáz év, és egyszer se", "ültem le. Fáj is." } } },

    // Városi mesterek: naponta egy megrendelés minden mesterséghez
    { "Kovakő Kunó", 58, 239, KOBOLD(HORNED, MOHAWK, 2, 1, ITEM_LEATHER_BODY, 0), 0, TRADE_ORDERS, -1,
      { { "Az árnyéknak is kell csizma.", "Bal lábas." },
        { "Éjjel dolgozunk. Nappal félünk", "attól, mit csináltunk." },
        { "Megrendelés van. Kérdés nincs.", "Így szoktuk." } } },
    { "Mázas Margit", 53, 359, KOBOLD(SHAGGY, BEANIE, 4, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), 0, TRADE_ORDERS, -1,
      { { "Ami nem ehető, azt bevonjuk", "karamellel." },
        { "Kóstold meg a kalapácsot!", "Na? Diós." },
        { "Sietős a munka, ebédig kész", "kell lennie. Reggeliig is." } } },
    { "Fogaskerék Frici", 155, 45, KOBOLD(EARED, MOHAWK, 1, 0, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), 0, TRADE_ORDERS, -1,
      { { "Tízből kilenc gépem működik.", "A tizedik a tető volt." },
        { "Kell egy alkatrész. Nem tudom,", "mihez. Majd ahhoz." },
        { "Ha ketyeg, jó. Ha nem ketyeg,", "fuss." } } },
    { "Fércelt Ferenc", 98, 126, KOBOLD(HORNED, BEANIE, 5, 2, ITEM_CLOTH_BODY, 0), 0, TRADE_ORDERS, -1,
      { { "Minden zsebben van egy üzlet.", "A tiédben is, megnéztem." },
        { "Névtelen a megrendelő. Szőrös", "a keze, ennyit mondok." },
        { "Számla nincs. Cérna van.", "" } } },
    { "Homokóra Hajna", 163, 380, KOBOLD(EARED, DREADS, 3, 1, ITEM_LEATHER_BODY, ITEM_CLOTH_HEAD), 0, TRADE_ORDERS, -1,
      { { "Az időm homok. A kenyerem is.", "A szendvicsem is." },
        { "Hozz valamit, ami nem pereg!", "Könyörgök." },
        { "Kétszer mérek, aztán", "összeomlik." } } },
    { "Izzó Izidor", 166, 240, KOBOLD(SHAGGY, MOHAWK, 0, 3, ITEM_MAIL_BODY, 0), 0, TRADE_ORDERS, -1,
      { { "Ezt puszta kézzel csináltam.", "Azóta kampóm van." },
        { "Nem kell kesztyű! Kesztyű a", "gyávák keze!" },
        { "Meleg munka. A hideget", "hagytam a feleségemre." } } },
    { "Zúzmara Zelma", 246, 38, KOBOLD(HORNED, DREADS, 4, 2, ITEM_MAIL_BODY, ITEM_CLOTH_HEAD), 0, TRADE_ORDERS, -1,
      { { "... Megrendelés. ... Ott a", "papír. ... Köszönöm." },
        { "Kalapálni csak halkan.", "Párnával." },
        { "A jég a legtürelmesebb", "anyag. Utánam." } } },
    { "Kalapos Kelemen", 260, 455, KOBOLD(EARED, BEANIE, 2, 3, ITEM_CLOTH_BODY, ITEM_LEATHER_HEAD), 0, TRADE_ORDERS, -1,
      { { "Mi rendeljük, te hozod. A mi", "az én vagyok. Még." },
        { "A gomba nem szög, de tarts", "ott neki egy percet." },
        { "Nem kalap ez. A fejem.", "Nőtt." } } },
};
const int town_count = sizeof(npcs) / sizeof(npcs[0]);

static bool folk_near(int x, int z, int reach)
{
    for (int i = 0; i < town_count; i++)
    {
        int dx = npcs[i].x - x, dz = npcs[i].z - z;
        if (npcs[i].name[0] && dx * dx + dz * dz < reach * reach)
            return true;
    }
    return false;
}

void town_init(void)
{
    journal_folk(folk_near);
    static bool ready;
    for (int i = 0; i < town_count && !ready; i++)
        LAND_FIX(npcs[i]);
    ready = true;
}

enum { SECRETS = 8 };

static bool master(int trade) { return trade > TRADE_MASTER && trade < TRADE_MASTER + PROF_COUNT; }
static bool seller(int trade) { return trade == TRADE_PETS || trade == TRADE_PAINT || trade == TRADE_BAGS || trade == TRADE_TOOLS || trade >= TRADE_SHOP; }

static bool family_boss(int trade) { return trade >= TRADE_FAMILY && trade < TRADE_FAMILY + FAMILIES; }

static const Npc *open;
static uint8_t secrets;
static uint8_t visits[sizeof(npcs) / sizeof(npcs[0])];

static const NetReward *reward(int local)
{
    return &net_party()->rewards[local];
}

// Amit a lakók a népünkről mondanak, minden negyedik köszönéskor. Soronként: idegentől, sajáttól.
static const char *const *greeting(const Npc *npc)
{
    static const char *const jokes[BREED_COUNT][6][2] = {
        [BREED_HORNED] = {
            { "Szép agancs! Rátehetem a kalapom?", "Köszi. Meg a kabátom is." },
            { "Vigyázz az ajtóval, szarvas!", "A múltkor vitted a keretet is." },
            { "Fogja az a szarv az adást?", "Mert nálam sehol nincs térerő." },
            { "Szia, tesó! Vakarjuk össze?", "Csak a szarvunkat. Haverok közt." },
            { "Hallottad, mit mondott a tölgy?", "Semmit. De ahogy mondta!" },
            { "Agancstestvér! Neked olcsóbb.", "A fáknak drágább, tudják, miért." },
        },
        [BREED_SHAGGY] = {
            { "Szia! Vagy ez a hátad?", "Fordulj meg, ha szemből állsz." },
            { "Ne a szőnyegre ülj, bozontos!", "Múltkor kiporoltunk." },
            { "Van egy kis süti a bundádban.", "Meg egy kanál. Az az enyém." },
            { "Tesó! Cseréljünk bolhát!", "Az enyém már tud integetni." },
            { "Fázol? Én sem. Soha.", "Néha azért panaszkodom, udvariasságból." },
            { "Bozontos a bozontosnak bolhája.", "Vagyis ölelj meg, te állat!" },
        },
        [BREED_EARED] = {
            { "Nem kiabálok, jó? Látom a füled.", "SZIA! Bocs, megszokás." },
            { "Ha fúj a szél, te hova érsz?", "Kérdem, mert hoznál dohányt." },
            { "Hallottad, mit mondtam rólad?", "Persze hogy hallottad. Bocsánat." },
            { "Pszt! Hallod? Én is. Mi volt az?", "Ja, csak a gyomrom." },
            { "Fülestárs! Suttogok, úgyis érted:", "a sör ma langyos." },
            { "Te is hallod a szomszédot?", "Harminc éve ugyanazt a viccet meséli." },
        },
    };
    int at = npc - npcs, seen = visits[at], mine = reward(net_local_slot())->breed;
    if (seen < 2 || (seen + at) % 4 || mine >= BREED_COUNT)
        return npc->talk[(seen + 2) % 3];
    return jokes[mine][(npc->breed == mine ? 3 : 0) + (seen / 4 + at) % 3];
}

const Npc *town_find(const char *name)
{
    for (int i = 0; i < town_count; i++)
        if (!strcmp(npcs[i].name, name))
            return &npcs[i];
    return NULL;
}

// Kinél kezdődik és kinél ér véget: a nevek összevetése drága, ezért egyszer fut.
static uint8_t givers[QUEST_MAX], takers[QUEST_MAX];
_Static_assert(sizeof(npcs) / sizeof(npcs[0]) < 255, "A lakók sorszáma egy bájt");

static void find_hosts(void)
{
    static bool ready;
    for (int i = 0; i < quest_count && !ready; i++)
    {
        const Quest *q = quest_at(i);
        const Npc *giver = town_find(q->giver), *taker = town_find(q->taker);
        givers[q->id] = giver ? giver - npcs + 1 : 0;
        takers[q->id] = taker ? taker - npcs + 1 : 0;
    }
    ready = true;
}

static int my_level(void) { return reward(net_local_slot())->progress.level; }

static int host_of(int slot)
{
    int id = journal_mine.log[slot].id;
    return (journal_mine.log[slot].state & LOG_FAILED ? givers : takers)[id] - 1;
}

// Képkockánként egyszer elég megnézni, változott-e valami. Amíg senki nem jelez, mindig megnézi.
static enum { ALWAYS, LOOK, LOOKED } looked;
void town_tick(void) { looked = LOOK; }

// Lakónként a legfontosabb teendő. Csak akkor számolja újra, ha a napló vagy a szint változott.
static const uint8_t *tasks(void)
{
    static uint8_t found[sizeof(npcs) / sizeof(npcs[0])];
    static uint32_t seen;
    if (looked == LOOKED)
        return found; // Ebben a képkockában már megnézte
    looked = looked == LOOK ? LOOKED : looked;
    uint32_t sum = 2166136261u ^ my_level();
    for (unsigned i = 0; i < sizeof(Journal) / 4; i++)
        sum = (sum ^ ((const uint32_t *)&journal_mine)[i]) * 16777619u;
    int cls = reward(net_local_slot())->progress.class_id;
    sum = (sum ^ cls) * 16777619u;
    for (int land = 0; land < REALMS; land++)
        sum = (sum ^ renown_today(land)) * 16777619u;
    journal_be(cls);
    if (sum == seen)
        return found;
    seen = sum;
    find_hosts();
    memset(found, 0, sizeof(found));
    for (int i = 0; i < quest_count; i++)
    {
        int id = quest_at(i)->id;
        if (givers[id] && journal_offered(&journal_mine, id, my_level()))
            found[givers[id] - 1] = TASK_OFFERED;
    }
    for (int slot = 0; slot < LOG_ROOM; slot++)
    {
        const Quest *q = journal_at(&journal_mine, slot);
        int host = q ? host_of(slot) : -1, now = journal_ready(&journal_mine, slot) ? TASK_READY : TASK_WAITING;
        if (host >= 0 && found[host] < now)
            found[host] = now;
    }
    return found;
}

int town_task(const Npc *npc) { return npc >= npcs && npc < npcs + town_count ? tasks()[npc - npcs] : 0; }

const char *town_role(const Npc *npc)
{
    int task = town_task(npc);
    if (task == TASK_READY)
        return "? Jutalom";
    if (task == TASK_OFFERED)
        return "! Küldetés";
    const char *job = folk_job(npc->name);
    return job ? job : "Beszéd";
}

bool town_here(const Npc *npc) { return !quests_away(npc->name); }

const Npc *town_near(int x, int z)
{
    const Npc *best = NULL;
    int distance = 5; // Két mezőnél közelebb
    for (int i = 0; i < town_count; i++)
    {
        int dx = npcs[i].x - x, dz = npcs[i].z - z;
        if (dx < -2 || dx > 2)
            continue;
        if (dx * dx + dz * dz < distance && npcs[i].name[0] && town_here(&npcs[i]))
        {
            distance = dx * dx + dz * dz;
            best = &npcs[i];
        }
    }
    return best;
}

bool town_goal(int slot, int x, int z, int *to_x, int *to_z)
{
    const Quest *q = journal_at(&journal_mine, slot);
    const Npc *host = NULL;
    if (q && !journal_ready(&journal_mine, slot) && !(journal_mine.log[slot].state & LOG_FAILED))
    {
        if (quests_goal(slot, to_x, to_z))
            return true;
        if (q->kind != Q_ESCORT)
            return false; // Most nincs hova menni: bent van a csarnokban, vagy nincs esemény
        host = town_find(q->giver); // Kísérni innen kell
    }
    else if (q)
        host = town_find(journal_host(&journal_mine, slot));
    else if (!journal_used(&journal_mine))
    {
        // Üres naplóval a legközelebbi felkiáltójel a cél, ugyanazon a földrészen.
        const uint8_t *task = tasks();
        int best = 1 << 30;
        for (int i = 0; i < town_count; i++)
        {
            int a = npcs[i].x, b = npcs[i].z;
            if (task[i] != TASK_OFFERED)
                continue;
            if (indoor(b) && inner_gate(a, b) != inner_gate(x, z))
            {
                const Passage *gate = &gates[inner_gate(a, b)];
                a = gate->x;
                b = gate->z;
            }
            int far = (a - x) * (a - x) + (b - z) * (b - z);
            if (far < best && far < 400 * 400)
            {
                best = far;
                host = &npcs[i];
            }
        }
    }
    if (!host)
        return false;
    *to_x = host->x;
    *to_z = host->z;
    return true;
}

int town_secrets(void)
{
    return __builtin_popcount(secrets);
}

uint8_t town_memory(void) { return secrets; }

void town_remember(uint8_t found)
{
    secrets = found & ((1 << SECRETS) - 1);
}

int town_secret_count(void)
{
    return SECRETS;
}

// --- Párbeszéd -------------------------------------------------------------

// Ami a nála álló kobolddal elintézhető: előbb a jutalmak, aztán az újak, végül ami még
// folyamatban van. A végén jön a boltja.
static uint16_t pages[LOG_ROOM * 2];
static int page_count, page, pick;
static uint32_t heard[2][QUEST_MAX / 32]; // Ezt a párbeszédet már láttuk, kikapcsolásig

static int shown_quest(void) { return page < page_count ? pages[page] : 0; }
static int shown_slot(void) { return journal_slot(&journal_mine, shown_quest()); }

static void add_page(int id)
{
    if (page_count < (int)(sizeof(pages) / sizeof(pages[0])))
        pages[page_count++] = id;
}

static void find_pages(void)
{
    int me = open - npcs;
    page_count = page = pick = 0;
    find_hosts();
    if (open < npcs || me >= town_count)
        return;
    for (int slot = 0; slot < LOG_ROOM; slot++)
        if (journal_ready(&journal_mine, slot) && host_of(slot) == me)
            add_page(journal_mine.log[slot].id);
    for (int i = 0; i < quest_count; i++)
        if (givers[quest_at(i)->id] == me + 1 && journal_offered(&journal_mine, quest_at(i)->id, my_level()))
            add_page(quest_at(i)->id);
    // Akinek boltja is van, annál a folyamatban lévő feladat nem takarja el az árut.
    for (int slot = 0; slot < LOG_ROOM && (open->trade == TRADE_NONE || open->trade == TRADE_DRINK); slot++)
        if (journal_mine.log[slot].id && !journal_ready(&journal_mine, slot) && host_of(slot) == me)
            add_page(journal_mine.log[slot].id);
}

// A lakó hangján, amit épp mond: a jelenet sora, vagy a köszöntése.
static void speak(void)
{
    if (talk_active())
    {
        const DialogLine *said = talk_line();
        if (said && said->speaker)
            voice_say(said->speaker, said->text);
        return;
    }
    if (open)
        voice_say(open->name, greeting(open)[0]);
}

// A lap párbeszéde, ha még nem hallottuk.
static void open_page(void)
{
    int id = shown_quest(), slot = shown_slot();
    bool done = journal_ready(&journal_mine, slot);
    pick = 0;
    if (!id || journal_daily(&journal_mine, id) || (slot >= 0 && !done) || heard[done][id >> 5] >> (id & 31) & 1)
        return;
    heard[done][id >> 5] |= 1u << (id & 31);
    dialog_listen(reward(net_local_slot())->breed);
    if (talk_start(id, done))
        speak();
}

void town_open(const Npc *npc)
{
    open = npc;
    visits[npc - npcs]++;
    if (npc->secret >= 0)
        secrets |= 1 << npc->secret;
    find_pages();
    open_page();
    if (!talk_active())
        speak();
    else if (!talk_line()->speaker)
        voice_say(npc->name, "Hm."); // Leírással kezdődik a jelenete, de felfigyel rád
}

bool town_talking(void)
{
    return open;
}

bool town_close(void)
{
    bool was = open;
    market_close();
    open = NULL;
    craft_master_leave();
    talk_end();
    return was;
}

bool town_skip(void)
{
    if (talk_active())
    {
        talk_end();
        return true;
    }
    // Amit most nem kér, átlapozza. Az utolsó után a boltja jön, ha van neki.
    if (!open || page >= page_count || (page + 1 == page_count && open->trade == TRADE_NONE))
        return false;
    page++;
    open_page();
    return true;
}

void town_turn(int step)
{
    int slot = shown_slot();
    if (!talk_active() && open && journal_ready(&journal_mine, slot) && journal_at(&journal_mine, slot)->prize == PRIZE_CHOICE)
        pick = (pick + step + PRIZE_ITEMS) % PRIZE_ITEMS;
}

// Az ablak nyitva marad: jön a következő dolga.
static void next_task(void)
{
    find_pages();
    if (page_count && shown_slot() < 0)
        open_page();
    else if (page_count && journal_ready(&journal_mine, shown_slot()))
        open_page();
    else
        open = NULL;
}

// Hányadik városi mester: ennyiedik bit a napi leadások közt.
static int city_of(const Npc *npc)
{
    int city = 0;
    for (const Npc *n = npcs; n < npc; n++)
        city += n->trade == TRADE_ORDERS;
    return city;
}

static void order_talk(void)
{
    int city = city_of(open), day = daily_today(), skill = craft_mine.skill;
    if (!order_ready(city, day, &craft_mine))
        open = NULL;
    else if (!net_craft_busy() && order_finish(city, day, &craft_mine))
    {
        net_craft_action(ORDER, skill / 10, 0);
        panel_changed();
    }
}

int town_confirm(void)
{
    if (!open)
        return -1;
    if (talk_active())
    {
        if (!talk_next())
            town_skip(); // Vége: jön a feladat vagy a bolt
        speak();
        return -1;
    }
    int id = shown_quest(), slot = shown_slot();
    if (id && journal_ready(&journal_mine, slot))
    {
        if (quests_claim(slot, pick))
            next_task();
        return -1;
    }
    if (id && slot < 0)
    {
        int taken = quests_take(id);
        if (taken >= 0)
        {
            panel_track(taken);
            next_task();
        }
        return -1;
    }
    if (id && journal_mine.log[slot].state & LOG_FAILED)
    {
        journal_again(&journal_mine, slot);
        panel_track(slot);
        open = NULL;
        return -1;
    }
    if (id && open->trade == TRADE_NONE)
    {
        panel_track(slot);
        open = NULL;
        return -1;
    }
    if (open->trade == TRADE_BOARD)
    {
        open = NULL;
        jobs_ui_board();
        return -1;
    }
    if (open->trade == TRADE_SMITH)
        return UPGRADE;
    if (seller(open->trade))
    {
        market_open(open->trade == TRADE_PETS ? MARKET_PETS : open->trade == TRADE_PAINT ? MARKET_PAINT
                    : open->trade == TRADE_BAGS ? MARKET_BAGS : open->trade == TRADE_TOOLS ? MARKET_TOOLS
                    : open->trade - TRADE_SHOP);
        return -1;
    }
    if (family_boss(open->trade))
    {
        int family = open->trade - TRADE_FAMILY;
        open = NULL;
        mafia_ui_open(family, true);
        return -1;
    }
    if (open->trade == TRADE_ORDERS)
    {
        order_talk();
        return -1;
    }
    if (master(open->trade))
    {
        craft_master_accept(open->trade - TRADE_MASTER);
        return -1;
    }
    open = NULL;
    return -1;
}

int town_touch(int x, int y)
{
    if (talk_active() && (y < 119 || x >= 85))
        return town_confirm();
    if (talk_active())
    {
        town_skip();
        return -1;
    }
    if (y < 119)
    {
        // A felkínált tárgyak sorai.
        if (y >= 78 && y < 78 + PRIZE_ITEMS * 13)
            town_turn((y - 78) / 13 - pick);
        return -1;
    }
    if (x >= 85)
        return town_confirm();
    if (open->trade == TRADE_DRINK)
        return BUY_DRINK;
    if (!town_skip())
        open = NULL;
    return -1;
}

// Egy választható jutalom sora: neve, helye, a kasztnak valónál csillag.
static void draw_prize(int y, const Item *item, bool chosen, bool mine)
{
    static const char *const slots[SLOT_COUNT] = { [SLOT_WEAPON] = "fegyver", [SLOT_HEAD] = "fej", [SLOT_BODY] = "test", [SLOT_LEGS] = "láb",
                                                   [SLOT_HANDS] = "kéz", [SLOT_OFFHAND] = "bal kéz", [SLOT_RING] = "gyűrű", [SLOT_AMULET] = "nyaklánc" };
    const ItemDef *def = content_item(item->base_id);
    const char *slot = slots[def->slot] ? slots[def->slot] : "";
    ui_fill(8, y - 1, 240, 12, chosen ? DEEP : INK);
    if (chosen)
        ui_outline(8, y - 1, 240, 12, GOLD);
    label(12, y, item->rarity >= RARITY_HEROIC ? PLUM : BLUE, ui_name(def->name));
    char text[32];
    snprintf(text, sizeof(text), mine ? "neked való, %s" : "%s", slot);
    label(244 - ui_text_width(text), y, mine ? MINT : MUTE, text);
}

// Ha naponta újra kéri: elfelejtette, hogy egyszer már megcsináltuk.
static const char *const *again(int id, bool taken)
{
    static const char *const ask[][2] = {
        { "Szia! Ismerjük egymást? Mindegy.", "Volna egy vadonatúj problémám." },
        { "Képzeld, megint az van, ami tegnap.", "Mi volt tegnap? Na, az." },
        { "Ezt már kértem tőled? Biztos?", "Akkor tudod is, hogy kell." },
        { "Elszívtam a listát, amin rajta volt,", "hogy ez már kész. Újra!" },
        { "Tegnap megoldottad. Olyan jó volt,", "hogy visszacsináltam." },
    };
    static const char *const thank[2] = { "Várj, te ki vagy? Ja! Te vagy az!", "Holnap se fogok emlékezni rá." };
    return taken ? thank : ask[(id + daily_today()) % (sizeof(ask) / sizeof(ask[0]))];
}

void town_panel(int local)
{
    if (!open)
        return;
    if (talk_active())
    {
        talk_draw(open->name);
        return;
    }
    const NetReward *r = reward(local);
    int slot = shown_slot();
    const Quest *quest = quest_def(shown_quest());
    bool full = false; // Nincs hely a naplóban vagy a táskában: a szalag üzenete innen nem látszik
    bool taken = slot >= 0, ready = journal_ready(&journal_mine, slot), late = taken && journal_mine.log[slot].state & LOG_FAILED;
    const char *const *talk = greeting(open);
    const char *button = "Na, szevasz";
    bool daily = quest && journal_daily(&journal_mine, quest->id);
    if (daily)
        talk = again(quest->id, taken);
    char text[64], first[64], second[64], offer[64];

    wood(0, 156);
    label(10, 10, GOLD, open->name);
    snprintf(text, sizeof(text), "%d garas", r->garas);
    label(246 - ui_text_width(text), 10, MUTE, text);
    card(4, 25, 248, 34, SLATE);
    label(12, 30, PAPER, talk[0]);
    label(12, 43, PAPER, talk[1]);
    card(4, 62, 248, 54, INK);
    if (quest)
    {
        label(12, 66, GOLD, quest->title);
        int part, whole;
        journal_part(quest->id, &part, &whole);
        int n = snprintf(text, sizeof(text), "%s%d. szint%s", daily ? "napi, " : "", quest->level, quest->group ? ", csapat" : "");
        if (whole > 1 && !daily)
            snprintf(text + n, sizeof(text) - n, "  %d/%d", part, whole);
        label(244 - ui_text_width(text), 66, quest->level > r->progress.level + 2 ? ROSE : MUTE, text);
        Item item;
        if (ready && prize_item(quest, r->progress.class_id, 0, &item))
        {
            for (int i = 0; i < PRIZE_ITEMS && prize_item(quest, r->progress.class_id, i, &item); i++)
                draw_prize(78 + i * 13, &item, i == pick, i == 0);
            full = !craft_bag_room;
            button = full ? "Tele a táskád, üríts!" : "A   Ezt kérem";
        }
        else
        {
            label(12, 78, MUTE, quest->story);
            label(12, 90, late ? ROSE : MINT, late ? "Lejárt az idő. Még egyszer?" : quest->goal);
            if (taken && !ready && journal_need(quest))
                snprintf(text, sizeof(text), "%d / %d", journal_mine.log[slot].count, quest->count);
            else
                quests_reward(quest, text, sizeof(text));
            full = !taken && journal_used(&journal_mine) >= LOG_ROOM;
            label(12, 102, full ? ROSE : GOLD, full ? "Tele a naplód. Adj le vagy dobj el valamit!" : text);
            button = full ? "Tele a napló" : ready ? "A   Jutalom átvétele" : late ? "A   Újra!" : taken ? "A   Megyek már" : "A   Elvállalom";
        }
    }
    else if (open->trade == TRADE_SMITH)
    {
        label(12, 66, GOLD, "Fegyver nemesítése");
        label(12, 78, MUTE, "Egy fokkal ritkább és erősebb lesz.");
        if (r->rarity >= RARITY_LEGENDARY)
            label(12, 96, MINT, "Ennél jobb már nem lesz.");
        else
        {
            snprintf(text, sizeof(text), "Ára: %d garas", UPGRADE_PRICE(r->rarity));
            label(12, 96, r->garas >= UPGRADE_PRICE(r->rarity) ? MINT : ROSE, text);
            button = "A   Kalapáld";
        }
    }
    else if (seller(open->trade))
    {
        bool pets = open->trade == TRADE_PETS, paint = open->trade == TRADE_PAINT, bags = open->trade == TRADE_BAGS, tools = open->trade == TRADE_TOOLS;
        label(12, 66, GOLD, pets ? "Hátasok és kísérők" : paint ? "Festékek tégelyben" : bags ? "Hátizsákok" : tools ? "Varázstárgyak" : shop_name(open->trade - TRADE_SHOP));
        label(12, 82, MUTE, pets ? "Földön járók, repülők, hasznos társak."
              : paint ? "Páncélra, sisakra, csizmára, pajzsra."
              : bags ? "Nagyobb táska: több hely a zsákmánynak." : tools ? "Nem fogynak el, csak pihennek egy kicsit." : "Tíz tárgy, mindegyik szinthez kötve.");
        label(12, 98, MINT, pets ? "A gyorsabb hátas drágább."
              : paint ? "Festeni a Táska lapon, a babára bökve."
              : bags ? "Ami a régiben van, átkerül az újba." : tools ? "Tedd valamelyik gombra a térkép mellett!" : "A szám a tárgy szintje, alatta az ára.");
        button = "A   Mutasd az árut";
    }
    else if (family_boss(open->trade))
    {
        int family = open->trade - TRADE_FAMILY, trust = ties_mine.trust[family];
        label(12, 66, GOLD, family_name(family));
        snprintf(text, sizeof(text), "Neked: %s, bizalom: %+d", family_rank(trust), trust);
        label(12, 82, trust <= TRUST_FEUD ? ROSE : MINT, text);
        label(12, 98, MUTE, trust <= TRUST_FEUD ? "Nála lehet békét venni." : "Munka, védelem, feketepiac.");
        button = "A   Üzletről lenne szó";
    }
    else if (open->trade == TRADE_ORDERS)
    {
        int city = city_of(open), day = daily_today();
        Order order = order_at(city, day, &craft_mine);
        label(12, 66, GOLD, "A mai megrendelés");
        if (!craft_mine.prof)
        {
            label(12, 82, PAPER, "Előbb tanulj ki egy mesterséget!");
            label(12, 98, MUTE, "Alsókortyban hét mester is tanít.");
        }
        else if (order_done(city, day) || !order.count)
        {
            label(12, 82, MINT, "Mára ennyi volt, kösz!");
            label(12, 98, MUTE, "Holnap megint kell valami.");
        }
        else
        {
            int have = craft_have(&craft_mine, order.kind);
            bool done = have >= order.count;
            snprintf(text, sizeof(text), "%d / %d  %s", have > order.count ? order.count : have, order.count, ui_name(craft_kind_name(order.kind)));
            label(12, 82, done ? MINT : PAPER, text);
            snprintf(text, sizeof(text), "+%d garas  XP  +1 szint", order_garas(craft_mine.skill));
            label(12, 98, GOLD, text);
            button = done ? "A   Tessék, itt van" : "A   Szerzek";
        }
    }
    else if (master(open->trade))
    {
        craft_master_offer(open->trade - TRADE_MASTER, first, second, offer, sizeof(offer));
        if (craft_master_duty(open->trade - TRADE_MASTER))
        {
            const DutyDef *duty = duty_def(craft_mine.prof, duty_mine.step);
            snprintf(text, sizeof(text), "%d / %d", duty_mine.step + 1, DUTY_STEPS);
            card(4, 25, 248, 34, SLATE); // A mester a küldetésről beszél
            label(12, 30, PAPER, duty->story[0]);
            label(12, 43, PAPER, duty->story[1]);
            label(12, 66, GOLD, duty->title);
            label(244 - ui_text_width(text), 66, MUTE, text);
            label(12, 82, MINT, first);
            label(12, 98, GOLD, second);
        }
        else
        {
            label(12, 70, GOLD, first);
            label(12, 86, MINT, second);
        }
        button = offer;
    }
    else if (open->secret >= 0 && open->trade == TRADE_NONE)
    {
        label(12, 70, PLUM, "Titok");
        snprintf(text, sizeof(text), "%d / %d megvan", town_secrets(), SECRETS);
        label(12, 86, MINT, town_secrets() == SECRETS ? "Mind megvan. A kecske bólintott." : text);
    }
    else if (open->trade == TRADE_BOARD)
    {
        label(12, 66, GOLD, "Hirdetőtábla");
        label(12, 82, MUTE, "A környék apró bajai, cetlikre írva.");
        label(12, 98, MINT, "Mindig akad rajta új.");
        button = "A   Elolvasom";
    }
    else
        label(12, 82, MUTE, "Ennyit tudott mondani.");

    card(7, 119, 72, 31, SLATE);
    if (open->trade == TRADE_DRINK)
    {
        snprintf(text, sizeof(text), "Ital: %d", DRINK_PRICE);
        ui_text_center(43, 124, text, r->garas >= DRINK_PRICE && r->potions < DRINK_MAX ? PAPER : MUTE, false);
        snprintf(text, sizeof(text), "%d / %d", r->potions, DRINK_MAX);
        ui_text_center(43, 136, text, MUTE, false);
    }
    else
        ui_text_center(43, 129, page + 1 < page_count || (quest && open->trade != TRADE_NONE) ? "B   Más" : "B   Vissza", PAPER, false);
    card(85, 119, 164, 31, full ? SLATE : GOLD);
    ui_text_center(167, 129, button, full ? MUTE : NIGHT, false);
}

// --- Rajz ------------------------------------------------------------------

static void part(int x, int y, int z, int w, int h, int d, int top, int tile, rgb color)
{
    gfx_box(&(Box){ x, y, z, w, h, d, top, tile, tile, tile }, color);
}

static void draw_goose(int frame)
{
    rgb beak = RGB15(31, 16, 3);
    int nod = sinLerp(frame * 200 & 32767) / FX_ONE;
    part(-3, 0, 0, 2, 7, 3, 26, TILE_PLAIN, beak);
    part(3, 0, 0, 2, 7, 3, 26, TILE_PLAIN, beak);
    part(0, 6, -1, 7, 11, 11, 22, TILE_SNOW, WHITE);
    part(0, 14, 8, 2, 17, 2, 28, TILE_SNOW, WHITE);
    part(0, 29 + nod, 10, 4, 6, 5, 24, TILE_SNOW, WHITE);
    part(0, 30 + nod, 16, 2, 2, 4, 20, TILE_PLAIN, beak);
    part(9, 8, 2, 2, 9, 7, 30, TILE_LEATHER, RGB15(18, 10, 5)); // Aktatáska
}

static void draw_goat(void)
{
    rgb coat = RGB15(27, 26, 23), horn = RGB15(14, 12, 10);
    for (int x = -1; x <= 1; x += 2)
        for (int z = -1; z <= 1; z += 2)
            part(x * 5, 0, z * 9, 2, 11, 2, 30, TILE_HAIR, coat);
    part(0, 10, 0, 7, 11, 13, 29, TILE_HAIR, coat);
    part(0, 18, 14, 4, 12, 6, 24, TILE_HAIR, coat);
    part(0, 13, 19, 1, 6, 1, 10, TILE_HAIR, WHITE);
    for (int x = -1; x <= 1; x += 2)
    {
        part(x * 3, 29, 12, 1, 9, 2, 10, TILE_ROCK, horn);
        part(x * 4, 24, 18, 1, 2, 2, 32, TILE_PLAIN, RGB15(31, 25, 4)); // Néz
    }
}

// A pult majdnem akkora, mint egy kobold: aki mögötte áll, sámlin áll.
static int32_t floor_of(const Npc *npc, int32_t x, int32_t z)
{
    return world_height(x, z) + (world_prop(npc->x, npc->z + 1) == PROP_BAR ? FX(0.5) : 0);
}

static void draw_chest(void)
{
    rgb iron = RGB15(16, 16, 19);
    part(0, 0, 0, 14, 11, 9, 32, TILE_PLANKS, RGB15(27, 18, 10));
    part(0, 11, 0, 15, 7, 10, 22, TILE_PLANKS, RGB15(31, 21, 12));
    part(-9, 0, 0, 2, 18, 10, 24, TILE_PLATE, iron);
    part(9, 0, 0, 2, 18, 10, 24, TILE_PLATE, iron);
    part(0, 7, 10, 3, 6, 1, 32, TILE_PLATE, RGB15(31, 24, 6));
}

// A lakók előre elkészített alakjai: egy mozdulatlan, és messzire pár doboz.
#define LIVE  FX(5)
#define STILL FX(13)
typedef struct { GfxList still, far; } Shape;
static Shape shapes[sizeof(npcs) / sizeof(npcs[0])];

static bool outdated(const GfxList *list) { return !list_ready(list) || list->light != gfx_light(); }

static void draw_npc(const Npc *npc, int32_t x, int32_t z, int32_t face_x, int32_t face_z, int frame)
{
    int32_t y = floor_of(npc, x, z);
    int16_t yaw = npc->shape == LOOK_CHEST ? 0 : fx_heading(face_x - x, face_z - z);
    if (npc->shape == LOOK_KOBOLD)
    {
        int number = npc >= npcs && npc < npcs + town_count ? npc - npcs : 7;
        KoboldLook look = look_folk(npc->breed, npc->hair, npc->skin, number + npc->coat);
        Item worn[SLOT_COUNT] = { 0 };
        worn[SLOT_BODY] = (Item){ .base_id = npc->body, .rarity = npc->fame ? RARITY_HEROIC : 0 };
        worn[SLOT_HEAD].base_id = npc->head;
        if (npc->trade == TRADE_SMITH)
            worn[SLOT_WEAPON].base_id = ITEM_HAMMER;
        if (master(npc->trade))
            worn[SLOT_BODY].rarity = RARITY_RARE;
        for (int i = 0; i < SLOT_COUNT; i++)
            if (worn[i].base_id)
                item_set_seed(&worn[i], number * 13 + i);
        // Közelről mozog, távolabb egy mozdulatlan, előre elkészített alak áll helyette.
        int32_t away = fx_length(face_x - x, face_z - z);
        bool known = npc >= npcs && npc < npcs + town_count && list_works();
        if (away < LIVE || (!known && away < STILL))
        {
            kobold_draw(&look, worn, &(KoboldPose){ 0 }, x, y, z, yaw, frame + npc->x * 37);
            return;
        }
        // Egy képben egy részletes készül el. Amíg nincs kész, a messzi alakja áll ott.
        static int made;
        Shape *shape = &shapes[number];
        if (known && away < STILL && outdated(&shape->still) && made != frame)
        {
            made = frame;
            list_begin();
            kobold_draw(&look, worn, &(KoboldPose){ 0 }, gfx_origin[0], gfx_origin[1], gfx_origin[2], 0, npc->x * 37);
            list_end(&shape->still);
        }
        bool fine = known && away < STILL && list_ready(&shape->still);
        if (known && !fine && outdated(&shape->far))
        {
            list_begin();
            kobold_far(&look, worn);
            list_end(&shape->far);
        }
        glPushMatrix();
        gfx_translate(x, y, z);
        glRotateYi(yaw);
        if (known)
            list_draw(fine ? &shape->still : &shape->far);
        else
            kobold_far(&look, worn);
        glPopMatrix(1);
        return;
    }
    glPushMatrix();
    gfx_translate(x, y, z);
    glRotateYi(yaw);
    if (npc->shape == LOOK_GOOSE)
        draw_goose(frame);
    else if (npc->shape == LOOK_GOAT)
        draw_goat();
    else if (npc->shape == LOOK_CHEST)
        draw_chest();
    else
        part(0, 1, 0, 8, 4, 3, 32, TILE_PLATE, RGB15(20, 27, 31));
    glPopMatrix(1);
}

void town_push_out(int32_t *x, int32_t *z)
{
    for (int i = 0; i < town_count; i++)
    {
        if (npcs[i].shape == LOOK_NONE || npcs[i].shape == LOOK_HARMONICA)
            continue;
        int32_t dx = *x - npcs[i].x * FX_ONE - FX_ONE / 2, dz = *z - npcs[i].z * FX_ONE - FX_ONE / 2;
        if (dx > FX(1) || dx < -FX(1) || dz > FX(1) || dz < -FX(1))
            continue;
        int32_t distance = fx_length(dx, dz), limit = FX(0.65);
        if (distance >= limit || !town_here(&npcs[i]))
            continue;
        if (distance == 0)
            dz = distance = 1;
        *x += dx * (limit - distance) / distance;
        *z += dz * (limit - distance) / distance;
    }
}

void town_draw_one(const Npc *npc, int32_t x, int32_t z, int32_t face_x, int32_t face_z, int frame)
{
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(6) | POLY_FOG);
    draw_npc(npc, x, z, face_x, face_z, frame);
}

void town_draw(int32_t x, int32_t z, int frame)
{
    // Mindenki kint van, akit a köd nem takar. A névtáblát a nameplate rajzolja a végén.
    const Npc *talkable = town_near(x >> 12, z >> 12);
    int room = area_at(x >> 12, z >> 12).x;
    for (int i = 0; i < town_count; i++)
    {
        const Npc *next = &npcs[i];
        int32_t nx = next->x * FX_ONE + FX_ONE / 2, nz = next->z * FX_ONE + FX_ONE / 2;
        // A szobák egymás mellett vannak: a szomszédban lévő nem látszik át.
        if (next->shape == LOOK_NONE || fx_beyond(nx - x, nz - z, gfx_sight) || !gfx_visible(nx, nz, FX(2))
            || (indoor(next->z) && area_at(next->x, next->z).x != room) || !town_here(next))
            continue;
        glPolyFmt(POLY_ALPHA(31) | POLY_CULL_BACK | POLY_ID(6) | POLY_FOG);
        draw_npc(next, nx, nz, x, z, frame);
        if (!next->name[0])
            continue;
        char role = town_role(next)[0];
        int icon = role == '!' ? ICON_OFFER : role == '?' ? ICON_REWARD : next->trade != TRADE_NONE ? PLATE_MARK + mark_trade(next->trade) : 0;
        int32_t head = next->shape == LOOK_CHEST ? FX(0.8) : next->shape == LOOK_HARMONICA ? FX(0.5) : FX(1.65);
        nameplate_add(next->name, folk_job(next->name), nx, floor_of(next, nx, nz) + head, nz, RGB15(31, 30, 25),
                      next->fame || role == '!' || role == '?' ? RGB15(31, 22, 10) : next->trade != TRADE_NONE ? RGB15(14, 27, 31) : RGB15(22, 24, 22),
                      icon, next == talkable);
    }
}
