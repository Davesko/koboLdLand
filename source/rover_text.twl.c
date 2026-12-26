// A kalandorok szövegei a DSi többletmemóriájában, mert a DS mód memóriájába nem férnek be.
// A sorrend a rover_ties.c táblájáé és a DEED_ / ROVE_ listáké, a tests/rovers_test.c ellenőrzi.
#include "rover_text.h"

#include <stddef.h>

#include "rovers.h"

static const RoverSaid greets[ROVERS][TONES] = {
    { // Csorba Csaba
        { { "Csaba vagyok. A kardom csorba.", "A fogam is. Egy fal volt mindkettő." } },
        { { "Na, te! Neked fenntartottam egy ütést!", "Nem rád. Veled. Úgy értem, közösen." } },
        { { "Veled nem beszélek. Meg is mondom,", "miről nem: mindenről." } },
    },
    { // Nyűgös Nóra
        { { "Fáj a lábam, vizes a zoknim,", "és a nyúl visszalőtt. Neked mi bajod?" } },
        { { "Végre valaki, akinek panaszkodhatok!", "Ülj le. Hosszú lista." } },
        { { "Jaj, ne. Pont most, amikor", "majdnem elmúlt a fejfájásom." } },
    },
    { // Pernye Pista
        { { "Láttad az előbb azt a robbanást?", "Nem? Akkor nem én voltam." } },
        { { "Neked megmutatom az új varázslatomat.", "Hátrébb. Még. A folyón túlra." } },
        { { "Nálad van a szemöldököm?", "Mert valakinél van, és rád tippelek." } },
    },
    { // Kotyvasz Kata
        { { "Kóstold meg ezt! Ne a színét nézd.", "Meg ne szagold. Meg ne kérdezd." } },
        { { "Megmaradt neked egy kanállal.", "A többieknek már kinőtt tőle a foga." } },
        { { "Neked is főztem valamit.", "Azt ott, ami épp a fazekat eszi." } },
    },
    { // Suhanc Samu
        { { "Nem voltam itt. Te sem láttál.", "Szia, amúgy." } },
        { { "Megjöttél! Már majdnem kiraboltalak,", "aztán láttam, hogy te vagy az." } },
        { { "Ne nézz így. A zsebed nyitva volt.", "Az gyakorlatilag meghívó." } },
    },
    { // Fal Ferenc
        { { "Falnak vettek fel. Ötéves próbaidő,", "és szélcsendben is állni kell." } },
        { { "Melléd bármikor odaállok.", "Óradíjban. De szívből." } },
        { { "Rád nem támaszkodhatok, rám meg", "ne támaszkodj. Friss a festés." } },
    },
    { // Balta Bözsi
        { { "Kinek a feje ez a kezemben?", "Kérdezem, mert ő nem mondja meg." } },
        { { "Gyere, van itt pár pofa, akit", "neked tartogattam. Az egyik meleg." } },
        { { "Tudod, mi a különbség közted", "meg egy fa közt? A fát sajnálom." } },
    },
    { // Célzó Cili
        { { "Jó lövő vagyok. A baj csak az,", "hogy mindig mást találok el." } },
        { { "Örülök, hogy élsz! Tegnap arra", "lőttem, amerre mentél. Megkönnyebbültem." } },
        { { "Ne mozogj. Komolyan ne mozogj.", "Így legalább biztosan melléd lövök." } },
    },
    { // Hályog Huba
        { { "Jó napot, asszonyom! Vagy uram.", "Vagy bokor. Elnézést, nagy a füst." } },
        { { "A hangodról megismerlek, barátom!", "Te vagy a... ne mondd... a szekrény." } },
        { { "Pont az orrod elé nézek mérgesen.", "Ha mégsem, akkor fordulj arra." } },
    },
    { // Pálinkás Pál
        { { "Gyógyító vagyok. Ez itt a gyógyszer.", "Hat után beteg lettem tőle, de derűs." } },
        { { "Te vagy a kedvenc betegem!", "Mert te még visszajársz. A többi fekszik." } },
        { { "Neked is adok egy pohárral.", "Külsőleg. A szemedbe." } },
    },
    { // Zsebes Zsófi
        { { "Három garas, hogy köszönök. Szia.", "Most már tartozol." } },
        { { "Neked ingyen köszönök. Ne terjeszd,", "tönkremegy az üzlet." } },
        { { "A te neved nálam piros tollal", "szerepel. A tollat is te állod." } },
    },
    { // Gödör Gizi
        { { "Vigyázz, gödör! Hoppá. Mindegy,", "a következőnél előbb szólok." } },
        { { "Ástam neked egyet. Kényelmes,", "déli fekvésű. Nem sürgetlek." } },
        { { "Neked mélyebbet ástam.", "És nem raktam mellé létrát." } },
    },
    { // Rozsda Rezső
        { { "Ez a páncél még a nagyapámé volt.", "Ő is benne van valahol." } },
        { { "Neked szívesen csikorgok!", "Hallod? Ez az üdvözlő csikorgás." } },
        { { "Miattad ázott meg a vállvértem.", "Nem tudom, hogyan. De miattad." } },
    },
    { // Tévedő Tivadar
        { { "Ez itt a Tengerfenék, ugye?", "Mert akkor remekül bírom a levegőt." } },
        { { "Megtaláltalak! Mondjuk a kocsmát", "kerestem, de te is jó vagy." } },
        { { "Miattad tévedtem el. Azt mondtad:", "egyenesen. Fal volt. Átmentem." } },
    },
    { // Izzó Ilona
        { { "Bocs, ha meleg van, én vagyok az.", "A ruhám? Az ideiglenes." } },
        { { "Hozzád odabújnék, de a múltkori", "barátom azóta is parázslik." } },
        { { "Csak hogy tudd, most én vagyok", "a higgadt. Nézd, alig füstöl a hajam." } },
    },
    { // Mumus Máté
        { { "Bú! ...Bocsánat. Ez a munkám.", "Igazából nagyon örülök." } },
        { { "Neked nem bú. Neked: szia.", "Ezt senkinek se mondd el." } },
        { { "Bú. És ezt most komolyan is", "gondolom. Egy kicsit sírtam miattad." } },
    },
};

#define TWO(a, b, c, d) { { { a, b } }, { { c, d } } }
static const RoverSaid recalls[DEEDS][2] = {
    [DEED_AIDED] = TWO("A múltkor te ütötted, én kiabáltam.", "Jó csapat voltunk.",
                       "Emlékszel, amikor együtt vertük őket?", "Én azóta mindenkinek úgy mesélem: egyedül."),
    [DEED_LIFTED] = TWO("Te szedtél össze a földről! Azóta", "kétszer estem el. Rád gondoltam.",
                        "Ha te nem vagy, még mindig ott fekszem.", "Bár a kilátás szép volt."),
    [DEED_LEFT] = TWO("Láttam a cipőd, ahogy elsétált mellettem.", "Szép cipő. Rohadj meg benne.",
                      "Feküdtem. Te néztél. Aztán mentél.", "A csigák legalább megálltak."),
    [DEED_LOOTED] = TWO("Te turkáltál a zsebemben, amíg feküdtem!", "Ájult voltam, nem hülye!",
                        "Vidd vissza a garasom! A zsebkendőt", "megtarthatod. Láttam, mit csináltál vele."),
    [DEED_INSULTED] = TWO("Amit anyámról mondtál, az fáj.", "Főleg, mert ő is ezt mondja.",
                          "Azóta gondolkodom a visszavágáson.", "Megvan: te is az vagy."),
    [DEED_SMOKED] = TWO("A múltkori cigi óta keresem a lábam.", "Megvan, csak nem ismer meg.",
                        "Szívtunk egyet, és megértettem mindent.", "Mire leírtam volna, megettem a papírt."),
    [DEED_LENT] = TWO("Tudom, tudom, a garasaid. Megvannak!", "Majdnem mind. Szinte egy helyen.",
                      "Nem felejtettem el a tartozást.", "Pedig igyekeztem."),
    [DEED_REPAID] = TWO("Mi már kvittek vagyunk. Furcsa érzés.", "Kérnék is kölcsön, hogy elmúljon.",
                        "Megadtam a pénzed, és kiestem a hitelből.", "Senki sem köszön azóta."),
    [DEED_STOLEN] = TWO("Hogy kerül hozzám a pénzed? Hát,", "ezt én is a zsebemtől kérdezném.",
                        "Nem loptam. Őrzöm. Nagyon messze tőled,", "és közben fogy."),
    [DEED_SETTLED] = TWO("Visszaadtam, jó? Azóta tisztességes", "vagyok. Szörnyű. Mindenki lát.",
                         "Rájöttél a múltkor. Ügyes.", "Azóta lassabban nyúlkálok feléd."),
    [DEED_GIFT] = TWO("Megvan még, amit adtam?", "Kérem vissza. Viccelek. Vagy nem?",
                      "Remélem, örültél az ajándéknak.", "Azóta keresi a gazdája."),
};

// A névtábla keskeny: legfeljebb húsz betű.
static const char *const busy[ROVE_ACTS][3] = {
    [ROVE_FIGHT] = { "Harapni ér?", "Mindjárt győzök!", "Csak taps kell!" },
    [ROVE_WALK] = { "Erre volt a kocsma", "Rövidítek. Megint.", "Balra. Vagy amarra." },
    [ROVE_REST] = { "Öt perc. Tegnap óta.", "Ez most stratégia.", "Csak a szemem pihen." },
    [ROVE_SMOKE] = { "Imádkozom. Majdnem.", "Ez az utolsó. Mára.", "Hosszú ima lesz." },
    [ROVE_GATHER] = { "Ez biztos ehető.", "Gyere már ki!", "Jó lesz valamire." },
    [ROVE_DOWN] = { "Segítség! Vagy sör!", "Nem fekszem. Lesek.", "Hívj egy sámánt!" },
    [ROVE_FLEE] = { "Taktikai rohanás!", "Vigyétek őt!", "Mindjárt jövök! Nem!" },
};

static const RoverSaid news[ROVER_NEWS] = {
    { { "%s egy bokorral vitatkozott.", "Vesztésre állt. A bokornak igaza volt." } },
    { { "%s egyedül ölt meg egy óriást.", "Az óriás él, és máshogy meséli." } },
    { { "%s megint elterült valahol.", "Szerintem ez a kedvenc testhelyzete." } },
    { { "Tartozom neki: %s.", "Ha látod, meghaltam, és ő örökölt." } },
    { { "%s új csizmát vett.", "Mindkettő balos. Azóta körbe jár." } },
    { { "%s három napja ül egy tűznél.", "A tűz tegnap továbbment." } },
    { { "%s szerint te vagy a legjobb.", "Utánad jövök én. Aztán egy szék." } },
    { { "%s szerelmes egy menhirbe.", "Azt mondja, jól hallgat." } },
    { { "%s alszik futás közben.", "A fák már ismerik." } },
    { { "%s megfogadta, hogy leszokik.", "Kiderült: a járásról." } },
};

const RoverSaid *rover_greets(int who, RoverTone tone) { return &greets[who][tone]; }
const RoverSaid *rover_recalls(int deed, int n)
{
    return (unsigned)deed < DEEDS && recalls[deed][n & 1].line[0] ? &recalls[deed][n & 1] : NULL;
}
const char *rover_busy(int act, int n) { return busy[act][(unsigned)n % 3]; }
const RoverSaid *rover_news(int n) { return &news[(unsigned)n % ROVER_NEWS]; }
