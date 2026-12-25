// A döntések szövege és jutalma. A sorrend a mentés része: új csak a végére jöhet.
// Egy küldetés nem lehet egyszerre döntés és következmény, a tests/fates_test.c nézi.

#include "craft.h"
#include "fates.h"
#include "mafia_ties.h"

#define GARAS(pct) { .garas = pct }
#define MATS(kind, count) { .mat = MAT_##kind, .n = count }
#define TRUST(who, by) { .family = FAMILY_##who, .trust = by }
#define NEEDS_PICK(fate, k) .after = fate, .pick = k

const FateDef fate_defs[FATES] = {
    { 4, 5, "Álmos Benő", "Az alvó őr", { "Benő aludt az őrségben. Mama tudni", "akarja, ki engedte be a kecskét." }, {
        { "Hallgatok róla", "Benő tartozni fog. Mama gyanakodni.", SOUL_HEART,
          .now = GARAS(0), .later = GARAS(50), .item = ITEM_FATE_NAP,
          .echo = { "Benő tudja, hogy fedezted. Neked adja", "az őrségi gyűrűjét. Úgyis csak aludt", "benne. Meleg, és kicsit nyálas." },
          .greet = { "Te nem köptél be. Azóta nyugodtabban", "alszom. Szolgálatban is." } },
        { "Beköpöm Mamánál", "Mama fizet a hírért. Benő miattad lesz ébren.", SOUL_PURSE,
          .now = GARAS(120), .later = GARAS(0), .item = ITEM_FATE_WHISTLE,
          .echo = { "Benőt sípra fogták: óránként fújnia", "kell. Hozzád vágta. Fájt. De most már", "a tiéd." },
          .greet = { "Áruló. Tizenkilenc órája ébren", "vagyok. Kettőt látok belőled, geci." } } } },
    { 7, 10, "Kovász Karcsi", "Az utolsó élesztő", { "Maradt egy falat az élő tésztából.", "Pislog. Karcsi nem látta meg." }, {
        { "Hazaviszem és etetem", "Szeretetből még sosem lett baj. Kelésből már igen.", SOUL_HEART,
          .now = MATS(SLIME, 2), .later = MATS(TRUFFLE, 2),
          .echo = { "A kis tészta megismerte az anyját, és", "kitúrt neked két szarvasgombát.", "Karcsi sírt. A tészta is, de az kelt." },
          .greet = { "Hogy van az unokám? Eszik rendesen?", "Ne adj neki cukrot, megkergül." } },
        { "Eladom Mamának", "Mama szerint kitűnő sűrítő. Karcsi szerint gyilkosság.", SOUL_PURSE,
          .now = GARAS(100), .later = MATS(SPOTCAP, 3),
          .echo = { "Karcsi az étlapon talált rá. Azóta nem", "köszön, csak hozzád vágott három", "gombát. Legalább friss." },
          .greet = { "Megettétek. Köretnek.", "Nem beszélek veled. Kifli?" } } } },
    { 13, 15, "Kampó", "Tojásadó", { "Négy adóív van nálad. Kampó neve áll", "rajtuk, és egy szörnyű szám." }, {
        { "Elégetem őket", "Kampó nem felejt. Az adóhivatal sem, de az lassabb.", SOUL_HEART,
          .now = GARAS(0), .later = MATS(FEATHER, 6),
          .echo = { "Gá. Kampó hat tollat rakott eléd, a", "saját seggéből. Libáéknál ez a", "legnagyobb kitüntetés." },
          .greet = { "Gá!", "(Ez most kedves volt.)" } },
        { "Beadom Olgának", "Olga jutalékot fizet. Kampó pedig harap.", SOUL_PURSE,
          .now = GARAS(100), .later = GARAS(20),
          .echo = { "Kampót megadóztatták: heti két tojás.", "Kan létére. A visszatérítés nálad", "landolt. Ő is, csőrrel előre." },
          .greet = { "Gá. Gá, gá. GÁ.", "(Ezt nem fordítom le.)" } },
        { "Átírom Olga nevére", "Ebből vagy nagy röhögés lesz, vagy per.", SOUL_TRICK,
          .now = GARAS(30), .later = GARAS(90),
          .echo = { "Olga megadóztatta önmagát, fellebbezett,", "majd elutasította. A vesztegetési pénzt", "véletlenül neked küldte." },
          .greet = { "Gá, gá, gá, gá!", "(Röhög. A libák is tudnak.)" } } } },
    { 31, 33, "Kérges Kelemen", "A te hited", { "Mindkét szekta azt lesi, melyik úton", "indulsz el. Válassz, mielőtt mondanád." }, {
        { "A világ kör alakú", "Kelemen megkönnyezi. Dorka köp egyet.", SOUL_HEART,
          .now = MATS(GREENBEARD, 3), .later = GARAS(30), .item = ITEM_FATE_CIRCLE,
          .echo = { "Kelemen felavatott: háromszor körbe-", "futottál egy fát, aztán hánytál. A", "gyűrű az övé volt. Meg az övé lesz." },
          .greet = { "Testvérem a körben! Merről jössz?", "Mindegy, úgyis visszaérsz." } },
        { "A világ egyenes ág", "Dorka igazat ad. Kelemen átkot mond, de csak kicsit.", SOUL_TRICK,
          .now = MATS(COPPER, 3), .later = GARAS(30), .item = ITEM_FATE_BRANCH,
          .echo = { "Dorka egy ágat akasztott a nyakadba.", "Nem egyenes. Ezt ne mondd neki. Az", "előző, aki mondta, most kerítés." },
          .greet = { "Nem baj, hogy ők kellettek. A kör", "végén úgyis itt kötsz ki." } } } },
    { 52, 53, "Répa Rezső", "Sztrájkkassza", { "Kész a transzparens. Zita és Rezső", "ugyanakkor nyújtja feléd a kezét." }, {
        { "Bedobok a kasszába", "Most semmit sem kapsz. De a hóember sosem felejt.", SOUL_HEART,
          .now = GARAS(0), .later = MATS(ICEBEET, 6),
          .echo = { "Győzött a sztrájk! A hóemberek orrot", "gyűjtöttek neked. Hatot. Ne kérdezd,", "kié volt. Nézz az arcukba." },
          .greet = { "Elvtárs! Neked mindig jut répa.", "A sajátom, de szívesen." } },
        { "Beállok hóembernek", "Zita dupla bért ad a sztrájktörőnek. Hideg munka.", SOUL_PURSE,
          .now = GARAS(130), .later = GARAS(0),
          .echo = { "Rezső megtudta, ki állt be a helyére.", "Nem haragszik. Csak minden este az", "ablakod alatt áll. Szó nélkül." },
          .greet = { "Nézd már, a sztrájktörő.", "Hideg van? Remélem, bazmeg." } } } },
    { 75, 77, "Rezzenő Regő", "Aláírt névtelen", { "Kálmán a levelet forgatja. Kérdi, ki", "írta. Alul ott a név. Nem veszi észre." }, {
        { "Nem mondok semmit", "Két rettegő szomszéd békéje rajtad áll.", SOUL_HEART,
          .now = GARAS(0), .later = GARAS(40), .item = ITEM_FATE_BELL,
          .echo = { "Regő rájött, hogy fedezted. Neked adta", "a csengőt, amit ijedtében szokott", "rázni. Most kézzel remeg." },
          .greet = { "Te hallgattál. Ez gyanús. Vagyis", "szép. Szépen gyanús." } },
        { "Megmutatom az aláírást", "Kálmán hálás lesz, és tízszer éberebb.", SOUL_TRICK,
          .now = GARAS(70), .later = GARAS(0), .item = ITEM_FATE_LENS,
          .echo = { "Kálmán azóta csak Regőt figyeli. A", "régi lencséjét neked adta: azzal", "téged nézett. Zuhanyzás közben is." },
          .greet = { "Tudom, hogy elmondtad. Ő mondta.", "Most már ő is retteg. Köszi." } } } },
    { 99, 101, "Dagadt Dömötör", "Kém a konyhában", { "Hortenzia félrenéz. Ott a receptje az", "asztalon. Dömötör ezért ölni tudna." }, {
        { "Lemásolom Dömötörnek", "Jól fizet. A tortáját is te kóstolod majd.", SOUL_PURSE,
          .now = GARAS(100), .later = GARAS(20),
          .echo = { "A két torta azért nőtt össze, mert", "ugyanaz a recept. Dömötör tudja, hogy", "tudod. Hallgatási pénz." },
          .greet = { "Pszt! A receptről egy szót se.", "Van torta. Mindig van torta." } },
        { "Hamisat viszek neki", "Só cukor helyett. Hortenzia nevetne, ha tudná.", SOUL_TRICK,
          .now = GARAS(50), .later = MATS(DEVILPEPPER, 5),
          .echo = { "Dömötör megette mind a tizenkét sós", "emeletet, és díjat adott magának.", "Hortenzia paprikát küldött érte." },
          .greet = { "Az a recept.. zseniális volt.", "Három napja iszom rá a vizet." } },
        { "Szólok Hortenziának", "Becsületes dolog. Ezért itt nem szokás fizetni.", SOUL_HEART,
          .now = GARAS(0), .later = MATS(ANGELHAIR, 1),
          .echo = { "Hortenzia angyalszőrt rejtett a", "szeletedbe. Dömötör is kért, de ő", "lenyelte. Boldog volt." },
          .greet = { "Elárultál a borosnál! Na jó, ülj le.", "Haragudni csak evés után tudok." } } } },
    { 123, 125, "Kopó Kornél", "A tanú rajza", { "A tanú bóbiskol. Te viszont felismerted", "a rajzon a Csendes Kéz emberét." }, {
        { "Az igazi arcot rajzolom", "Kornél ügye ezen áll. De a Kéz is olvas újságot.", SOUL_HEART,
          .now = TRUST(HAND, -10), .later = GARAS(40), .item = ITEM_FATE_FACE,
          .echo = { "Kornél kiragasztotta a képet. Este nyolc", "legény jött érte. Most már te is tudod,", "hogy néz ki a valódi arc. Verve." },
          .greet = { "A kobold hű volt a rajzhoz. Az eső", "esett. Bent is. Szar a tetőm." } },
        { "Kap egy bajuszt", "A Kéz hálás lesz. Szilárd ezt később szóba hozza.", SOUL_TRICK,
          .now = TRUST(HAND, 10), .later = GARAS(20), .item = ITEM_FATE_SMUDGE,
          .echo = { "A bajuszos arcot fél város kereste.", "Három péket letartóztattak. Kornél", "neked adta a képet: ne lássa többé." },
          .greet = { "A bajuszos nyom zsákutca volt.", "Mint az életem. Whiskyt?" } } } },
    { 126, 129, "Kanalas Keresztély", "Nagyanyó titka", { "Összeállt a recept. Három család adna", "érte bármit. Nálad van. Egyedül vagy." }, {
        { "Csak Keresztélyé", "A becsület ízlik neki. A többieknek kevésbé.", SOUL_HEART,
          .now = TRUST(SPOON, 10), .later = MATS(BOSSHEART, 1),
          .echo = { "Az ebéden Keresztély felállt, és rád", "ivott. Aztán egy szívet tett eléd. Azt", "mondja, kacsa. Nem kacsa." },
          .greet = { "Nagyanyám tisztelne téged. Ha élne,", "lelőne, de tisztelettel." } },
        { "Másolat Szidóniának", "A Zokni készpénzben fizet, a Kanál szemmel tart.", SOUL_PURSE,
          .now = { .garas = 100, .family = FAMILY_SOCK, .trust = 10 }, .later = GARAS(20),
          .echo = { "Szidónia ugyanazt a szószt hozta az", "ebédre, zokniban szűrve. Keresztély", "mindenkire gyanakszik. Rád is." },
          .greet = { "Valaki eladta a receptet. Nem mondom,", "hogy te. Csak nézlek." } },
        { "Szilárdnak suttogom el", "A bajusz óta bízik benned. Más erről nem tudhat.", SOUL_TRICK, NEEDS_PICK(7, 2),
          .now = TRUST(HAND, 15), .later = MATS(TEARDIAMOND, 1),
          .echo = { "Szilárd megkóstolta a szószt, és sírt.", "Hang nélkül. A könnye megkövült, azt", "neked adta. Erről nem beszélünk." },
          .greet = { "Szilárd túl sokat mosolyog mostanában.", "Te tudsz valamit, geci." } } } },
    { 147, 149, "Pörgő Pepita", "Forró tanulság", { "Bandi már a szájához emeli a kávét.", "Szólsz neki, hogy robban?" }, {
        { "Szólok", "Bandi hálás. Pepita szerint elrontod a kísérletet.", SOUL_HEART,
          .now = GARAS(20), .later = GARAS(20), .item = ITEM_FATE_BEAN,
          .echo = { "Bandi gyűrűbe foglalta az egyetlen", "szemet, ami nem robbant fel. Pepita", "szerint még meggondolhatja magát." },
          .greet = { "Szóltál neki! Pedig úgy vártam! Nem", "baj! Van másik! VAN MÁSIK!" } },
        { "Végignézem", "A tudomány áldozatot kér. Bandi vasgyomrú.", SOUL_TRICK,
          .now = MATS(EMBER_ORE, 2), .later = GARAS(10), .item = ITEM_FATE_CUP,
          .echo = { "Bandi három napig dolgozott megállás", "nélkül, aztán a falnak ment. A csésze", "azóta is remeg. A tiéd lett." },
          .greet = { "LÁTTAD? Átment a falon! KÉTSZER!", "Írd fel! Vagy ne! Kérsz egyet?" } } } },
};
