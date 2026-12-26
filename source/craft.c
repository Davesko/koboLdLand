#include "craft.h"

#include "boons.h"
#include "trades.h"

#include <string.h>

#include "ui.h" // Csak a színsorok számai

static const MaterialDef materials[MAT_END] = {
#define MATERIAL(id, key, name, group, tier, icon, ramp) \
    [id] = { name, GROUP_##group, tier, ICON_##icon, RAMP_##ramp },
#include "materials.def"
#undef MATERIAL
};

static const GoodDef goods[GOOD_END] = {
#define GOOD(id, key, name, kind, effect, value, seconds, icon, ramp, text) \
    [id] = { name, text, GOOD_##kind, effect, value, seconds, ICON_##icon, RAMP_##ramp },
#include "goods.def"
#undef GOOD
};

static const RecipeDef recipes[] = {
#define G(key)   OUT_GOOD, G_##key
#define I(key)   OUT_ITEM, ITEM_##key
#define BAG(n)   OUT_BAG, n
#define RECIPE(prof, skill, source, place, ...) RECIPE_(prof, skill, source, place, __VA_ARGS__)
#define RECIPE_(prof, skill, source, place, out, id, count, a, an, b, bn, c, cn) \
    { PROF_##prof, skill, FROM_##source, AT_##place, out, id, count, \
      { { MAT_##a, an }, { MAT_##b, bn }, { MAT_##c, cn } } },
#include "recipes.def"
#undef RECIPE_
#undef RECIPE
#undef BAG
#undef I
#undef G
};
enum { RECIPE_COUNT = sizeof(recipes) / sizeof(recipes[0]) };

const MaterialDef *craft_material(int id)
{
    return id > 0 && id < MAT_END && materials[id].name ? &materials[id] : NULL;
}

const GoodDef *craft_good(int id)
{
    return id > 0 && id < GOOD_END && goods[id].name ? &goods[id] : NULL;
}

const char *craft_prof_name(int prof)
{
    static const char *names[PROF_COUNT] = { "Nincs mestersége", "Főzetkeverő", "Kovács", "Szabó és bőrös",
                                             "Rúnavéső", "Ékszerész", "Szakács", "Bütykös" };
    return names[prof > 0 && prof < PROF_COUNT ? prof : 0];
}

const char *craft_rank_name(int rank)
{
    static const char *names[] = { "Inas", "Segéd", "Mester", "Nagymester" };
    return names[rank & 3];
}

const char *craft_kind_name(int kind)
{
    const MaterialDef *mat = craft_material(kind);
    const GoodDef *good = craft_good(kind - GOOD_BASE);
    return mat ? mat->name : good ? good->name : "?";
}

_Static_assert(PROF_COUNT <= 8, "A mesterség három biten utazik");
bool badge_master(int badge, int group)
{
    return craft_master_of(badge_prof(badge), group) || craft_master_of(badge_side(badge), group);
}

bool craft_master_of(int prof, int group)
{
    switch (group)
    {
        case GROUP_ORE:   return prof == PROF_SMITH || prof == PROF_TINKER;
        case GROUP_HERB:  return prof == PROF_ALCHEMIST;
        case GROUP_GEM:   return prof == PROF_JEWELER;
        case GROUP_FOOD:  return prof == PROF_COOK;
        case GROUP_RUNE:  return prof == PROF_RUNECARVER;
        case GROUP_FIBER: return prof == PROF_TAILOR;
        default:          return false;
    }
}

int craft_gathered(int group, int tier)
{
    return group * TIERS + tier + 1;
}

int craft_rare(int group)
{
    return MAT_GOLDNUGGET + group;
}

// --- Receptek ----------------------------------------------------------------

static int first_recipe(int prof)
{
    int i = 0;
    while (i < RECIPE_COUNT && recipes[i].prof != prof)
        i++;
    return i;
}

int craft_recipe_count(int prof)
{
    int n = 0;
    for (int i = 0; i < RECIPE_COUNT; i++)
        n += recipes[i].prof == prof;
    return n;
}

const RecipeDef *craft_recipe(int prof, int index)
{
    int i = first_recipe(prof) + index;
    return index >= 0 && i < RECIPE_COUNT && recipes[i].prof == prof ? &recipes[i] : NULL;
}

const char *craft_recipe_name(const RecipeDef *r)
{
    return r->out == OUT_GOOD ? goods[r->id].name : r->out == OUT_BAG ? "Nagyobb hátizsák"
                                                                     : content_item(r->id)->name;
}

bool craft_knows(const Craft *c, int index)
{
    return index >= 0 && index < RECIPES_EACH && c->known >> index & 1;
}

Parts craft_plain(int prof) { return (Parts){ .group = parts_group(prof) }; }

int craft_skill(const RecipeDef *r, const Parts *parts)
{
    int skill = r->out == OUT_ITEM && parts ? parts_skill(parts) : 0;
    return skill > r->skill ? skill : r->skill;
}

RecipeHue craft_hue(const Craft *c, const RecipeDef *r, const Parts *parts)
{
    int skill = craft_skill(r, parts), over = c->skill - skill;
    if (over >= 0 && r->out == OUT_ITEM && parts && skill > parts_teach(parts))
        over = c->skill - parts_teach(parts); // Rézből a legszebb kard sem tanít már semmit
    return over < 0 ? HUE_LOCKED : over < 25 ? HUE_ORANGE : over < 45 ? HUE_YELLOW : over < 65 ? HUE_GREEN : HUE_GREY;
}

int craft_chance(RecipeHue hue)
{
    static const uint8_t chance[] = { 0, 0, 25, 65, 100 };
    return chance[hue];
}

// --- Érték -------------------------------------------------------------------

static int material_worth(int id)
{
    static const uint8_t tiers[TIERS + 1] = { 6, 3, 6, 11, 18 };
    return id == MAT_BOSSHEART ? 120 : id == MAT_SCROLL ? 35 : id == MAT_NOTE ? 30
           : id >= MAT_GOLDNUGGET && id <= MAT_ANGELHAIR ? 70 : tiers[materials[id].tier];
}

int craft_worth(int kind)
{
    const GoodDef *g = craft_good(kind - GOOD_BASE);
    if (craft_material(kind))
        return material_worth(kind);
    if (!g)
        return 0;
    if (g->kind == GOOD_MAGIC)
        return 200;
    int cost = 0; // Az olcsóbbik receptje szerint egy darabra
    for (int i = 0; i < RECIPE_COUNT; i++)
    {
        const RecipeDef *r = &recipes[i];
        int sum = 0;
        if (r->out != OUT_GOOD || r->id != kind - GOOD_BASE)
            continue;
        for (int k = 0; k < NEEDS; k++)
            sum += r->need[k].n ? r->need[k].n * material_worth(r->need[k].mat) : 0;
        sum /= r->count;
        if (!cost || sum < cost)
            cost = sum;
    }
    // A fogyóból ügyes kézzel és adalékkal két-háromszor annyi lesz, a kőből és a rúnából nem.
    return 5 + cost * (g->kind >= GOOD_GEM ? 110 : 60) / 100;
}

int craft_item_worth(const Item *item)
{
    Parts p;
    if (!content_item(item->base_id) || !parts_of(item, &p))
        return 0;
    int sum = p.heart ? material_worth(MAT_BOSSHEART) : 0;
    for (int k = 0; k < PART_COUNT; k++)
    {
        int mat = parts_material(&p, k);
        sum += mat ? parts_need(&p, k, item->base_id) * material_worth(mat) : 0;
    }
    return sum * (10 + 4 * item->rarity) / 10;
}

// --- Készletek ---------------------------------------------------------------

int craft_bomb_wait(int good)
{
    switch (craft_good(good)->kind)
    {
        case GOOD_HEAL: case GOOD_SMOKE: return 600;
        case GOOD_BOMB: return good == G_PETARD || good == G_GLUEBOMB ? 240 : 420;
        case GOOD_GADGET: return 480;
        default: return 60;
    }
}

// --- Fejlődés ----------------------------------------------------------------

void craft_choose(Craft *c, int prof)
{
    if (c->prof == prof || prof <= PROF_NONE || prof >= PROF_COUNT)
        return;
    c->prof = prof;
    c->rank = 0;
    c->skill = 1;
    c->known = 1; // Az elsőt ajándékba kapja
}

int craft_skill_cap(const Craft *c)
{
    int cap = (c->rank + 1) * RANK_STEP;
    return c->side && cap > SIDE_CAP ? SIDE_CAP : cap;
}

int craft_rank_price(const Craft *c)
{
    static const uint16_t price[] = { 40, 120, 300 };
    return c->prof && c->rank < (c->side ? SIDE_CAP / RANK_STEP - 1 : 3) && c->skill >= craft_skill_cap(c) ? price[c->rank] : 0;
}

bool craft_rank_up(Craft *c)
{
    if (!craft_rank_price(c))
        return false;
    c->rank++;
    return true;
}

int craft_price(const RecipeDef *r)
{
    return 5 + r->skill / 3;
}

bool craft_teachable(const Craft *c, int index)
{
    const RecipeDef *r = craft_recipe(c->prof, index);
    return r && r->source == FROM_TEACH && !craft_knows(c, index) && c->skill >= r->skill;
}

void craft_learn(Craft *c, int index)
{
    if (craft_recipe(c->prof, index))
        c->known |= 1 << index;
}

int craft_read(Rng *rng, Craft *c, int material)
{
    int source = material == MAT_SCROLL ? FROM_DROP : FROM_HIDDEN, found[RECIPES_EACH], n = 0;
    if (!craft_have(c, material))
        return -1;
    for (int i = 0; i < craft_recipe_count(c->prof); i++)
        if (craft_recipe(c->prof, i)->source == source && !craft_knows(c, i))
            found[n++] = i;
    // Ha a tekercsesből elfogyott, bármelyik jó, amihez hamarosan felnő.
    for (int i = 0; !n && i < craft_recipe_count(c->prof); i++)
    {
        const RecipeDef *r = craft_recipe(c->prof, i);
        if (r->source != FROM_QUEST && !craft_knows(c, i) && r->skill <= c->skill + 60)
            found[n++] = i;
    }
    if (!n)
    {
        int room = craft_skill_cap(c) - c->skill;
        if (!c->prof || room <= 0)
            return READ_NOTHING;
        craft_take(c, material, 1);
        c->skill += room > 2 ? 2 : room;
        return READ_TRICK;
    }
    int index = found[rng_range(rng, 0, n - 1)];
    craft_take(c, material, 1);
    craft_learn(c, index);
    return index;
}

// --- Zsák --------------------------------------------------------------------

static uint8_t *stack(Craft *c, int kind)
{
    int good = kind - GOOD_BASE;
    return craft_material(kind) ? &c->mats[kind]
           : !craft_good(good) ? NULL : good < GOOD_OLD ? &c->goods[good] : &c->spare[good - GOOD_OLD];
}

int craft_stack(int kind)
{
    const GoodDef *good = craft_good(kind - GOOD_BASE);
    return good && good->kind == GOOD_MAGIC ? 1 : STACK_MAX;
}

int craft_have(const Craft *c, int kind)
{
    const uint8_t *n = stack((Craft *)c, kind);
    return n ? *n : 0;
}

int craft_add(Craft *c, int kind, int count)
{
    uint8_t *n = stack(c, kind);
    if (!n)
        return 0;
    if (count > craft_stack(kind) - *n)
        count = craft_stack(kind) - *n;
    *n += count;
    return count;
}

bool craft_take(Craft *c, int kind, int count)
{
    uint8_t *n = stack(c, kind);
    if (!n || *n < count)
        return false;
    *n -= count;
    if (!*n && c->quick && kind == GOOD_BASE + c->quick)
        c->quick = 0;
    return true;
}

// A tárgy hozzávalói közös számozásban. Két része ugyanabból is lehet: akkor összeadja.
static int bill(const RecipeDef *r, const Parts *parts, uint8_t mats[PART_COUNT + 1], uint8_t counts[PART_COUNT + 1])
{
    int n = 0;
    for (int k = 0; k <= PART_COUNT; k++)
    {
        int mat = k == PART_COUNT ? (parts->heart ? MAT_BOSSHEART : 0) : parts_material(parts, k), at = 0;
        if (!mat)
            continue;
        while (at < n && mats[at] != mat)
            at++;
        if (at == n)
        {
            mats[n] = mat;
            counts[n++] = 0;
        }
        counts[at] += k == PART_COUNT ? 1 : parts_need(parts, k, r->id);
    }
    return n;
}

bool craft_affordable(const Craft *c, const RecipeDef *r, const Parts *parts)
{
    if (r->out == OUT_ITEM && parts)
    {
        uint8_t mats[PART_COUNT + 1], counts[PART_COUNT + 1];
        int n = bill(r, parts, mats, counts);
        for (int k = 0; k < n; k++)
            if (craft_have(c, mats[k]) < counts[k])
                return false;
        return true;
    }
    int spice = parts && r->out == OUT_GOOD ? spice_material(parts->spice) : 0;
    bool in = false;
    for (int k = 0; k < NEEDS; k++)
    {
        bool same = r->need[k].n && r->need[k].mat == spice;
        in |= same;
        if (r->need[k].n && c->mats[r->need[k].mat] < r->need[k].n + same)
            return false;
    }
    return !spice || in || craft_have(c, spice);
}

// --- Készítés ----------------------------------------------------------------

// Szív nélkül hősi a teteje, szívvel és mestermunkával legendás: annyi, mint a
// főellenségek holmija.
int craft_rarity(const RecipeDef *r, const Parts *parts, int score)
{
    int rarity = (craft_skill(r, parts) < 2 * RANK_STEP ? RARITY_FINE : RARITY_RARE) + (parts && parts->heart);
    if (score < SCORE_GOOD) rarity--;
    if (score >= SCORE_PERFECT) rarity++;
    return rarity;
}

int craft_item_level(const Parts *parts, int level)
{
    int cap = parts_level(parts) + parts->extra;
    return level > cap ? cap : level > LEVEL_MAX ? LEVEL_MAX : level;
}

bool craft_make(Rng *rng, Craft *c, int index, const Parts *parts, int score, int level, CraftResult *out)
{
    const RecipeDef *r = craft_recipe(c->prof, index);
    Parts plain = craft_plain(c->prof);
    memset(out, 0, sizeof(*out));
    if (!parts)
        parts = &plain;
    if (!r || !craft_knows(c, index) || c->skill < craft_skill(r, parts) || !craft_affordable(c, r, parts))
        return false;
    RecipeHue hue = craft_hue(c, r, parts);
    if (r->out == OUT_ITEM)
    {
        uint8_t mats[PART_COUNT + 1], counts[PART_COUNT + 1];
        int n = bill(r, parts, mats, counts);
        for (int k = 0; k < n; k++)
            craft_take(c, mats[k], counts[k]);
        parts_make(rng, r->id, craft_rarity(r, parts, score), craft_item_level(parts, level), parts, &out->item);
    }
    else
        for (int k = 0; k < NEEDS; k++)
            if (r->need[k].n)
                craft_take(c, r->need[k].mat, r->need[k].n);
    if (r->out == OUT_GOOD)
    {
        out->kind = GOOD_BASE + r->id;
        // A rúna és a kő tartós, abból nem jár ráadás minden jó munkáért.
        bool lasting = goods[r->id].kind >= GOOD_GEM;
        if (parts->spice)
            craft_take(c, spice_material(parts->spice), 1);
        out->count = r->count + spice_extra(parts->spice) + (score >= SCORE_PERFECT && (!lasting || rng_chance(rng, 1, 3)));
        craft_add(c, out->kind, out->count);
    }
    else if (r->out == OUT_BAG)
        out->bag = r->id;

    int chance = craft_chance(hue);
    if (score >= SCORE_PERFECT)
        chance += 15;
    if (hue != HUE_GREY && c->skill < craft_skill_cap(c) && rng_chance(rng, chance, 100))
    {
        c->skill++;
        out->skill_up = true;
    }
    return true;
}

TryResult craft_try(Craft *c, const uint8_t mats[NEEDS], int *index)
{
    int used = 0;
    for (int k = 0; k < NEEDS; k++)
    {
        if (!mats[k])
            continue;
        used++;
        if (!craft_have(c, mats[k]))
            return TRY_NOTHING;
    }
    if (used < 2)
        return TRY_NOTHING;
    TryResult best = TRY_NOTHING;
    for (int i = 0; i < craft_recipe_count(c->prof); i++)
    {
        const RecipeDef *r = craft_recipe(c->prof, i);
        if (r->source != FROM_TRY || craft_knows(c, i))
            continue;
        int wanted = 0, hit = 0;
        for (int k = 0; k < NEEDS; k++)
        {
            if (!r->need[k].n)
                continue;
            wanted++;
            for (int m = 0; m < NEEDS; m++)
                if (mats[m] == r->need[k].mat)
                {
                    hit++;
                    break;
                }
        }
        if (hit == wanted && used == wanted)
        {
            // Már érzi, de a keze még nem tudja: ilyenkor semmi sem vész el.
            if (c->skill < r->skill)
            {
                *index = i;
                return TRY_EARLY;
            }
            best = TRY_FOUND;
            *index = i;
            craft_learn(c, i);
            break;
        }
        if (hit && hit >= wanted - 1)
            best = TRY_WARM;
    }
    for (int k = 0; k < NEEDS; k++)
        if (mats[k])
            craft_take(c, mats[k], 1);
    return best;
}

bool craft_enchant(Item *item, int good)
{
    const GoodDef *g = craft_good(good);
    if (!g || !item->base_id || (g->kind != GOOD_GEM && g->kind != GOOD_RUNE))
        return false;
    int slot = content_item(item->base_id)->slot;
    if (g->kind == GOOD_RUNE && (slot == SLOT_RING || slot == SLOT_AMULET))
        return false; // Ékszerre csak kő fér
    item->affixes[g->kind == GOOD_RUNE ? EXTRA_RUNE : EXTRA_GEM].extra = good;
    return true;
}

// A loot.c innen tudja, mennyit ér a rúna.
bool item_extra(int good, int *stat, int *value, bool *scales)
{
    if (boon_rune(good, stat, value, scales))
        return true;
    const GoodDef *g = craft_good(good);
    if (!g || (g->kind != GOOD_GEM && g->kind != GOOD_RUNE))
        return false;
    *stat = g->effect;
    *value = g->value;
    *scales = g->seconds;
    return true;
}
