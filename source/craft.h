// Mesterségek: anyagok, készletek, receptek, szintezés. Csak számol. Mindenki a
// saját Craft-ját vezeti a saját gépén, a gazda csak a világot (lelőhely, hatás)
// intézi, lásd craft_net.h.

#ifndef CRAFT_H
#define CRAFT_H

#include "loot.h"
#include "parts.h"

typedef enum
{
    PROF_NONE, PROF_ALCHEMIST, PROF_SMITH, PROF_TAILOR, PROF_RUNECARVER, PROF_JEWELER, PROF_COOK, PROF_TINKER,
    PROF_COUNT
} ProfId;

// Az anyagok csoportjai, a gyűjthetők sorrendjében.
typedef enum { GROUP_ORE, GROUP_HERB, GROUP_GEM, GROUP_FOOD, GROUP_RUNE, GROUP_FIBER, GROUP_NONE } GroupId;
#define GATHER_GROUPS GROUP_NONE
#define TIERS         4

typedef enum
{
    GOOD_HEAL, GOOD_SMOKE, GOOD_BREW, GOOD_MEAL, GOOD_TRIP, GOOD_OIL, GOOD_BOMB, GOOD_GADGET,
    GOOD_MAGIC, // Nem fogy el, csak pihen. Eddig használható, innentől tárgyra való
    GOOD_GEM, GOOD_RUNE
} GoodKind;

// Az ikonok sorrendje a lapon, lásd tools/make_ui.py.
typedef enum
{
    ICON_ORE, ICON_HERB, ICON_GEM, ICON_SHROOM, ICON_ROOT, ICON_DUST, ICON_FIBER, ICON_HIDE,
    ICON_SLIME, ICON_BONE, ICON_FEATHER, ICON_HEART, ICON_SCROLL, ICON_BOOK, ICON_BOTTLE, ICON_FLASK,
    ICON_DROP, ICON_BOWL, ICON_LEG, ICON_BOMB, ICON_TRAP, ICON_TURRET, ICON_CUT, ICON_TABLET,
    ICON_PROF, // + mesterség - 1
    ICON_BAG = ICON_PROF + 7, ICON_HOPSTONE, ICON_CLOAK, ICON_FROSTCLOCK, ICON_MAGNET, ICON_MIRROR, ICON_DOWSER
} IconId;

enum
{
#define MATERIAL(id, key, ...) MAT_##key = id,
#include "materials.def"
#undef MATERIAL
#define GOOD(id, key, ...) G_##key = id,
#include "goods.def"
#undef GOOD
    MAT_M_NONE = 0,
    MAT_END = 40,
    GOOD_OLD = 58,  // A Craft goods tömbje eddig tart, a többi a spare elején van
    GOOD_END = 64,
    GOOD_MAGIC_FIRST = GOOD_OLD,
    GOOD_BASE = 64, // Közös számozásban az anyagok után a készletek
    STACK_MAX = 99
};

typedef struct
{
    const char *name;
    uint8_t group, tier, icon, ramp;
} MaterialDef;

typedef struct
{
    const char *name, *text;
    uint8_t kind, effect;
    int16_t value, seconds;
    uint8_t icon, ramp;
} GoodDef;

typedef enum { FROM_TEACH, FROM_DROP, FROM_HIDDEN, FROM_TRY, FROM_QUEST } RecipeSource;
typedef enum { AT_ANYWHERE, AT_BENCH, AT_FIRE } RecipePlace;
typedef enum { OUT_GOOD, OUT_ITEM, OUT_BAG } RecipeOut;

#define NEEDS 3
typedef struct
{
    uint8_t prof;
    int16_t skill;
    uint8_t source, place, out, id, count;
    struct { uint8_t mat, n; } need[NEEDS];
} RecipeDef;

#define SKILL_CAP    300
#define RANK_STEP    75 // Rangonként ennyi szint: Inas, Segéd, Mester, Nagymester
#define RECIPES_EACH 16
#define SIDE_CAP     (2 * RANK_STEP) // A mellék mesterség teteje

// PlayerPacket.craft: a fő mesterség, a rangja és a mellék egy bájtban.
static inline int craft_badge(int prof, int rank, int side) { return prof | rank << 4 | (side & 3) << 6 | (side >> 2) << 3; }
static inline int badge_prof(int badge) { return badge & 7; }
static inline int badge_rank(int badge) { return badge >> 4 & 3; }
static inline int badge_side(int badge) { return badge >> 6 | (badge >> 3 & 1) << 2; }

typedef struct
{
    uint8_t prof, rank; // rank: 0-3
    uint16_t skill;     // 1-300
    uint16_t known;     // A mesterség receptjei, bitenként
    uint8_t mats[MAT_END];
    uint8_t goods[GOOD_OLD];
    uint8_t quick;      // Az italgombon lévő készlet, 0: a sima ital
    uint8_t spare[6];   // A GOOD_OLD feletti készletek
    uint8_t side;       // 1: most éppen a mellék mesterség van elöl, lásd trades.h
} Craft;

typedef enum { HUE_LOCKED, HUE_GREY, HUE_GREEN, HUE_YELLOW, HUE_ORANGE } RecipeHue;

const MaterialDef *craft_material(int id); // Ismeretlenre NULL
const GoodDef *craft_good(int id);
int craft_stack(int kind); // Ennyi fér el belőle
int craft_bomb_wait(int good); // Képkocka a következő készletig
const char *craft_prof_name(int prof);
const char *craft_rank_name(int rank);
const char *craft_kind_name(int kind);     // Közös számozás
bool badge_master(int badge, int group); // Bármelyik mesterségével
bool craft_master_of(int prof, int group);  // Dupla jár neki, és találhat ritkát
int craft_gathered(int group, int tier);    // A lelőhely anyaga
int craft_rare(int group);

int craft_recipe_count(int prof);
const RecipeDef *craft_recipe(int prof, int index);
const char *craft_recipe_name(const RecipeDef *recipe); // A képernyőre ui_name() kell köré
bool craft_knows(const Craft *craft, int index);
int craft_skill(const RecipeDef *recipe, const Parts *parts); // A recept és az anyagai közül a nehezebb
RecipeHue craft_hue(const Craft *craft, const RecipeDef *recipe, const Parts *parts);
int craft_worth(int kind);      // Ennyi garast ad érte a boltos, közös számozás
int craft_item_worth(const Item *item); // Készített tárgynál: az anyaga és a munka, másnál 0
int craft_chance(RecipeHue hue); // Hány % eséllyel nő a szint

void craft_choose(Craft *craft, int prof); // Új mesterség: nulláról, az anyagok maradnak
int craft_skill_cap(const Craft *craft);
int craft_rank_price(const Craft *craft);  // A következő rang ára, 0: még nem lehet
bool craft_rank_up(Craft *craft);
int craft_price(const RecipeDef *recipe);
bool craft_teachable(const Craft *craft, int index);
void craft_learn(Craft *craft, int index);
// Tekercs vagy jegyzet. A recept, vagy READ_: ha már nincs új recept, a szakmai fogás szintet ad.
enum { READ_NOTHING = -1, READ_TRICK = -2 };
int craft_read(Rng *rng, Craft *craft, int material);

int craft_have(const Craft *craft, int kind);
int craft_add(Craft *craft, int kind, int count); // Közös számozás. Ennyi fért el.
bool craft_take(Craft *craft, int kind, int count);
bool craft_affordable(const Craft *craft, const RecipeDef *recipe, const Parts *parts);

typedef struct
{
    int kind;     // Készlet közös számozásban, vagy 0
    int count;
    Item item;    // Tárgy, ha base_id nem 0
    int bag;      // Új táskaméret, vagy 0
    bool skill_up;
} CraftResult;

// Tárgynál a parts mondja meg, miből legyen, másnál és NULL-nál nem számít: a recept anyaga kell.
// score: 0-100, a kis játék eredménye. Hamis, ha nincs meg minden hozzá.
bool craft_make(Rng *rng, Craft *craft, int index, const Parts *parts, int score, int level, CraftResult *out);
#define SCORE_GOOD    45
#define SCORE_PERFECT 85

int craft_item_level(const Parts *parts, int level); // A készülő tárgy szintje
int craft_rarity(const RecipeDef *recipe, const Parts *parts, int score);
Parts craft_plain(int prof); // A legegyszerűbb: csak a fő anyag, első fokból

// Kísérlet: három anyag egy-egy darabja vész el, ha nem jött össze.
typedef enum { TRY_NOTHING, TRY_WARM, TRY_FOUND, TRY_EARLY } TryResult;
TryResult craft_try(Craft *craft, const uint8_t mats[NEEDS], int *index);

// Rúnavéső: egy fölösleges tárgyból por lesz.

// Rúna vagy kő a tárgyra. Hamis, ha nem oda való.
bool craft_enchant(Item *item, int good);

#endif
