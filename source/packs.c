#include "packs.h"

#include <stddef.h>

#include "fx.h"
#include "land.h"
#include "regions.h"

// A szint a megadott helytől távolodva nő: ott lép be a játékos a vidékre.
static const struct
{
    const char *name;
    uint8_t low, high, rare;
    int16_t x, z;
    uint8_t span; // Ennyi mezőre van a legerősebb
    Pack packs[PACK_KINDS];
} regions[FIRST_HALL] = {
    [GREEN] = { "Zöldhon", 1, 9, MOB_OLD_WOLF, 60, 50, 75,
                { { MOB_WOLF, 1, 1, 5 }, { MOB_SLIME, 3, 4, 3 }, { MOB_BOAR, 1, 1, 3 },
                  { MOB_GNOME, 2, 3, 2 }, { MOB_WASP, 3, 4, 2 }, { MOB_FOX, 1, 1, 2 },
                  { MOB_RABBIT, 2, 4, 4 }, { MOB_DEER, 2, 3, 3 }, { MOB_SHEEP, 3, 5, 2 } } },
    [COAST] = { "Gyöngyzátony", 7, 9, MOB_OLGA, 98, 44, 60,
                { { MOB_REEF_CRAB, 2, 2, 4 }, { MOB_SPORE, 3, 3, 2 }, { MOB_SNAKE, 1, 1, 2 },
                  { MOB_RAT, 3, 4, 2 }, { MOB_CROCODILE, 1, 1, 2 }, { MOB_MIMIC, 1, 1, 1 },
                  { MOB_GULL, 3, 5, 4 }, { MOB_TURTLE, 1, 2, 3 }, { MOB_RABBIT, 2, 3, 1 } } },
    [FIRE] = { "Hamuföld", 17, 27, MOB_IGNAC, 134, 44, 70,
                { { MOB_EMBER, 2, 3, 4 }, { MOB_LAVA_GIANT, 1, 1, 2 }, { MOB_FOX, 2, 2, 3 },
                  { MOB_VULTURE, 1, 2, 2 }, { MOB_CAULDRON, 1, 2, 2 }, { MOB_HYENA, 2, 3, 2 },
                  { MOB_GOAT, 2, 3, 3 }, { MOB_SNAIL, 1, 2, 2 } } },
    [ICE] = { "Fagyperem", 35, 44, MOB_DENES, 230, 44, 80,
                { { MOB_LYNX, 1, 1, 5 }, { MOB_WARDEN_ICE, 1, 1, 3 }, { MOB_POLAR_BEAR, 1, 1, 3 },
                  { MOB_SNOWMAN, 2, 3, 3 }, { MOB_OWL, 1, 2, 2 }, { MOB_TEAPOT, 1, 2, 1 },
                  { MOB_PENGUIN, 4, 5, 4 }, { MOB_GOAT, 2, 3, 2 }, { MOB_RABBIT, 2, 3, 2 } } },
    [GROVE] = { "Spóraliget", 4, 9, MOB_KARCSI, 60, 50, 60,
                { { MOB_SPORE, 3, 4, 3 }, { MOB_SLIME, 3, 4, 1 }, { MOB_SPIDER, 1, 2, 2 },
                  { MOB_GNOME, 2, 3, 2 }, { MOB_WASP, 3, 4, 1 }, { MOB_BOAR, 1, 1, 1 },
                  { MOB_SNAIL, 1, 2, 3 }, { MOB_DEER, 2, 2, 2 } } },
    [CAVERN] = { "Harmadik Műszak", 6, 7, 0, 0, 0, 0, { { MOB_EMBER, 3, 3, 1 }, { MOB_MINE_BRUTE, 1, 1, 0 } } },
    [SWAMP] = { "Csatornamocsár", 5, 9, MOB_NANDI, 60, 90, 30,
                { { MOB_SLIME, 4, 5, 3 }, { MOB_SPORE, 2, 3, 2 }, { MOB_CROCODILE, 1, 1, 3 },
                  { MOB_SNAKE, 1, 2, 3 }, { MOB_RAT, 4, 5, 2 }, { MOB_WASP, 3, 4, 1 },
                  { MOB_TURTLE, 1, 2, 3 }, { MOB_SNAIL, 1, 2, 2 } } },
    [GRAVES] = { "Fizetős temető", 5, 9, MOB_VENDEL, 30, 100, 50,
                { { MOB_BONES, 2, 2, 4 }, { MOB_SPIDER, 1, 2, 2 }, { MOB_RAT, 3, 4, 2 },
                  { MOB_MUMMY, 1, 2, 2 }, { MOB_OWL, 1, 2, 2 }, { MOB_MIMIC, 1, 1, 1 },
                  { MOB_RABBIT, 2, 3, 2 }, { MOB_SNAIL, 1, 2, 1 } } },
    [GEESE] = { "Libatelep", 4, 8, MOB_HEAD_GOOSE, 52, 124, 30,
                { { MOB_GOOSE, 4, 5, 4 }, { MOB_FOX, 1, 2, 2 }, { MOB_GNOME, 2, 3, 2 },
                  { MOB_WASP, 3, 4, 1 }, { MOB_LOST_SIGN, 1, 1, 1 }, { MOB_BOAR, 1, 1, 1 },
                  { MOB_SHEEP, 3, 5, 3 }, { MOB_RABBIT, 2, 3, 2 } } },
    [DARKWOOD] = { "Éjerdő", 9, 18, MOB_ALADAR, 52, 180, 130,
                { { MOB_SHADE, 2, 2, 4 }, { MOB_WOLF, 1, 1, 3 }, { MOB_SPIDER, 2, 3, 3 },
                  { MOB_OWL, 1, 2, 2 }, { MOB_BEAR, 1, 1, 2 }, { MOB_LOST_SIGN, 1, 2, 2 },
                  { MOB_DEER, 2, 3, 3 }, { MOB_SNAIL, 1, 2, 2 } } },
    [LAVAFIELD] = { "Lángtorok", 26, 36, MOB_SARI, 166, 180, 130,
                { { MOB_MAGMA, 1, 2, 4 }, { MOB_EMBER, 3, 3, 2 }, { MOB_FOX, 2, 2, 2 },
                  { MOB_CAULDRON, 1, 2, 2 }, { MOB_VULTURE, 1, 2, 2 }, { MOB_HYENA, 2, 3, 2 },
                  { MOB_GOAT, 2, 3, 2 }, { MOB_SNAIL, 1, 2, 2 } } },
    [BLACK_ICE] = { "Feketejég", 43, 50, MOB_FLORIAN, 250, 180, 130,
                { { MOB_FROST, 2, 2, 4 }, { MOB_BONES, 2, 2, 2 }, { MOB_POLAR_BEAR, 1, 1, 3 },
                  { MOB_SNOWMAN, 2, 3, 2 }, { MOB_OWL, 1, 2, 2 }, { MOB_MIMIC, 1, 1, 1 },
                  { MOB_PENGUIN, 3, 5, 3 }, { MOB_GOAT, 2, 3, 1 } } },
    [DREAM] = { "Túlfüst", 26, 36, MOB_OUT_OF_TUNE, 348, 82, 110,
                { { MOB_WISP, 3, 4, 4 }, { MOB_WILD_PIANO, 1, 1, 2 }, { MOB_TEAPOT, 2, 3, 3 },
                  { MOB_LOST_SIGN, 1, 2, 2 }, { MOB_MIMIC, 1, 1, 1 }, { MOB_MONKEY, 2, 3, 2 },
                  { MOB_SNAIL, 1, 3, 3 }, { MOB_TOUCAN, 2, 3, 2 } } },
    [ASHTRAY] = { "Hamutál", 43, 50, MOB_SAMU, 348, 242, 110,
                { { MOB_STUB, 1, 1, 3 }, { MOB_MAGMA, 1, 2, 3 }, { MOB_EMBER, 3, 3, 2 },
                  { MOB_RAT, 4, 5, 2 }, { MOB_CAULDRON, 1, 2, 2 }, { MOB_MUMMY, 1, 2, 2 },
                  { MOB_SNAIL, 2, 3, 3 }, { MOB_TURTLE, 1, 1, 1 } } },
    [GOLDWOOD] = { "Aranyerdő", 9, 18, MOB_TIHAMER, 52, 330, 140,
                { { MOB_STUMP, 2, 3, 4 }, { MOB_WOLF, 1, 1, 3 }, { MOB_BEAR, 1, 1, 2 },
                  { MOB_BOAR, 1, 2, 3 }, { MOB_LOST_SIGN, 1, 1, 1 }, { MOB_WASP, 3, 4, 2 },
                  { MOB_DEER, 2, 3, 3 }, { MOB_SHEEP, 3, 5, 2 }, { MOB_RABBIT, 2, 3, 2 } } },
    [DESERT] = { "Szomjas-sivatag", 26, 36, MOB_FERENC, 160, 330, 140,
                { { MOB_SCORPION, 1, 1, 5 }, { MOB_BONES, 2, 2, 2 }, { MOB_SHARK, 1, 1, 2 },
                  { MOB_CACTUS, 1, 2, 3 }, { MOB_MUMMY, 1, 2, 2 }, { MOB_HYENA, 2, 3, 2 },
                  { MOB_VULTURE, 1, 2, 2 }, { MOB_CAMEL, 2, 3, 4 }, { MOB_TURTLE, 1, 1, 2 } } },
    [JUNGLE] = { "Pöfetegdzsungel", 35, 44, MOB_PUKKANCS, 268, 330, 140,
                { { MOB_PUFFER, 2, 3, 4 }, { MOB_SPORE, 3, 4, 2 }, { MOB_MONKEY, 2, 4, 3 },
                  { MOB_SNAKE, 1, 2, 2 }, { MOB_CROCODILE, 1, 1, 2 }, { MOB_WASP, 3, 5, 2 },
                  { MOB_SPIDER, 1, 2, 2 }, { MOB_TOUCAN, 2, 4, 4 }, { MOB_SNAIL, 1, 2, 2 } } },
    [DEPTHS] = { "Alvilág", 17, 27, MOB_OLD_BAT, 400, 410, 90,
                { { MOB_BAT, 4, 5, 4 }, { MOB_SPORE, 2, 3, 2 }, { MOB_RAT, 3, 5, 2 },
                  { MOB_SPIDER, 1, 3, 2 }, { MOB_MIMIC, 1, 1, 1 }, { MOB_MUMMY, 1, 2, 1 },
                  { MOB_SLIME, 2, 4, 1 }, { MOB_SNAIL, 1, 2, 2 } } },
    [ABYSS] = { "Tengerfenék", 35, 44, MOB_VAKSI, 568, 88, 90,
                { { MOB_ANGLER, 1, 1, 4 }, { MOB_REEF_CRAB, 2, 3, 3 }, { MOB_SHARK, 1, 1, 3 },
                  { MOB_SNAKE, 1, 2, 2 }, { MOB_TEAPOT, 1, 2, 1 }, { MOB_MIMIC, 1, 1, 1 },
                  { MOB_FISH, 4, 5, 5 }, { MOB_TURTLE, 1, 2, 2 }, { MOB_JELLY, 2, 3, 3 } } },
    [HARTWOOD] = { "Szarvasliget", 1, 9, MOB_AGOSTON, 104, 176, 24,
                { { MOB_HART, 1, 2, 4 }, { MOB_LANTERN, 2, 3, 3 }, { MOB_BOAR, 1, 1, 2 },
                  { MOB_OWL, 1, 2, 2 }, { MOB_SPIDER, 1, 2, 2 }, { MOB_GNOME, 2, 3, 2 },
                  { MOB_DEER, 2, 3, 3 }, { MOB_RABBIT, 2, 3, 2 } } },
    [AMBER] = { "Borostyánlépcső", 17, 27, MOB_BORBALA, 108, 226, 26,
                { { MOB_SCARAB, 1, 2, 4 }, { MOB_SANDMAGE, 1, 1, 3 }, { MOB_WASP, 2, 4, 2 },
                  { MOB_SNAKE, 1, 2, 2 }, { MOB_CACTUS, 1, 1, 1 }, { MOB_BEAR, 1, 1, 1 },
                  { MOB_CAMEL, 2, 2, 2 }, { MOB_GOAT, 2, 3, 3 } } },
    [STORMPEAK] = { "Vihartű", 17, 27, MOB_VIKTOR, 108, 266, 26,
                { { MOB_RIMEWOLF, 2, 3, 4 }, { MOB_THUNDERBIRD, 1, 1, 3 }, { MOB_BOAR, 1, 2, 2 },
                  { MOB_VULTURE, 1, 2, 2 }, { MOB_SNOWMAN, 1, 2, 1 }, { MOB_LOST_SIGN, 1, 1, 1 },
                  { MOB_GOAT, 2, 3, 3 }, { MOB_SHEEP, 3, 4, 3 } } },
    [SNOWFIELD] = { "Dérfalva", 1, 9, MOB_OLD_WOLF, 252, 116, 50,
                { { MOB_SNOWMAN, 1, 2, 4 }, { MOB_WOLF, 1, 1, 3 }, { MOB_OWL, 1, 2, 2 },
                  { MOB_FOX, 1, 1, 2 }, { MOB_BOAR, 1, 1, 1 }, { MOB_PENGUIN, 4, 5, 4 },
                  { MOB_GOAT, 2, 3, 3 }, { MOB_RABBIT, 2, 3, 2 } } },
};

const Pack *region_pack(int area, int slot)
{
    if (area < 0 || area >= FIRST_HALL || slot < 0 || slot >= PACK_KINDS || !regions[area].packs[slot].kind)
        return NULL;
    return &regions[area].packs[slot];
}

int region_rare(int area)
{
    return area >= 0 && area < FIRST_HALL ? regions[area].rare : 0;
}

const char *region_name(int area)
{
    return area >= 0 && area < FIRST_HALL ? regions[area].name : NULL;
}

void region_levels(int area, int *low, int *high)
{
    bool known = region_name(area);
    *low = known ? regions[area].low : 1;
    *high = known ? regions[area].high : 1;
}

int region_level(int area, int x, int z)
{
    int low, high;
    region_levels(area, &low, &high);
    if (!region_name(area) || !regions[area].span)
        return low;
    int from_x, from_z, span = regions[area].span * 9 / 2;
    land_from_plan(regions[area].x, regions[area].z, &from_x, &from_z);
    int far = fx_length((x - from_x) * 16, (z - from_z) * 16) / 16;
    return low + (high - low) * fx_clamp(far, 0, span) / span;
}

bool mob_peaceful(int kind) { return (kind >= MOB_RABBIT && kind <= MOB_CAMEL) || (kind >= MOB_GULL && kind <= MOB_SNAIL); }

bool mob_rare(int kind) { return kind >= RARE_FIRST && kind <= RARE_LAST; }

int mob_base(int kind)
{
    static const uint8_t like[] = {
        MOB_WOLF, MOB_REEF_CRAB, MOB_LAVA_GIANT, MOB_WARDEN_ICE, MOB_SPORE, MOB_SLIME, MOB_BONES, MOB_GOOSE,
        MOB_SHADE, MOB_MAGMA, MOB_FROST, MOB_WILD_PIANO, MOB_STUB, MOB_STUMP, MOB_SCORPION, MOB_PUFFER,
        MOB_BAT, MOB_ANGLER, MOB_HART, MOB_SCARAB, MOB_THUNDERBIRD,
    };
    _Static_assert(sizeof(like) == RARE_LAST - RARE_FIRST + 1, "Minden ritkának kell egy faj");
    static const uint8_t big[] = { // A felnagyított kisbossok
        MOB_YAK, MOB_JELLY, MOB_SALAMANDER, MOB_EYE, MOB_MIMIC, MOB_SQUIRREL, MOB_KEG, MOB_BAT, MOB_CACTUS, MOB_DRAGONET,
    };
    if (kind >= MOB_BIG_YAK && kind <= MOB_BIG_DRAGONET)
        return big[kind - MOB_BIG_YAK];
    return mob_rare(kind) ? like[kind - RARE_FIRST] : kind;
}

// Az új fajok a régiek fogásait használják: ki kinek a szokásai szerint harcol.
int mob_habits(int kind)
{
    switch (kind)
    {
        case MOB_BOAR: return MOB_HART;
        case MOB_BEAR: case MOB_POLAR_BEAR: return MOB_REEF_CRAB;
        case MOB_FOX: return MOB_EMBER;
        case MOB_HYENA: return MOB_WOLF;
        case MOB_CROCODILE: case MOB_SHARK: case MOB_MIMIC: return MOB_LYNX;
        case MOB_RAT: return MOB_GOOSE;
        case MOB_VULTURE: return MOB_THUNDERBIRD;
        case MOB_OWL: return MOB_SHADE;
        case MOB_SNAKE: case MOB_SPIDER: case MOB_WASP: return MOB_SCORPION;
        case MOB_MONKEY: return MOB_SPORE;
        case MOB_CAULDRON: return MOB_PUFFER;
        case MOB_TEAPOT: return MOB_WISP;
        case MOB_LOST_SIGN: return MOB_STUMP;
        case MOB_SNOWMAN: return MOB_FROST;
        case MOB_CACTUS: return MOB_SCARAB;
        case MOB_GNOME: case MOB_MUMMY: return MOB_BONES;
        case MOB_BADGER: case MOB_OTTER: case MOB_SQUIRREL: case MOB_LIGHTER: return MOB_GOOSE;
        case MOB_FROG: case MOB_LEECH: return MOB_SLIME;
        case MOB_IBEX: case MOB_MOOSE: case MOB_YAK: case MOB_RHINO: return MOB_HART;
        case MOB_SCRAP: case MOB_HEDGEHOG: case MOB_GARGOYLE: case MOB_SHARD: return MOB_SCARAB;
        case MOB_SCARECROW: case MOB_KEG: return MOB_STUMP;
        case MOB_SOOT: case MOB_CANDLE: case MOB_SKULL: return MOB_WISP;
        case MOB_PHOENIX: return MOB_THUNDERBIRD;
        case MOB_SALAMANDER: return MOB_EMBER;
        case MOB_WALRUS: return MOB_REEF_CRAB;
        case MOB_EYE: case MOB_MIRROR: return MOB_SANDMAGE;
        case MOB_MUG: case MOB_JELLY: return MOB_PUFFER;
        case MOB_DRAGONET: return MOB_LYNX;
        case MOB_ANT: return MOB_SCORPION;
        case MOB_TRAP: return MOB_SPORE;
        case MOB_DREAMSHEEP: return MOB_FROST;
        case MOB_HAND: return MOB_SHADE;
        case MOB_SPOON: return MOB_BONES;
        case MOB_SOCK: return MOB_LYNX;
        default: return mob_base(kind);
    }
}

bool mob_social(int kind)
{
    if (mob_peaceful(kind))
        return true; // Az egész nyáj egyszerre ijed meg
    switch (mob_habits(kind))
    {
        case MOB_GOOSE: case MOB_BAT: case MOB_WISP: case MOB_SPORE: case MOB_BONES: case MOB_STUMP: case MOB_FROST:
        case MOB_RIMEWOLF: case MOB_LANTERN:
            return true;
        default:
            return false;
    }
}

int mob_notice(int kind)
{
    if (mob_peaceful(kind))
        return kind == MOB_TURTLE || kind == MOB_SNAIL ? 30 : 56;
    switch (kind)
    {
        case MOB_MIMIC: return 34; // Ládának adja ki magát
        case MOB_CROCODILE: case MOB_CACTUS: return 48;
        case MOB_BEAR: return 60;
        case MOB_HAND: case MOB_SPOON: case MOB_SOCK: return -1; // Csak ha haragszanak, lásd mafia.c
        case MOB_TRAP: return 40; // Virágnak adja ki magát
        case MOB_IBEX: case MOB_RHINO: case MOB_MOOSE: return 60;
        default: break;
    }
    switch (mob_habits(kind))
    {
        case MOB_SLIME: return 40; // Lusta: szinte rá kell lépni
        case MOB_WOLF: case MOB_LYNX: case MOB_ANGLER: case MOB_RIMEWOLF: case MOB_THUNDERBIRD: return 88;
        case MOB_HART: return 40; // Legel, amíg nem zavarják
        case MOB_REEF_CRAB: case MOB_PUFFER: case MOB_STUMP: case MOB_SCARAB: return 56;
        case MOB_LAVA_GIANT: case MOB_WARDEN_ICE: case MOB_STUB: case MOB_WILD_PIANO: return 72;
        default: return 80;
    }
}

int mob_roam(int kind)
{
    if (kind == MOB_MIMIC || kind == MOB_TRAP)
        return 1;
    switch (mob_habits(kind))
    {
        case MOB_WOLF: case MOB_LYNX: case MOB_SCORPION: case MOB_ANGLER: case MOB_HART: case MOB_THUNDERBIRD: return 80; // Magányos kóborlók
        case MOB_SLIME: case MOB_BONES: return 26;
        default: return 40;
    }
}

bool giant_kind(int kind)
{
    kind=mob_base(kind);
    return kind==MOB_LAVA_GIANT || kind==MOB_WARDEN_ICE || kind==MOB_WILD_PIANO || kind==MOB_STUB;
}

bool mob_cold(int kind)
{
    switch (mob_habits(kind))
    {
        case MOB_FROST: case MOB_LYNX: case MOB_WARDEN_ICE: case MOB_RIMEWOLF: case MOB_CANTOR:
            return true;
        default:
            return mob_base(kind) == MOB_PENGUIN || mob_base(kind) == MOB_WALRUS;
    }
}
