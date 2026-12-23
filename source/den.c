#include "den.h"

#include <stddef.h>

#include "regions.h"
#include "world.h"

static const Furniture furniture[] = {
    { "Üres hely", 0, PROP_NONE, false },
    { "Hokedli", 60, PROP_STOOL, true },
    { "Hordó", 80, PROP_BARREL, true },
    { "Cserepes növény", 120, PROP_PLANT, true },
    { "Szőnyeg", 150, PROP_RUG, false },
    { "Asztal", 200, PROP_TABLE, true },
    { "Lámpás", 250, PROP_LAMP, true },
    { "Ágy", 300, PROP_BED, true },
    { "Izzó gomba", 350, PROP_GLOW_SHROOM, true },
    { "Könyvespolc", 400, PROP_BOOKS, true },
    { "Kőoszlop", 450, PROP_COLUMN, true },
    { "Csille", 500, PROP_CART, true },
    { "Kristály", 600, PROP_CRYSTAL, true },
    { "Üllő", 650, PROP_ANVIL, true },
    { "Dézsa", 700, PROP_TUB, true },
    { "Csillár", 800, PROP_CHANDELIER, false },
    { "Kandalló", 900, PROP_HEARTH, true },
    { "Félkarú rabló", 1500, PROP_SLOTS, true },
    { "Távcső", 1800, PROP_TELESCOPE, true },
    { "Szobor", 2200, PROP_STATUE, true },
    { "Rulettasztal", 2500, PROP_ROULETTE, true },
    { "Zongora", 3412, PROP_PIANO, true }, // Ennyivel tartozunk Mamának
};
const int den_furniture_count = sizeof(furniture) / sizeof(furniture[0]);

const Furniture *den_furniture(int id)
{
    return id >= 0 && id < den_furniture_count ? &furniture[id] : NULL;
}

void den_spot(int place, int *x, int *z)
{
    static const uint8_t spots[DEN_PLACES][2] = {
        { 1, 4 }, { 1, 7 }, { 1, 10 }, { 1, 13 }, { 14, 4 }, { 14, 7 }, { 14, 10 }, { 14, 13 },
        { 4, 5 }, { 11, 5 }, { 4, 8 }, { 11, 8 }, { 4, 11 }, { 11, 11 }, { 7, 7 }, { 7, 10 },
    };
    *x = ROOM_LEFT(ROOM_DEN) + spots[place][0];
    *z = ROOM_NORTH(ROOM_DEN) + spots[place][1];
}

void den_clean(DenLook *look)
{
    for (int k = 0; k < DEN_PLACES; k++)
        if (look->place[k] >= den_furniture_count)
            look->place[k] = 0;
    look->trophies &= (1 << DEN_TROPHIES) - 1;
}
