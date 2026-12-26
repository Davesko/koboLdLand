// A döntések tárgyainak adatai: a táska és a mentés is innen tudja, mi micsoda.

#include <stddef.h>

#include "boons.h"
#include "fates.h"

_Static_assert(RUNE_KIND == SOULS && SOUL_RUNES == RUNE_PURE + SOULS, "Minden jellemnek egy rúnája van, és egy a végletnek");

static const struct { const char *name, *text; uint8_t stat, value; bool scales; } runes[SOUL_RUNES] = {
    [SOUL_HEART] = { "Szív rúnája", "Tökéletes ütés: pajzs neked és a társaidnak", STAT_HP, 10, true },
    [SOUL_PURSE] = { "Zseb rúnája", "Kritikus ütés: egy kis füst vissza", STAT_CRIT, 20, false },
    [SOUL_TRICK] = { "Csel rúnája", "Tökéletes ütés: megmérgezi", STAT_ATTACK, 2, true },
    // Két jellem keveréke
    [RUNE_KIND] = { "Kerítő rúnája", "Ölés: füst neked és a társaidnak", STAT_MANA, 10, true },
    [RUNE_LIE] = { "Kegyes hazugság rúnája", "Gurulás után rövid pajzs", STAT_ARMOR, 2, true },
    [RUNE_CUT] = { "Zsebmetsző rúnája", "Beteg szörny ölésekor robban", STAT_CRIT, 20, false },
    // Aki végig egyhez hű
    [RUNE_PURE] = { "Vérző szív rúnája", "20% élet alatt erős pajzs véd", STAT_HP, 14, true },
    [RUNE_PURE_PURSE] = { "Feneketlen zseb rúnája", "Minden 500 garas +1% sebzés, legfeljebb 15", STAT_CRIT, 20, false },
    [RUNE_PURE_TRICK] = { "Hetedik lap rúnája", "Minden hetedik találat duplán sebez", STAT_ATTACK, 2, true },
};

bool boon_rune(int extra, int *stat, int *value, bool *scales)
{
    int k = extra - RUNE_SOUL;
    if (k < 0 || k >= SOUL_RUNES)
        return false;
    *stat = runes[k].stat;
    *value = runes[k].value;
    *scales = runes[k].scales;
    return true;
}

const char *soul_rune_name(int soul) { return runes[soul].name; }
const char *soul_rune_text(int soul) { return runes[soul].text; }

bool item_fated(int item) { return item >= ITEM_FATE_NAP && item <= ITEM_FATE_SOCK; }

const char *boon_text(int item)
{
    static const char *const texts[] = {
        "Ép ellenfélre +30% sebzés", "Dühös szörnyenként +6%, legfeljebb 18", "Minden harmadik ütés +25%",
        "A félholtra +25% sebzés", "Rajtaütés: még +30% sebzés", "40% élet alatt +25% sebzés",
        "Vezérre és főnökre +12% sebzés", "Beteg vagy lassult szörnyre +15%", "Ölés után 3 mp-ig +20% sebzés",
        "Gurulás után az első ütés +25%",
        "Magányos ellenfélre +18% sebzés", "Ölés után 2 mp-ig pajzs véd", "90% élet felett +15% sebzés",
    };
    return item_fated(item) ? texts[item - ITEM_FATE_NAP] : NULL;
}
