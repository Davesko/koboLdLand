#include "repute.h"

#include <stddef.h>

#include "fates.h"
#include "fx.h"
#include "journal.h"
#include "mafia_ties.h"
#include "renown.h"

#define OATH_SHIFT 62
_Static_assert(FATES * FATE_BITS <= OATH_SHIFT && FAMILIES <= 3, "Az eskü bitjei a döntések felett vannak");

int repute_foe(int soul) { return (soul + 1) % SOULS; }
int repute_of(int soul) { return fx_clamp(fate_soul(soul) - fate_soul(repute_foe(soul)), -REPUTE_MAX, REPUTE_MAX); }

int repute_family_soul(int family)
{
    static const uint8_t souls[FAMILIES] = { [FAMILY_HAND] = SOUL_TRICK, [FAMILY_SPOON] = SOUL_PURSE, [FAMILY_SOCK] = SOUL_HEART };
    return souls[family];
}
int repute_family(int family) { return repute_of(repute_family_soul(family)); }

int repute_land_soul(int land)
{
    static const uint8_t souls[REALMS] = {
        [REGIO_GREEN] = SOUL_HEART, [REGIO_HART] = SOUL_HEART, [REGIO_FROST] = SOUL_HEART, [REGIO_AMBER] = SOUL_HEART,
        [REGIO_SMOKE] = SOUL_HEART, [REGIO_JUNGLE] = SOUL_HEART,
        [REGIO_GOLD] = SOUL_PURSE, [REGIO_ASH] = SOUL_PURSE, [REGIO_DESERT] = SOUL_PURSE, [REGIO_ABYSS] = SOUL_PURSE,
        [REGIO_ICE] = SOUL_PURSE, [REGIO_ASHTRAY] = SOUL_PURSE,
        [REGIO_NIGHT] = SOUL_TRICK, [REGIO_POCKET] = SOUL_TRICK, [REGIO_DEEP] = SOUL_TRICK, [REGIO_LAVA] = SOUL_TRICK,
        [REGIO_BLACK] = SOUL_TRICK,
    };
    return souls[land];
}
int repute_land(int land) { return repute_of(repute_land_soul(land)) * REPUTE_LAND; }

int repute_price(int price, int opinion) { return price * (100 - 5 * opinion) / 100; }

const char *repute_word(int opinion)
{
    static const char *const words[] = { "utálnak", "nem bírnak", "húzzák a szájuk", "közömbös", "bírnak", "kedvelnek", "imádnak" };
    return words[fx_clamp(opinion, -REPUTE_MAX, REPUTE_MAX) + REPUTE_MAX];
}

int repute_sworn(void) { return (int)(fates_mine >> OATH_SHIFT) - 1; }

bool repute_may_swear(int family, int trust)
{
    return repute_sworn() < 0 && trust >= TRUST_FRIEND && repute_family(family) >= OATH_LIKES;
}

bool repute_swear(int family)
{
    if ((unsigned)family >= FAMILIES || repute_sworn() >= 0)
        return false;
    fates_mine |= (uint64_t)(family + 1) << OATH_SHIFT;
    return true;
}

void repute_seal(int family, int level, Item *out) { fate_jewel(ITEM_FATE_HAND + family, level, out); }

const char *const *repute_gossip(bool likes, int n)
{
    static const char *const lines[SOULS][2][3][2] = {
        [SOUL_HEART] = {
            { { "Te vagy az a jószívű? Ragályos?", "Állj kicsit arrébb." },
              { "Hallom, ingyen segítesz. Undorító.", "Elrontod a piacot, baszd meg." },
              { "A jó emberek hamar meghalnak.", "Nem fenyegetés. Statisztika." } },
            { { "Mesélik, mit tettél. Sírtam.", "Utána hagymát is vágtam, biztos ami biztos." },
              { "Neked a jó pohárba töltök.", "Abba, amelyikbe nem köptem." },
              { "Rólad neveztem el a kecskémet.", "Nagyon jó kecske. Kicsit hülye." } } },
        [SOUL_PURSE] = {
            { { "Zsebre a kezed! Várj, ne. Ki!", "Oda, ahol látom." },
              { "Hallom, mindent eladsz.", "Az anyámat ne nézegesd." },
              { "Megjött a pénzes szemét.", "Számoljátok meg a kanalakat!" } },
            { { "Végre valaki, aki tudja az árát!", "Mármint mindennek. Nekem is." },
              { "Fogjunk kezet! Aztán megszámolom,", "megvan-e az összes ujjam." },
              { "A gyerekeimnek rólad mesélek.", "Tíz garas egy mese." } } },
        [SOUL_TRICK] = {
            { { "Te mosolyogtál. Most mit loptál el?", "Ne mondd meg. Majd rájövök." },
              { "Neked még a pontos időt se hiszem el.", "Pedig te kérdezted." },
              { "Hazug disznó! Elnézést, disznók.", "Ők legalább őszintén büdösek." } },
            { { "Hallom, átverted őket. Zseniális!", "Engem ugye nem? Ugye nem?" },
              { "Nem láttalak. Sosem jártál itt.", "Szívesen. Te is így tennél." },
              { "Taníts meg hazudni! Már tudok.", "Na, ez most melyik volt?" } } },
    };
    int soul = fates_soul();
    return soul < 0 ? NULL : lines[soul][likes][(unsigned)n % 3];
}
