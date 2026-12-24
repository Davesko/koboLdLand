#include "town.h"

#include <nds.h>
#include <stdio.h>
#include <string.h>

#include "calling.h"
#include "content.h"
#include "craft_work.h"
#include "finale.h"
#include "folk.h"
#include "gfx.h"
#include "kobold.h"
#include "land.h"
#include "list.h"
#include "mafia_ui.h"
#include "market.h"
#include "marks.h"
#include "menu_style.h"
#include "nameplate.h"
#include "regions.h"
#include "talk.h"
#include "voice.h"
#include "world.h"

#define KOBOLD(breed, hair, skin, coat, body, head) \
    LOOK_KOBOLD, BREED_##breed, STYLE_##hair, skin, coat, body, head
#define THING LOOK_NONE, 0, 0, 0, 0, 0, 0
#define TOWNSFOLK -1, TRADE_NONE, -1
#define ONLY_SCENES { { NULL, NULL } } // Csak a content/dialogs.def jelenetei

Npc npcs[] = {
    { "Bögre Mama", IN_ROOM(TAVERN, 7, 2), KOBOLD(EARED, DREADS, 2, 0, ITEM_CLOTH_BODY, 0), LINE_MAIN, TRADE_NONE, -1,
      { { "Felébredtél, baszd meg. Kilenc napja", "a te lábad támasztja az ajtót." },
        { "Kaja nincs. Pia van. A számlád", "külön polcot kapott." },
        { "Ülj le, drágám. Arra ne. Arra se.", "Tudod mit? Állj." } } },
    { "Öreg Csikk", IN_ROOM(TOBACCO, 7, 1), KOBOLD(SHAGGY, BEANIE, 4, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), LINE_ROADS, TRADE_DRINK, -1,
      { { "Van tüzed? Nincs. Senkinek sincs.", "Azért minden reggel megkérdezem." },
        { "A sör öt garas, a szenteltvíz is.", "Ugyanabból a hordóból jön." },
        { "Egyszer a Lángról gyújtottam rá.", "Aznap született a fiam. Szarabb volt." } } },
    { "Tiszta Vazul", IN_ROOM(OFFICE, 7, 2), KOBOLD(HORNED, BEANIE, 0, 1, ITEM_LEATHER_BODY, 0), LINE_HUNT, TRADE_NONE, -1,
      { { "Jó napot. A lábát, ha kérhetem.", "Reggel óta harmadszor mosok fel." },
        { "Teát? Van kamilla, menta és csend.", "A csendet ajánlom." },
        { "Ez itt Etelka, a növényünk.", "Tizenkét év múlva megy nyugdíjba." } } },
    { "Magányos Dezső", IN_ROOM(GUILD, 7, 1), KOBOLD(HORNED, MOHAWK, 3, 3, ITEM_PLATE_BODY, 0), LINE_SQUAD, TRADE_NONE, -1,
      { { "Üdv a Társas Kalandorok Céhében!", "Egyedül alapítottam. Egyedül vagyok." },
        { "Ketten sokkal többet bírtok.", "Olvastam. Nekem nem volt kivel." },
        { "Ha eldőlsz, a társad állva felsegít.", "Én egyszer négy napig feküdtem." } } },
    { "Madame Puszedli", IN_ROOM(VELVET, 11, 7), KOBOLD(EARED, DREADS, 5, 3, ITEM_CLOTH_BODY, 0), LINE_VELVET, TRADE_NONE, -1,
      { { "Üdvözlöm. A vécé balra, a sírószoba", "jobbra. Ön, látom, jobbra jött." },
        { "Nálunk mindenki mindent elmond.", "Többnyire az anyjáról." },
        { "A könyvelésünk makulátlan.", "A vendégeinkről ugyanezt nem mondhatom." } } },
    { "Kormos Ilka", IN_ROOM(SMITHY, 8, 4), KOBOLD(SHAGGY, MOHAWK, 1, 2, ITEM_LEATHER_BODY, 0), -1, TRADE_SMITH, -1,
      { { "Hidegen kovácsolok, tűz nincs.", "Ordítok a vassal, amíg meg nem hajlik." },
        { "Add ide a fegyvered. Visszaadom.", "A múltkorit is vissza akartam." },
        { "Minél ritkább, annál drágább.", "Ez a fegyverre is igaz, meg rám is." } } },
    { "Kampó", 66, 47, LOOK_GOOSE, 0, 0, 0, 0, 0, 0, LINE_GOOSE, TRADE_NONE, -1,
      { { "Gá.", "" }, { "Gá, gá.", "" }, { "Gá?", "" } } },

    // A városlakók a kihűlt oszlopnál várják, hogy valaki végre rágyújtson.
    { "Rekedt Tódor", 71, 44, KOBOLD(SHAGGY, BEANIE, 3, 1, ITEM_LEATHER_BODY, 0), TOWNSFOLK,
      { { "Mindjárt begyullad. Érzem.", "Kilenc napja érzem." },
        { "Kétszer rálőttem egy tűzgolyót.", "Csak megsértődött." },
        { "Ne állj a szélbe.", "Milyen szél? Hát az enyém." } } },
    { "Füstös Mariska", 72, 43, KOBOLD(EARED, MOHAWK, 2, 0, ITEM_CLOTH_BODY, 0), TOWNSFOLK,
      { { "Ez nem sorállás. Ez hit.", "De én vagyok az első." },
        { "Az asszony otthon azt hiszi,", "dolgozom. Én vagyok az asszony." },
        { "Láttad a libát? Nekem is küldött", "levelet. Az állt benne, hogy gá." } } },
    { "Álmos Benő", 66, 35, KOBOLD(HORNED, BEANIE, 5, 1, ITEM_MAIL_BODY, ITEM_PLATE_HEAD), TOWNSFOLK,
      { { "Állj! Ki vagy? Jól van, menjél.", "Nekem csak az első felét tanították." },
        { "Északra bánya, délre temető.", "A legtöbben mindkettőt megjárják." },
        { "Nem alszom. Befelé őrködöm.", "" } } },
    { "Szotyis Terka", 63, 44, KOBOLD(EARED, BEANIE, 4, 2, ITEM_LEATHER_BODY, 0), TOWNSFOLK,
      { { "Friss gomba! Tegnap még beszélt.", "Ma már csak morog." },
        { "Kóstoló nincs. Aki kóstolt,", "az azóta a pult alatt lakik." },
        { "Ha venni nem akarsz, állj odébb.", "Eltakarod a legyeket." } } },

    // A mesterek a műhelyük mellett, lásd nodes.c.
    { "Süket Kázmér", 71, 58, KOBOLD(HORNED, MOHAWK, 1, 0, ITEM_LEATHER_BODY, 0), -1, TRADE_MASTER + PROF_SMITH, -1,
      { { "MIT MONDASZ? KOVÁCS AKARSZ LENNI?", "NEKEM IS OLYAN VOLT, HOGY EZT MONDTAD!" },
        { "HARMINC ÉVE ÜTÖM A VASAT!", "AZÓTA MINDENKI ILYEN HALKAN BESZÉL!" },
        { "NE KIABÁLJ, NEM VAGYOK SÜKET!", "NA, MIT KÉRSZ? HÁROM SÖRT?" } } },
    { "Nyolcujjú Edit", 75, 58, KOBOLD(EARED, MOHAWK, 4, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), -1, TRADE_MASTER + PROF_TINKER, -1,
      { { "Tíz ujjal kezdtem a szakmát.", "Szerintem ez nagyon jó arány." },
        { "Ha sistereg, dobd el.", "Ha nem sistereg, akkor már késő." },
        { "Láttad a bal cipőmet?", "Benne van a lábam is." } } },
    { "Csillogó Barna", 79, 58, KOBOLD(SHAGGY, DREADS, 5, 1, ITEM_CLOTH_BODY, 0), -1, TRADE_MASTER + PROF_JEWELER, -1,
      { { "Ezt a követ lenyeltem, hogy ellopjam.", "Most várunk. Üljél le." },
        { "A gyűrű örök. A házasság tizenegy nap.", "Visszaváltani nem lehet." },
        { "Ne lihegj az áruba!", "Jó, a zöldbe lehet. Az úgyis üveg." } } },
    { "Öltés Rozi", 84, 58, KOBOLD(EARED, DREADS, 2, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), -1, TRADE_MASTER + PROF_TAILOR, -1,
      { { "Állj egyenesen, méretet veszek.", "Te jó ég. Te tényleg így nézel ki?" },
        { "Ezt a nadrágot egy halott hordta.", "Még életében, nyugi. Mondjuk, abban halt meg." },
        { "Összevarrom, ami szétment.", "Házasságot nem vállalok." } } },
    { "Doktor Bugyborék", 69, 55, KOBOLD(HORNED, DREADS, 0, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), -1, TRADE_MASTER + PROF_ALCHEMIST, -1,
      { { "Ez gyógyital. Az meg vécétisztító.", "Vagy fordítva. Az egyiktől élsz." },
        { "Nem vagyok igazi doktor.", "A bugyborék viszont igazi." },
        { "Kóstold meg! Ha kék leszel,", "akkor sikerült a kék." } } },
    { "Véső Ödön", 78, 55, KOBOLD(SHAGGY, BEANIE, 3, 0, ITEM_CLOTH_BODY, 0), -1, TRADE_MASTER + PROF_RUNECARVER, -1,
      { { "Ez az ősi jel azt jelenti: HATALOM.", "Vagy azt, hogy FÜRDŐ. Kopott volt." },
        { "Rossz helyre ne véss vonalat.", "A sógorom azóta tyúk." },
        { "A rúna örök igazságot mond.", "Ezt a kocsmaajtóról másoltam." } } },
    { "Pacás Pista", 88, 57, KOBOLD(SHAGGY, BEANIE, 5, 1, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), -1, TRADE_PAINT, -1,
      { { "Ne dőlj neki. Az is friss. Az is.", "Az nem festék, az a kecske." },
        { "A Hősvér? Nem, azt nem árulom.", "Az a másik fickóban van. Szedd ki." },
        { "Kifestettem az egész házamat.", "Kiderült, hogy a szomszédé." } } },
    { "Zaftos Gizi", 62, 54, KOBOLD(SHAGGY, MOHAWK, 1, 2, ITEM_LEATHER_BODY, 0), -1, TRADE_MASTER + PROF_COOK, -1,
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
    { "Harangozó Piri", IN_ROOM(CATHEDRAL, 14, 4), KOBOLD(HORNED, DREADS, 4, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), -1, TRADE_SHOP + SHOP_CATHEDRAL, -1,
      { { "A Láng házában vagy. Halkan köhögj.", "Az orgona is asztmás." },
        { "Itt mindenki letérdel. Van, aki hisz,", "van, aki csak elejtette a csikket." },
        { "Kilenc napja üres az oltár.", "A perselybe viszont tettek gombot." } } },
    { "Részletes Lajos", 48, 81, KOBOLD(SHAGGY, DREADS, 5, 1, ITEM_CLOTH_BODY, 0), TOWNSFOLK,
      { { "Ez az Adósnegyed. Itt a szél is", "kölcsönbe fúj." },
        { "Csizmában lakom. Bal lábas.", "A jobbost elárverezték." },
        { "A Füstkapu magától nyílt a falban.", "Lakbért kértem tőle. Köhögött." } } },
    { "Iktató Olga", IN_ROOM(ARCHIVE, 12, 8), KOBOLD(EARED, BEANIE, 0, 2, ITEM_LEATHER_BODY, 0), TOWNSFOLK,
      { { "Itt minden tartozás megvan.", "A tiéd a hátsó három sor." },
        { "Csendet kérek. A számlák alszanak.", "Ha felébrednek, kamatoznak." },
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
      { { "Kilenc napja járom. A bal lábam", "már felmondott." },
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
    { "Nyihaha Ubul", 79, 47, KOBOLD(SHAGGY, DREADS, 1, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), -1, TRADE_PETS, -1,
      { { "Mind szelíd. Amelyik nem az,", "azt sárkányként árulom." },
        { "Próbakör nincs. A legutóbbi", "vevő azóta is köröz." },
        { "A gúnárt ne nézd a szemébe.", "Kampó sógora. Nyilvántart." } } },
    { "Rozsdás Rudi", IN_ROOM(SMITHY, 11, 8), KOBOLD(SHAGGY, BEANIE, 3, 0, ITEM_PLATE_BODY, 0), -1, TRADE_SHOP + SHOP_SMITHY, -1,
      { { "Ilka kalapál, én eladom.", "Fordítva egyszer próbáltuk. Leégtünk." },
        { "Ez a kard egy hősé volt.", "Vigyázz, a nyele még ragad tőle." },
        { "Garancia van. Ha meghalsz benne,", "hozd vissza." } } },
    { "Cérna Tivadar", IN_ROOM(TAILOR, 7, 4), KOBOLD(EARED, BEANIE, 0, 3, ITEM_CLOTH_BODY, 0), -1, TRADE_SHOP + SHOP_TAILOR, -1,
      { { "Ez a kabát öltöztet.", "A nadrágot külön kell megkérni." },
        { "Van kisebb is. Van nagyobb is.", "A te méreted sajnos nincs." },
        { "Kilenc napja varrom ezt a zsebet.", "Már nem tudom, melyik oldala a kint." } } },
    { "Félszemű Janka", IN_ROOM(BOWYER, 7, 4), KOBOLD(HORNED, MOHAWK, 4, 1, ITEM_LEATHER_BODY, 0), -1, TRADE_SHOP + SHOP_BOWYER, -1,
      { { "Célozni egy szemmel kell.", "Én ezt túl komolyan vettem." },
        { "Ez az íj magától céloz.", "Csak azt nem mondja meg, mire." },
        { "Ne pengesd! Megsértődik,", "és utána csak balra lő." } } },
    { "Szikra Aladár", IN_ROOM(MAGIC, 7, 4), KOBOLD(EARED, DREADS, 5, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), -1, TRADE_SHOP + SHOP_MAGIC, -1,
      { { "Ez a pálca kívánságot teljesít.", "Nem a tiédet." },
        { "Ne szólj hozzá a gömbhöz!", "Most békült ki a polccal." },
        { "A szemöldököm? Tegnap még megvolt.", "Ott a plafonon." } } },
    { "Karátos Gréta", IN_ROOM(JEWELER, 7, 4), KOBOLD(HORNED, DREADS, 2, 0, ITEM_CLOTH_BODY, 0), -1, TRADE_SHOP + SHOP_JEWELER, -1,
      { { "Valódi gyémánt. Nézd, karcolja", "az üveget. Jó, az én üvegszemem." },
        { "Ezt a gyűrűt négyszer hozták vissza.", "Mindig más ujjal." },
        { "Az amulett megvéd az átoktól.", "Az átok tartozék." } } },
    { "Lángos Atya", IN_ROOM(FIRE_TEMPLE, 14, 5), KOBOLD(HORNED, BEANIE, 1, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), -1, TRADE_SHOP + SHOP_FIRE_TEMPLE, -1,
      { { "Áldás, fiam. Az áldás ingyen van,", "a hozzá járó bot nem." },
        { "A láva szent. Egyszer beleléptem,", "azóta csak az egyik lábam hívő." },
        { "Gyónni jöttél? Várj, hívom", "a többieket is." } } },
    { "Üllő Bandi", IN_ROOM(FIRE_SMITH, 7, 4), KOBOLD(SHAGGY, MOHAWK, 5, 0, ITEM_PLATE_BODY, 0), -1, TRADE_SHOP + SHOP_FIRE_SMITH, -1,
      { { "Itt olyan meleg van, hogy a kard", "magától hajlik. Mindig rosszfelé." },
        { "Ezt lávában edzettem.", "A segédemet is. Egyik jobban sikerült." },
        { "Ne támaszkodj oda!", "Na. Most már támaszkodj." } } },
    { "Vegyes Vilma", IN_ROOM(FIRE_GOODS, 7, 4), KOBOLD(EARED, MOHAWK, 3, 1, ITEM_LEATHER_BODY, 0), -1, TRADE_SHOP + SHOP_FIRE_GOODS, -1,
      { { "Van minden. Ami nincs,", "az a hátsó sorban nincs." },
        { "Ezt cserébe kaptam egy fogért.", "Nem az enyémért." },
        { "Lejárt? Ez egy sisak.", "Jó, akkor féláron. Nem." } } },
    { "Halk Emánuel", IN_ROOM(ICE_TEMPLE, 14, 5), KOBOLD(SHAGGY, DREADS, 0, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), -1, TRADE_SHOP + SHOP_ICE_TEMPLE, -1,
      { { "Pszt. Itt csendben imádkozunk.", "A múltkori hangos még jégcsap." },
        { "Ez a buzogány a béke jelképe.", "Aki látta, utána csendben volt." },
        { "Tüsszenteni kint kell.", "A plafon is csak megfagyott víz." } } },
    { "Dermedt Dénes", IN_ROOM(ICE_SMITH, 7, 4), KOBOLD(HORNED, MOHAWK, 2, 1, ITEM_MAIL_BODY, ITEM_MAIL_HEAD), -1, TRADE_SHOP + SHOP_ICE_SMITH, -1,
      { { "Ne nyald meg a kardot!", "Kettő vevőm még mindig itt áll." },
        { "Hidegen edzett acél.", "Melegen nem is tudnám, nincs meleg." },
        { "A kalapács a kezemhez fagyott.", "Így legalább nem veszik el." } } },
    { "Prémes Piroska", IN_ROOM(FURRIER, 7, 4), KOBOLD(SHAGGY, BEANIE, 4, 3, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), -1, TRADE_SHOP + SHOP_FURRIER, -1,
      { { "Ez a bunda még szuszog.", "Az a jó bunda." },
        { "Saját szőr. Mármint az enyém.", "Tavasszal van leárazás." },
        { "Ebben nem fázol.", "Az előző gazdája sem panaszkodott." } } },
    { "Zúzmara Zita", IN_ROOM(HUT, 7, 4), KOBOLD(EARED, DREADS, 1, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), -1, TRADE_SHOP + SHOP_HUT, -1,
      { { "Csukd be az ajtót! Kiment", "a hideg, most hozhatom vissza." },
        { "Leves is van. Szeletelve adom.", "" },
        { "Tegnap járt itt valaki. Aztán", "kiderült, hogy tükör." } } },
    { "Bibircsók Böske", IN_ROOM(WITCH, 7, 4), KOBOLD(HORNED, DREADS, 3, 2, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), -1, TRADE_SHOP + SHOP_WITCH, -1,
      { { "Nem vagyok banya. A cégtábla", "volt ennyiért." },
        { "Ettől szerelmes lesz beléd.", "A bot. A bot lesz szerelmes." },
        { "Az üstben? Mosás van.", "Kóstolni azért lehet." } } },
    { "Salak Samu", IN_ROOM(LAVA_SMITH, 7, 4), KOBOLD(SHAGGY, MOHAWK, 2, 3, ITEM_PLATE_BODY, ITEM_PLATE_HEAD), -1, TRADE_SHOP + SHOP_LAVA_SMITH, -1,
      { { "Kemence nincs. Kinyitom az ablakot,", "és bejön a láva." },
        { "Ezt a páncélt még forrón vedd fel.", "Utána már nem jön le." },
        { "Három segédem volt.", "A meleg elvette a kedvüket." } } },
    { "Nyílhegy Nelli", IN_ROOM(GOLD_BOWS, 7, 4), KOBOLD(EARED, MOHAWK, 0, 1, ITEM_LEATHER_BODY, 0), -1, TRADE_SHOP + SHOP_GOLD_BOWS, -1,
      { { "Arany nyílvessző nincs.", "Mind visszajött, de nem kérdem honnan." },
        { "A mókusokra ne lőj.", "Ők itt a törzsvendégek." },
        { "Ez az íj háromszáz éves.", "A húrja tegnapi. A nadrágomból van." } } },
    { "Aranykezű Ottó", IN_ROOM(GOLD_SMITH, 7, 4), KOBOLD(HORNED, BEANIE, 4, 2, ITEM_MAIL_BODY, 0), -1, TRADE_SHOP + SHOP_GOLD_SMITH, -1,
      { { "Aranykezű? Bearanyoztattam.", "Azóta fogni nem tudok vele." },
        { "Itt még a levél is arany.", "Megpróbáltam vele fizetni. Kinevettek." },
        { "Ez a pajzs hívogatja a villámot.", "Nagyon jó a kapcsolatuk." } } },
    { "Pergő Pongrác", IN_ROOM(SAND_SMITH, 7, 4), KOBOLD(SHAGGY, DREADS, 1, 1, ITEM_LEATHER_BODY, 0), -1, TRADE_SHOP + SHOP_SAND_SMITH, -1,
      { { "Homok van a kardban, a levesben", "és a házasságomban is." },
        { "Ez a penge a sivatagban edződött.", "Ott felejtettem. Három évre." },
        { "Rázd ki a csizmád, mielőtt fizetsz.", "A homok is az enyém." } } },
    { "Szikkadt Szerafin", IN_ROOM(SAND_TEMPLE, 14, 5), KOBOLD(EARED, BEANIE, 5, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), -1, TRADE_SHOP + SHOP_SAND_TEMPLE, -1,
      { { "Az esőért imádkozunk. Sörért is,", "mert arra nagyobb az esély." },
        { "A szentelt víz elfogyott.", "Szentelt homok van. Dörzsöld be." },
        { "Negyven napja nem ittam.", "Vizet. Vizet nem ittam." } } },
    { "Alkudozó Ali", IN_ROOM(BAZAAR, 8, 6), KOBOLD(HORNED, MOHAWK, 0, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), -1, TRADE_SHOP + SHOP_BAZAAR, -1,
      { { "Neked, barátom, féláron!", "Az egész ár a duplája volt." },
        { "Ha most nem veszed meg, elviszi", "más. Ott áll. Az az unokaöcsém." },
        { "Ez a szőnyeg repül.", "Le kell dobni valahonnan." } } },
    { "Csepp Csongor", IN_ROOM(DEEP_SMITH, 7, 4), KOBOLD(EARED, DREADS, 2, 2, ITEM_PLATE_BODY, ITEM_PLATE_HEAD), -1, TRADE_SHOP + SHOP_DEEP_SMITH, -1,
      { { "Csepp. Csepp. Hallod?", "Hat éve hallom. Vegyél valamit." },
        { "Itt lent a rozsda is értékesebb.", "Rozsdásat kérsz, vagy nagyon rozsdásat?" },
        { "Világos van odafent?", "Ne mondd el. Csak elszomorít." } } },
    { "Spórás Sára", IN_ROOM(JUNGLE_SHOP, 7, 4), KOBOLD(SHAGGY, DREADS, 4, 0, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), -1, TRADE_SHOP + SHOP_JUNGLE_SHOP, -1,
      { { "Vettem egy mély levegőt a gombánál.", "Azóta ketten vagyunk idebent." },
        { "Ami pöttyös, azt ne edd meg.", "Ami nem, az meg fog téged." },
        { "Ez a tőr magától nőtt.", "Locsolni kell." } } },
    { "Emlék Elemér", IN_ROOM(SMOKE_SHOP, 7, 4), KOBOLD(HORNED, DREADS, 5, 3, ITEM_CLOTH_BODY, 0), -1, TRADE_SHOP + SHOP_SMOKE_SHOP, -1,
      { { "Emléket árulok. Ezt például", "te hagytad itt. Nem emlékszel?" },
        { "Minden darab füstből van.", "A pénzed is olyan lesz." },
        { "Voltál már itt. Vettél valamit.", "Vissza is hoztad." } } },
    { "Hamvas Hedvig", IN_ROOM(EMBER_SHOP, 7, 4), KOBOLD(SHAGGY, BEANIE, 1, 2, ITEM_MAIL_BODY, 0), -1, TRADE_SHOP + SHOP_EMBER_SHOP, -1,
      { { "Porolj le, mielőtt bejössz.", "Ne ide! Az a nagyapám." },
        { "Ez még langyos. A gazdája is.", "" },
        { "Itt minden leégett már egyszer.", "Ezért ilyen strapabíró." } } },
    { "Kormos Kata", IN_ROOM(FIRE_INN, 8, 2), KOBOLD(EARED, MOHAWK, 4, 2, ITEM_CLOTH_BODY, 0), -1, TRADE_DRINK, -1,
      { { "Megégett Macska, jó napot.", "A macska jól van. A konyha nem." },
        { "A sör itt magától forr.", "Fújd, mielőtt iszod." },
        { "Szoba van. Az ágy meleg.", "Az a baj, hogy nagyon." } } },
    { "Jégcsap Jenő", IN_ROOM(ICE_INN, 17, 2), KOBOLD(HORNED, BEANIE, 3, 1, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), -1, TRADE_DRINK, -1,
      { { "Lefagyott Farok. Ne kérdezd.", "Az enyém volt." },
        { "A pálinka nem fagy meg.", "Ezért tisztelem jobban, mint anyámat." },
        { "Ha ülve maradsz, odafagysz.", "Az ott a törzsasztal. Szó szerint." } } },
    { "Mókus Mihály", IN_ROOM(GOLD_INN, 11, 2), KOBOLD(SHAGGY, DREADS, 0, 0, ITEM_LEATHER_BODY, 0), -1, TRADE_DRINK, -1,
      { { "Részeg Mókus. A mókus lépett le", "a kasszával, én csak bérlem." },
        { "Makkpálinka. Az első pohár keserű.", "A másodikra nem emlékszik senki." },
        { "Fizetni lehet dióval is.", "Csak akkor harapni kell." } } },
    { "Száraz Szilvi", IN_ROOM(SAND_INN, 7, 2), KOBOLD(EARED, BEANIE, 2, 3, ITEM_CLOTH_BODY, 0), -1, TRADE_DRINK, -1,
      { { "Száraz Torok, tessék. Víz nincs.", "Kértek már. Kinevettük." },
        { "A teve is itt iszik.", "Kulturáltabban, mint te." },
        { "Árnyékért külön kell fizetni.", "A tiéd is az enyém itt." } } },
    { "Nyirkos Nándor", IN_ROOM(DEEP_INN, 16, 2), KOBOLD(HORNED, DREADS, 1, 1, ITEM_LEATHER_BODY, 0), -1, TRADE_DRINK, -1,
      { { "Csepegő Csap. Nem javítjuk meg.", "Az az egyetlen zene idelent." },
        { "Sötét sör van. Honnan tudnám,", "hogy tényleg az?" },
        { "Zárva tartani nem szoktunk.", "Nem tudjuk, mikor van este." } } },
    { "Kovász Karcsi", IN_ROOM(BAKERY, 7, 4), KOBOLD(SHAGGY, BEANIE, 5, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), -1, TRADE_NONE, -1,
      { { "Friss kenyér! Kilenc napja friss.", "Fegyvernek is jó." },
        { "A kemence nem hajlandó sütni.", "Azt mondta, kérjek bocsánatot." },
        { "Ez a kifli rád nézett.", "Mazsola. Remélem." } } },
    { "Gőzös Gedeon", IN_ROOM(BATH, 12, 11), KOBOLD(HORNED, MOHAWK, 2, 0, 0, 0), -1, TRADE_NONE, -1,
      { { "Törülköző nincs. Szemérem sincs.", "A gőz mindent eltakar." },
        { "A víz tiszta volt.", "Aztán bejött Nándi." },
        { "Buborékol? Az nem a víz.", "Az én hibám, elnézést." } } },
    { "Szomjas Szultán", IN_ROOM(PALACE, 12, 3), KOBOLD(EARED, DREADS, 3, 2, ITEM_CLOTH_BODY, ITEM_PLATE_HEAD), -1, TRADE_NONE, -1,
      { { "Én vagyok a sivatag ura!", "Ami azt illeti, homok ura vagyok." },
        { "Kétszáz szobám van. A vécét", "még mindig nem találom." },
        { "Kiürítettük a kincstárat.", "Kellett a hely a hordóknak." } } },
    { "Ezeréves Eugénia", IN_ROOM(OLD_TREE, 12, 7), KOBOLD(SHAGGY, DREADS, 4, 1, ITEM_CLOTH_BODY, 0), -1, TRADE_NONE, -1,
      { { "Ez a fa ezeréves. Én is.", "Együtt jártunk iskolába." },
        { "A fa suttog. Többnyire", "a szomszéd fát szidja." },
        { "Ne vésd bele a neved.", "Ő is beléd véste a magáét." } } },

    // Csak jelenetük van. Aki a történet mostani szakaszában nem beszél, az nincs is ott.
    { "Pernye Bódog", IN_ROOM(TAVERN, 4, 10), KOBOLD(SHAGGY, BEANIE, 5, 2, ITEM_LEATHER_BODY, 0), TOWNSFOLK, ONLY_SCENES },
    { "Koldus", 66, 44, KOBOLD(SHAGGY, BEANIE, 2, 2, 0, 0), TOWNSFOLK, ONLY_SCENES },
    { "Kidobó", 79, 43, KOBOLD(HORNED, MOHAWK, 0, 0, ITEM_PLATE_BODY, 0), TOWNSFOLK, ONLY_SCENES },
    { "Járókelők", 82, 44, KOBOLD(EARED, BEANIE, 0, 3, ITEM_CLOTH_BODY, 0), TOWNSFOLK, ONLY_SCENES },
    { "", 83, 43, KOBOLD(HORNED, DREADS, 5, 1, ITEM_LEATHER_BODY, 0), TOWNSFOLK, ONLY_SCENES }, // A másik járókelő
    { "Tábortűz", 52, 44, THING, TOWNSFOLK, ONLY_SCENES },
    { "Kiabálás", 68, 20, THING, TOWNSFOLK, ONLY_SCENES }, // A bánya felől, ahonnan még nem ébred fel

    // A főszál szereplői. Vazul a harmadik fejezet után másutt él, lásd stays.
    { "Sztrájkoló Sanyi", IN_ROOM(FORGE, 7, 5), KOBOLD(HORNED, MOHAWK, 1, 2, ITEM_LEATHER_BODY, ITEM_PLATE_HEAD), TOWNSFOLK,
      { { "Amíg élek, itt senki nem dolgozik!", "Előtte se nagyon szoktunk." },
        { "Három követelésünk van. A másodikat", "elfelejtettük. Azt különösen kérjük." },
        { "A sztrájk lényege a pihenés.", "Halálra dolgozom magam vele." } } },
    { "Hívő Huba", IN_ROOM(LOST_TEMPLE, 15, 14), KOBOLD(SHAGGY, BEANIE, 0, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), TOWNSFOLK,
      { { "Tisztaság veled, testvérem!", "Azért arra a szőnyegre ne lépj." },
        { "Naponta hétszer söprünk kelet felé.", "A szél nyugatról fúj. Ez a hit." },
        { "Az Írás szerint: Kérem a lábát.", "Kétezer oldalon át vitatjuk." } } },
    { "Szent Vazul", IN_ROOM(LOST_TEMPLE, 12, 6), KOBOLD(HORNED, BEANIE, 0, 1, ITEM_LEATHER_BODY, 0), TOWNSFOLK,
      { { "Kérem, ne térdeljen le.", "Most mostam fel ott." },
        { "Nem vagyok isten. Mondtam nekik.", "Azóta ez a tizenegyedik parancsolat." },
        { "Azért jöttem ide, hogy csend legyen.", "Kórust alapítottak nekem." } } },
    { "Fáradt Vazul", IN_ROOM(ICE_TEMPLE, 12, 6), KOBOLD(HORNED, BEANIE, 0, 1, ITEM_LEATHER_BODY, ITEM_CLOTH_HEAD), TOWNSFOLK,
      { { "Fagyott padlót nem lehet felmosni.", "Kipróbáltam. Négyszer." },
        { "Itt végre csend van. Rájöttem,", "hogy utálom a csendet." },
        { "Kér teát? Harapni kell, de tea.", "" } } },

    // A panel.c külön képernyőt nyit hozzá, lásd chest.h
    { "Közös láda", 64, 51, LOOK_CHEST, 0, 0, 0, 0, 0, 0, -1, TRADE_CHEST, -1,
      { { "Zárva. Belülről.", "" }, { "Zárva. Belülről.", "" }, { "Zárva. Belülről.", "" } } },

    // Titkok
    { "A kecske", IN_ROOM(TAVERN, 14, 11), LOOK_GOAT, 0, 0, 0, 0, 0, 0, -1, TRADE_NONE, 0,
      { { "(Néz.)", "" }, { "(Még mindig néz.)", "" }, { "(Pislogott. Vagy te pislogtál.)", "" } } },
    { "Nedves harmonika", IN_ROOM(TAVERN, 19, 7), LOOK_HARMONICA, 0, 0, 0, 0, 0, 0, -1, TRADE_NONE, 1,
      { { "Nedves. Nem kérdezed, mitől.", "Megkérdezed. Senki nem válaszol." },
        { "Magától szólt egyet.", "Mindenki elfordult." },
        { "Valaki kimosta.", "Azóta nedvesebb." } } },
    { "Feri, a gyakorlóbábu", 55, 46, THING, -1, TRADE_NONE, 2,
      { { "Feri rezzenéstelenül állja.", "Kilenc éve ő a hónap dolgozója." },
        { "A mellén cetli: ÜSS, DE KÖSZÖNJ.", "" },
        { "Szalmából van. Az öve valódi.", "Valaki hiányolja." } } },
    { "Lángoszlop", 70, 43, THING, -1, TRADE_NONE, 3,
      { { "Hideg. A tövében 2311 csikk van.", "Egyik sincs elszívva." },
        { "Odatartod a cigid. Semmi.", "Az oszlop mintha szégyellné." },
        { "Rákarcolták: ITT JÁRT A SÖTÉT.", "Alatta: ÉS SZARUL ÉREZTE MAGÁT." } } },
    { "A második zongora", 81, 46, THING, -1, TRADE_NONE, 4,
      { { "Ezen még van egy ép billentyű.", "Benne van a számlában." },
        { "Az első esett. Ezt utána dobták,", "hogy ne legyen egyedül." },
        { "A húrok közt valaki alszik.", "Letakarod." } } },
    { "Budi", 70, 3, THING, -1, TRADE_NONE, 5,
      { { "FOGLALT! KILENC NAPJA MONDOM!", "" },
        { "Bent valaki lapoz.", "Vastag könyv." },
        { "Az ajtón belülről felirat:", "SEGÍTSÉG, NINCS PAPÍR." } } },
    { "Hirdetőtábla", 67, 41, THING, -1, TRADE_NONE, 6,
      { { "SZÁMLA: 2 zongora, 1 ablak, 1 isten.", "Összesen 3412 garas. Borravaló nélkül." },
        { "ELVESZETT: becsület. A megtaláló", "tartsa meg. Bögre Mama" },
        { "TÁNCPARTNERT KERES egy kecske.", "Nem ő írta." } } },
    { "Etelka", IN_ROOM(OFFICE, 1, 2), THING, -1, TRADE_NONE, 7,
      { { "Páfrány. A névtábláján: főelőadó.", "" },
        { "A levelén pecsét: BEÉRKEZETT.", "" },
        { "Mintha intett volna.", "Hivatalosan nem tehet ilyet." } } },
    { "Réz Rudi", IN_ROOM(BELLS, 7, 3), KOBOLD(HORNED, MOHAWK, 3, 3, ITEM_PLATE_BODY, 0), TOWNSFOLK, ONLY_SCENES },
    { "Sós Lili", IN_ROOM(SALTS, 7, 3), KOBOLD(EARED, DREADS, 2, 0, ITEM_CLOTH_BODY, 0), TOWNSFOLK, ONLY_SCENES },
    { "Fényes Pál", IN_ROOM(PRISMS, 7, 3), KOBOLD(SHAGGY, BEANIE, 4, 2, ITEM_CLOTH_BODY, 0), TOWNSFOLK, ONLY_SCENES },
    { "Hatszoros Hugó", IN_ROOM(GUILD, 11, 6), KOBOLD(SHAGGY, MOHAWK, 5, 1, ITEM_MAIL_BODY, ITEM_CLOTH_HEAD), -1, TRADE_CALLING, -1,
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
    { "Suttogó Szilárd", 86, 117, KOBOLD(HORNED, BEANIE, 0, 0, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), -1, TRADE_FAMILY + FAMILY_HAND, -1,
      { { "Közelebb. Még. Most túl közel.", "A Csendes Kéz mindent hall." },
        { "Mi nem fenyegetünk senkit.", "Csak hangosan aggódunk érte." },
        { "Kézfogás van, nyugta nincs.", "A kezet néha visszaadjuk." } } },
    { "Kanalas Keresztély", 84, 130, KOBOLD(SHAGGY, MOHAWK, 1, 2, ITEM_LEATHER_BODY, 0), -1, TRADE_FAMILY + FAMILY_SPOON, -1,
      { { "Kóstold meg! A séf is ebben van.", "Mármint a keze munkája." },
        { "Az Olajos Kanál mindenhova befér.", "Kérdezd a polgármestert. Már nem ül." },
        { "Nagyanyám receptje szerint verünk:", "lassú tűzön, sokáig." } } },
    { "Selyem Szidónia", 97, 117, KOBOLD(EARED, DREADS, 5, 3, ITEM_CLOTH_BODY, 0), -1, TRADE_FAMILY + FAMILY_SOCK, -1,
      { { "Fél pár zoknit talált az ágyában?", "Az tőlünk volt. Az első levél." },
        { "Négy férjem volt, mind elesett.", "Ugyanazon a lépcsőn." },
        { "A Selyemzokni finom társaság.", "Nálunk a hullának is vasalt a gallérja." } } },
    { "Ponyva Pongrác", 97, 130, KOBOLD(HORNED, DREADS, 3, 1, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), -1, TRADE_SHOP + SHOP_BLACK, -1,
      { { "Ez? Leesett egy szekérről.", "A szekér is leesett. Eladó." },
        { "Garancia van. Garantálom,", "hogy nem láttál itt." },
        { "Ha a gazdája keresi, ne add oda.", "Még egyszer nem lopom el." } } },
    { "Vaksi Tanú", 90, 121, KOBOLD(SHAGGY, BEANIE, 4, 2, ITEM_CLOTH_BODY, 0), TOWNSFOLK,
      { { "Nem láttam semmit. Kétszer sem.", "Harmadszor is a kék kabátos volt." },
        { "Itt mindenki zsebe közös.", "A te erszényed épp nálam van. Volt." },
        { "Tizenhat perben tanúskodtam.", "Mindig a rossz oldalon ültem." } } },
    // Alsókorty főterén, a kihűlt oszloptól délre
    { "Batyus Böbe", 71, 49, KOBOLD(EARED, DREADS, 3, 2, ITEM_LEATHER_BODY, ITEM_LEATHER_HEAD), -1, TRADE_BAGS, -1,
      { { "Minden belefér. A férjem is.", "Kedd óta keresem benne." },
        { "Ez a zsák vízálló, tűzálló.", "Csak a cipzár nem. Meg az alja." },
        { "Nagyobb kell? Mindenkinek azt mondják.", "Nekem bezzeg elhiszik." } } },
    { "Hókusz Hubert", 65, 50, KOBOLD(HORNED, BEANIE, 5, 3, ITEM_CLOTH_BODY, ITEM_CLOTH_HEAD), -1, TRADE_TOOLS, -1,
      { { "A köpeny láthatatlanná tesz.", "Hármat adtam el. Egyet se láttam azóta." },
        { "A patkó mindent odahúz hozzád.", "A volt nejemet is. Vigyázz vele." },
        { "Az Ugrókő garantáltan előre visz.", "Hogy ott mi van, az a te bajod." } } },
};
const int town_count = sizeof(npcs) / sizeof(npcs[0]);

void town_init(void)
{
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

// Amit most mond. A Lángoszlop a történet végén már nem hideg.
static const char *const *greeting(const Npc *npc)
{
    static const char *const burning[3][2] = {
        { "Ég. Végre.", "A 2311 csikk egyszerre izzik." },
        { "Odatartod a cigid.", "Elsőre meggyullad." },
        { "A régi karcolás alatt új sor van:", "ITT JÁRT A TŰZ IS. BAZMEG." },
    };
    int turn = (visits[npc - npcs] + 2) % 3;
    return finale_done() && !strcmp(npc->name, "Lángoszlop") ? burning[turn] : npc->talk[turn];
}

static int main_stage(void)
{
    const Journal *j = &reward(net_local_slot())->journal;
    dialog_choices(j->choice, journal_harsh(j));
    return j->stage[LINE_MAIN];
}

int town_line(const Npc *npc, const Journal *journal)
{
    int best = -1, rank = 0;
    if (npc->shape == LOOK_CHEST || !npc->name[0])
        return -1;
    for (int line = 0; line < LINES; line++)
    {
        // Akinek boltja is van, annál a folyamatban lévő feladat nem takarja el az árut.
        int now = journal_ready(journal, line) ? 3 : journal_offered(journal, line) ? 2
                  : journal_taken(journal, line) && (npc->trade == TRADE_NONE || npc->trade == TRADE_DRINK) ? 1 : 0;
        if (now > rank && !strcmp(journal_host(journal, line), npc->name))
        {
            rank = now;
            best = line;
        }
    }
    return best;
}

const char *town_role(const Npc *npc,const Journal *journal)
{
    int line=town_line(npc,journal);
    if(line>=0 && journal_ready(journal,line)) return "? Jutalom";
    if(line>=0 && !journal_taken(journal,line)) return "! Küldetés";
    if(npc->trade==TRADE_CALLING)
    {
        const Progress *p=&reward(net_local_slot())->progress;
        return calling_ready(&calling_mine,p->class_id)?"? Jutalom":
               calling_offered(&calling_mine,p->class_id,p->level)?"! Küldetés":folk_job(npc->name);
    }
    const char *job=folk_job(npc->name);
    return job?job:"Beszéd";
}

// Vazul négy helyen lakik a történetben, egyszerre csak az egyiken.
static const struct { const char *name; uint8_t first, last; } stays[] = {
    { "Tiszta Vazul", 0, CH_SAND - 1 }, { "Szent Vazul", CH_JUNGLE + 6, CH_ICE },
    { "Fáradt Vazul", CH_ICE + 7, STAGES - 1 }, { "Tiszta Vazul", STAGES, 255 },
};

static bool stays_here(const Npc *npc, int stage)
{
    bool moves = false;
    for (unsigned i = 0; i < sizeof(stays) / sizeof(stays[0]); i++)
        if (!strcmp(npc->name, stays[i].name))
        {
            moves = true;
            if (stage >= stays[i].first && stage <= stays[i].last)
                return true;
        }
    return !moves;
}

bool town_here(const Npc *npc)
{
    if (!npc->name[0])
        return true;
    // Az összes jelenetet végignézni drága, és csak új szakasznál változik.
    static uint8_t known[sizeof(npcs) / sizeof(npcs[0])];
    static int stage = -1;
    int i = npc - npcs;
    if (npc < npcs || i >= town_count)
        return true;
    if (stage != main_stage())
    {
        stage = main_stage();
        memset(known, 0, sizeof(known));
    }
    if (!known[i])
        known[i] = 1 + (npc->talk[0][0] ? stays_here(npc, stage) : dialog_present(npc->name, stage));
    return known[i] == 2;
}

const Npc *town_near(int x, int z)
{
    const Npc *best = NULL;
    int distance = 5; // Két mezőnél közelebb
    for (int i = 0; i < town_count; i++)
    {
        int dx = npcs[i].x - x, dz = npcs[i].z - z;
        if (dx * dx + dz * dz < distance && npcs[i].name[0] && town_here(&npcs[i]))
        {
            distance = dx * dx + dz * dz;
            best = &npcs[i];
        }
    }
    return best;
}

const Npc *town_giver(const Journal *journal, int line)
{
    const char *host = journal_host(journal, line);
    for (int i = 0; i < town_count; i++)
        if (!strcmp(npcs[i].name, host))
            return &npcs[i];
    return &npcs[0];
}

bool town_goal(const Journal *journal, int line, int *x, int *z)
{
    const Quest *quest = journal_current(journal, line);
    if (!quest)
        return false;
    bool taken = journal_taken(journal, line) && !journal_ready(journal,line);
    const Npc *host = town_giver(journal, line);
    *x = host->x;
    *z = host->z;
    if (!taken)
        return true;
    journal_spot(journal, line, x, z);
    // A tetem, amit még át kell kutatni.
    const CraftSeat *seat = &net_party()->craft.seats[net_local_slot()];
    if (quest->mob && seat->body == quest->mob && journal_game(journal, line))
    {
        *x = seat->body_x / 16;
        *z = seat->body_y / 16;
    }
    // A futó világesemény helye, ha arra vár.
    const HappenView *event = &net_party()->live.happen;
    if (quest->mob == KILL_EVENT && event->kind && event->kind != HAPPEN_MERCHANT)
    {
        *x = event->x / 16;
        *z = event->y / 16;
    }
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
    if (open && open->talk[0][0])
        voice_say(open->name, greeting(open)[0]);
}

static int told; // A főszál állása, amikor utoljára jelenetet kerestünk

void town_open(const Npc *npc)
{
    open = npc;
    told = main_stage();
    visits[npc - npcs]++;
    if (npc->secret >= 0)
        secrets |= 1 << npc->secret;
    talk_start(npc->name, main_stage(), !npc->talk[0][0]);
    if (talk_active() && !talk_line()->speaker)
        voice_say(npc->name, "Hm."); // Leírással kezdődik a jelenete, de felfigyel rád
    else
        speak();
}

// Leadott feladat után az ablak nyitva marad: az új szakasz jelenete a
// következő feladat elé kerül.
bool town_follow(void)
{
    if (!open || talk_active() || told == main_stage())
        return false;
    told = main_stage();
    bool fresh = talk_start(open->name, told, false);
    if (fresh)
        speak();
    return fresh;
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
    if (!talk_active())
        return false;
    talk_end();
    if (!open->talk[0][0])
        open = NULL;
    return true;
}

// A kasztküldetés elvállalása vagy leadása. Hamis, ha nincs mit.
static bool calling_talk(void)
{
    const Progress *p = &reward(net_local_slot())->progress;
    if (calling_ready(&calling_mine, p->class_id))
    {
        // Az egyedi tárgy ne a földre essen: előbb legyen helye.
        if (calling_room && !net_craft_busy())
        {
            net_craft_action(CALLING, calling_mine.step, 0);
            calling_finish(&calling_mine, p->class_id);
        }
        return true;
    }
    if (!calling_offered(&calling_mine, p->class_id, p->level))
        return false;
    calling_mine.taken = 1;
    return true;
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
    const NetReward *r = reward(net_local_slot());
    int line = town_line(open, &r->journal);
    if (line >= 0 && journal_ready(&r->journal, line))
        // A párbeszéd nyitva marad: jön a következő feladat. Dönteni csak bökéssel lehet.
        return journal_current(&r->journal, line)->options[0] ? -1 : CLAIM + line;
    if (line >= 0 && !journal_taken(&r->journal, line))
    {
        open = NULL;
        return ACCEPT + line;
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
    if (open->trade == TRADE_CALLING && calling_talk())
        return -1;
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
    if (town_skip())
        return -1;
    if (y < 119)
        return -1;
    const Journal *j = &reward(net_local_slot())->journal;
    int line = town_line(open, j);
    if (line >= 0 && journal_ready(j, line) && journal_current(j, line)->options[0])
    {
        if (!net_craft_busy())
            net_craft_action(CLAIM + line, x >= 128, 0);
        return -1;
    }
    if (x >= 85)
        return town_confirm();
    if (open->trade == TRADE_DRINK)
        return BUY_DRINK;
    open = NULL;
    return -1;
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
    int line = town_line(open, &r->journal);
    const Quest *quest = line < 0 ? NULL : journal_current(&r->journal, line);
    bool taken = journal_taken(&r->journal, line < 0 ? 0 : line);
    bool ready = line >= 0 && journal_ready(&r->journal, line);
    const char *const *talk = greeting(open);
    if (quest && line == LINE_VELVET && quest->mob >= MOB_ECHO && quest->mob <= MOB_PRISM)
    {
        static const char *const lines[3][3][2] = {
            {{"A poharak maguktól csörögnek.","Kongó az. Elhallgattatod?"},
             {"Rudi a harangöntödében vár.","Ő tudja, hol nem ér a hullám."},
             {"Hallod? Én se. Végre csend!","Tessék, ez a te részed."}},
            {{"Eltűnt az összes ezüstkanál.","Nyomozz a Sókatlanban!"},
             {"Sós Lili a sópárolóban dolgozik.","Kérdezd a zöld kanálról."},
             {"Visszajött a szakács köténye.","A kanál árát is kifizetem."}},
            {{"Kialudt a legfényesebb csillag.","Visszahoznád a Törött Égboltról?"},
             {"Pál a prizmaműhelyben vár.","Ő látta utoljára a tolvajt."},
             {"Megint fény van a tetők fölött.","Ma este a ház vendége vagy."}}
        };
        talk=lines[quest->mob-MOB_ECHO][ready?2:taken?1:0];
    }
    const char *button = "Na, szevasz";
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
        label(12, 78, MUTE, quest->story);
        // A fejezet döntése a cél helyén: két egyforma gomb, csak bökésre.
        bool decide = ready && quest->options[0];
        label(12, 90, decide ? ROSE : MINT, decide ? "Te döntesz. Bökj rá! Számítani fog." : quest->goal);
        if (taken)
            snprintf(text, sizeof(text), "%d / %d", r->journal.count[line], quest->count);
        else
            snprintf(text, sizeof(text), "+%d XP   +%d garas%s", quest->xp, quest->garas,
                     quest->gift == GIFT_UNIQUE ? "   egyedi fegyver" : quest->gift ? "   felszerelés" : "");
        label(12, 102, GOLD, text);
        if (decide)
        {
            for (int i = 0; i < 2; i++)
            {
                card(7 + i * 123, 119, 119, 31, i ? DEEP : GOLD);
                ui_text_center(66 + i * 123, 129, quest->options[i], i ? PAPER : NIGHT, false);
            }
            return;
        }
        button = ready ? "A   Jutalom átvétele" : taken ? "A   Megyek már" : "A   Elvállalom";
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
    else if (open->trade == TRADE_CALLING)
    {
        const Progress *p = &r->progress;
        const CallingDef *def = calling_def(p->class_id, calling_mine.step);
        bool done = calling_ready(&calling_mine, p->class_id), offered = calling_offered(&calling_mine, p->class_id, p->level);
        if (!def)
        {
            label(12, 70, GOLD, "Kitanultad a kasztodat.");
            label(12, 86, MINT, "Nálam eddig ez senkinek nem jött össze.");
        }
        else if (!calling_mine.taken && !offered)
        {
            label(12, 70, GOLD, def->title);
            snprintf(text, sizeof(text), "Gyere vissza a %d. szinten.", calling_level(calling_mine.step));
            label(12, 86, MINT, text);
        }
        else
        {
            card(4, 25, 248, 34, SLATE);
            label(12, 30, PAPER, def->story[0]);
            label(12, 43, PAPER, def->story[1]);
            snprintf(text, sizeof(text), "%d / %d", calling_mine.step + 1, CALLING_STEPS);
            label(12, 66, GOLD, def->title);
            label(244 - ui_text_width(text), 66, MUTE, text);
            calling_goal(def, first, sizeof(first));
            snprintf(text, sizeof(text), "%s %s", first, ui_name(calling_target(def)));
            label(12, 82, MINT, text);
            if (calling_mine.taken && !done)
                snprintf(second, sizeof(second), "%d / %d", calling_mine.count, def->count);
            else
                calling_reward(p->class_id, calling_mine.step, second, sizeof(second));
            label(12, 98, GOLD, second);
            button = done ? calling_room ? "A   Kész, itt vagyok" : "Tele a táskád" : offered ? "A   Elvállalom" : "A   Megyek már";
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
    else if (open->secret >= 0)
    {
        label(12, 70, PLUM, "Titok");
        snprintf(text, sizeof(text), "%d / %d megvan", town_secrets(), SECRETS);
        label(12, 86, MINT, town_secrets() == SECRETS ? "Mind megvan. A kecske bólintott." : text);
    }
    else
        label(12, 82, MUTE, open->line < 0 ? "Ennyit tudott mondani." : journal_current(&r->journal, open->line)
              ? "Később lesz még dolgom neked." : "Nincs több feladat.");

    card(7, 119, 72, 31, SLATE);
    if (open->trade == TRADE_DRINK)
    {
        snprintf(text, sizeof(text), "Ital: %d", DRINK_PRICE);
        ui_text_center(43, 124, text, r->garas >= DRINK_PRICE && r->potions < DRINK_MAX ? PAPER : MUTE, false);
        snprintf(text, sizeof(text), "%d / %d", r->potions, DRINK_MAX);
        ui_text_center(43, 136, text, MUTE, false);
    }
    else
        ui_text_center(43, 129, "B   Vissza", PAPER, false);
    card(85, 119, 164, 31, GOLD);
    ui_text_center(167, 129, button, NIGHT, false);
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
        worn[SLOT_BODY] = (Item){ .base_id = npc->body, .rarity = npc->line >= 0 ? RARITY_HEROIC : 0 };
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
        // A town_here az összes jelenetet átnézi, ezért csak a közelieknél fut.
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
    const Journal *journal = &reward(net_local_slot())->journal;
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
        char role = town_role(next, journal)[0];
        int icon = role == '!' ? ICON_OFFER : role == '?' ? ICON_REWARD : next->trade != TRADE_NONE ? PLATE_MARK + mark_trade(next->trade) : 0;
        int32_t head = next->shape == LOOK_CHEST ? FX(0.8) : next->shape == LOOK_HARMONICA ? FX(0.5) : FX(1.65);
        nameplate_add(next->name, folk_job(next->name), nx, floor_of(next, nx, nz) + head, nz, RGB15(31, 30, 25),
                      next->line >= 0 || role == '!' || role == '?' ? RGB15(31, 22, 10) : next->trade != TRADE_NONE ? RGB15(14, 27, 31) : RGB15(22, 24, 22),
                      icon, next == talkable);
    }
}
