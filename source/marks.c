#include "marks.h"

#include <stdint.h>

#include "regions.h"
#include "shops.h"
#include "town.h"

int mark_row(int icon, int y)
{
    static const char *const art[MARK_ICONS] = {
        "..###.." "..###.." "..###.." "...#..." "......." "..###.." "..###..", // Felkiáltójel
        ".####.." "##..##." "....##." "...##.." "..##..." "......." "..##...", // Kérdőjel
        "..###.." ".#...#." "#######" "#######" "#.###.#" "#.###.#" "#######", // Hátizsák
        "#####.." "######." "#####.." "..##..." "..##..." "..##..." "..##...", // Kalapács
        "..###.." "..###.." "...#..." ".#####." "..###.." "..###.." "..#.#..", // Lakó
        ".#####." "##...##" "##...##" "##..###" "##...##" "##...##" "##...##", // Ajtó
        "...#..." "...##.." "...###." "...#..." "#######" ".#####." "..###..", // Hajó
        "...#..." "..###.." ".##.##." "##...##" ".##.##." "..###.." "...#...", // Portál
        "......." "..###.." ".#####." "###.###" "##...##" "##...##" "##...##", // Barlang
        ".#####." "#######" "#..#..#" "#######" ".##.##." ".#####." ".#.#.#.", // Koponya
        "#.....#" "##...##" "#######" "#.###.#" "#######" ".#####." "..###..", // Társ
        "...#..." "...#..." "#######" ".#####." "..###.." ".##.##." "#.....#", // Csillag
        "......." "..###.." ".#####." ".#####." "..###.." "...#..." ".......", // Drágakő
        "..###.." ".#...#." ".#...#." "#######" "###.###" "###.###" "#######", // Lakat
        "###.###" "###.###" "###.###" "......." "###.###" "###.###" "###.###", // Minden
        "#.....#" "##...##" "###.###" "#######" ".#####." "..###.." "...#...", // Madár
        "##....." "#####.." "#######" "#####.." "##....." "##....." "##.....", // Zászló
        "##...##" "###.###" ".#####." "..###.." ".#####." "###.###" "##...##", // X
        "#######" "#.#.#.#" "#######" ".#...#." ".#...#." ".#####." ".#####.", // Bódé
        ".....##" "....###" "...###." "#.###.." "####..." ".###..." "##.#...", // Kard
        "####..." "#..##.." "#...##." "#######" "#...##." "#..##.." "####...", // Íj
        "##...##" "#######" "#######" ".#####." ".#####." ".#####." ".#####.", // Ing
        ".....#." "....###" ".....#." "...##.." "..##..." ".##...." "##.....", // Pálca
        "..###.." "...#..." "..###.." ".#...#." "#.....#" ".#...#." "..###..", // Gyűrű
        "...#..." "..##..." "...#..." "..###.." "..###.." "..###.." "#######", // Gyertya
        "#####.." "#######" "#####.#" "#####.#" "#######" "#####.." ".......", // Korsó
        ".##.##." ".##.##." "#.....#" "#.###.#" "..###.." ".#####." ".##.##.", // Mancs
        ".#####." "#######" "#######" "......." "###.###" "#######" "#######", // Láda
        ".....##" "....##." "...##.." ".###..." "####..." "###...." "#......", // Ecset
        "..###.." ".#...##" ".#.####" ".######" "..###.." ".#####." "#######", // Varázsgömb
        "#......" "#......" "###...." "#######" "#######" "#.....#" ".......", // Ágy
        "......." "..#.#.." ".#####." ".#####." "......." "#######" ".......", // Kalap
    };
    static uint8_t rows[MARK_ICONS][MARK_SIDE];
    static bool ready;
    if (!ready)
        for (int i = 0; i < MARK_ICONS * MARK_SIDE * MARK_SIDE; i++)
            if (art[i / (MARK_SIDE * MARK_SIDE)][i % (MARK_SIDE * MARK_SIDE)] == '#')
                rows[i / (MARK_SIDE * MARK_SIDE)][i / MARK_SIDE % MARK_SIDE] |= 1 << i % MARK_SIDE;
    ready = true;
    return (unsigned)y < MARK_SIDE ? rows[icon][y] : 0;
}

bool mark_ink(int icon, int x, int y) { return (unsigned)x < MARK_SIDE && mark_row(icon, y) >> x & 1; }

static int ware(int trade) { return shop_ware(trade - TRADE_SHOP); }

int mark_trade(int trade)
{
    static const uint8_t shops[] = {
        [WARE_SMITH] = MARK_SWORD, [WARE_BOWS] = MARK_BOW, [WARE_CLOTH] = MARK_SHIRT, [WARE_MAGIC] = MARK_WAND,
        [WARE_JEWEL] = MARK_RING, [WARE_TEMPLE] = MARK_CANDLE, [WARE_ALL] = MARK_STALL,
    };
    if (trade >= TRADE_SHOP)
        return shops[ware(trade)];
    if (trade >= TRADE_FAMILY)
        return MARK_HAT;
    switch (trade)
    {
        case TRADE_NONE:  return MARK_FOLK;
        case TRADE_DRINK: return MARK_MUG;
        case TRADE_PETS:  return MARK_PAW;
        case TRADE_CHEST: return MARK_CHEST;
        case TRADE_PAINT: return MARK_BRUSH;
        case TRADE_BAGS:  return MARK_BAG;
        case TRADE_TOOLS: return MARK_ORB;
        default:          return MARK_HAMMER; // Mesterek és a fegyvernemesítő
    }
}

const char *mark_trade_text(int trade)
{
    static const char *const shops[] = {
        [WARE_SMITH] = "Bolt: kard, balta, pajzs, nehéz páncél.", [WARE_BOWS] = "Bolt: íj, tőr, bőrpáncél.",
        [WARE_CLOTH] = "Bolt: ruha és bőrpáncél.", [WARE_MAGIC] = "Bolt: bot, pálca, varázsgömb.",
        [WARE_JEWEL] = "Bolt: gyűrű, amulett, talizmán.", [WARE_TEMPLE] = "Bolt: kegytárgy, amulett, köntös.",
        [WARE_ALL] = "Vegyesbolt: mindenféle felszerelés.",
    };
    if (trade >= TRADE_SHOP)
        return shops[ware(trade)];
    if (trade >= TRADE_FAMILY)
        return "Maffiafőnök: munka, védelem, üzlet.";
    if (trade == TRADE_ORDERS)
        return "Városi mester: naponta egy megrendelés.";
    if (trade > TRADE_MASTER && trade < TRADE_ORDERS)
        return "Mester: mesterséget és recepteket tanít.";
    switch (trade)
    {
        case TRADE_DRINK: return "Kocsma: italt ad, ami gyógyít.";
        case TRADE_SMITH: return "Fegyvernemesítő: erősebb lesz a fegyvered.";
        case TRADE_PETS:  return "Istálló: hátasok és kísérők.";
        case TRADE_CHEST: return "Közös láda: minden koboldod eléri.";
        case TRADE_PAINT: return "Festékbolt: a páncélod színeihez.";
        case TRADE_BAGS:  return "Táskabolt: nagyobb hátizsákok.";
        case TRADE_TOOLS: return "Varázstárgyak, amik sosem fogynak el.";
        default:          return "Városlakó: beszélgetni lehet vele.";
    }
}

const char *mark_gate_text(int kind)
{
    switch (kind)
    {
        case PASS_DOOR:  return "Bejárat: ide be lehet menni.";
        case PASS_FERRY: return "Hajó: átvisz a túlpartra.";
        case PASS_HALL:  return "Dungeon: szörnyek, a végén főellenség.";
        case PASS_CAVE:  return "Barlang, a föld alá visz.";
        default:         return "Portál egy másik világba.";
    }
}
