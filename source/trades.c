#include "trades.h"

#include <string.h>

Trades trades_mine;

static const struct
{
    const char *name, *text;
    uint8_t mat;
} spices[SPICE_COUNT] = {
    [SPICE_LONG] = { "Kitartó", "Másfélszer annyi ideig hat", MAT_BONE },
    [SPICE_STRONG] = { "Erős", "Negyedével erősebb", MAT_IRON },
    [SPICE_MORE] = { "Bő", "Eggyel több adag lesz", MAT_FLAX },
    [SPICE_FLOAT] = { "Lebegős", "Egy percig alig fog a föld", MAT_FEATHER },
    [SPICE_WOBBLE] = { "Imbolygós", "Egy percig minden mozog", MAT_SPOTCAP },
    [SPICE_RAINBOW] = { "Szivárványos", "Egy percig szivárványt húzol", MAT_DUST1 },
    [SPICE_BURP] = { "Böfögős", "A böfögés lassít mindenkit", MAT_SLIME },
    [SPICE_LORD] = { "Bossos", "Erős és kitartó, plusz egy adag", MAT_BOSSHEART },
};

static int row(int spice) { return spice > 0 && spice < SPICE_COUNT ? spice : 0; }
int spice_material(int spice) { return spices[row(spice)].mat; }
const char *spice_name(int spice) { return row(spice) ? spices[spice].name : ""; }
const char *spice_text(int spice) { return row(spice) ? spices[spice].text : ""; }
int spice_extra(int spice) { return spice == SPICE_MORE || spice == SPICE_LORD; }

bool spice_fits(int good, int spice)
{
    const GoodDef *g = craft_good(good);
    if (!g || g->kind >= GOOD_MAGIC)
        return false;
    bool drink = g->kind <= GOOD_TRIP;
    switch (spice)
    {
        case SPICE_NONE: case SPICE_MORE: case SPICE_LORD: return true;
        case SPICE_LONG:   return g->seconds > 0;
        case SPICE_STRONG: return drink || g->kind == GOOD_BOMB;
        case SPICE_BURP:   return drink;
        default:           return drink && g->kind != GOOD_TRIP; // Annak már van saját mellékhatása
    }
}

// --- Adagok ------------------------------------------------------------------

void batch_trim(Trades *t, const Craft *c)
{
    for (int k = 0; k < BATCHES; k++)
    {
        Batch *b = &t->batches[k];
        int left = row(b->spice) && spice_fits(b->good, b->spice) ? craft_have(c, GOOD_BASE + b->good) : 0;
        for (int j = 0; j < k && left > 0; j++) // Fűszerezett sem lehet több, mint amennyi van
            if (t->batches[j].good == b->good)
                left -= t->batches[j].n;
        if (b->n > left)
            b->n = left > 0 ? left : 0;
        if (!b->n)
            *b = (Batch){ 0 };
    }
}

void batch_add(Trades *t, int good, int spice, int n)
{
    if (!spice || spice == SPICE_MORE || n <= 0) // A több adag már a darabszámban van
        return;
    int at = 0;
    for (int k = 0; k < BATCHES; k++) // Ha nincs üres, a legkisebb adag veszti el az ízét
    {
        Batch *b = &t->batches[k];
        if (b->n && b->good == good && b->spice == spice)
        {
            b->n = b->n + n > STACK_MAX ? STACK_MAX : b->n + n;
            return;
        }
        if (b->n < t->batches[at].n)
            at = k;
    }
    t->batches[at] = (Batch){ good, spice, n };
}

int batch_next(const Trades *t, const Craft *c, int good)
{
    for (int k = 0; k < BATCHES; k++)
        if (t->batches[k].n && t->batches[k].good == good && craft_have(c, GOOD_BASE + good))
            return t->batches[k].spice;
    return SPICE_NONE;
}

void batch_use(Trades *t, int good, int spice)
{
    for (int k = 0; k < BATCHES; k++)
        if (t->batches[k].n && t->batches[k].good == good && t->batches[k].spice == spice)
        {
            if (!--t->batches[k].n)
                t->batches[k] = (Batch){ 0 };
            return;
        }
}

// --- Bossok ------------------------------------------------------------------

bool lord_known(const Trades *t, int hall) { return hall >= 0 && hall < LORD_COUNT && t->lords >> hall & 1; }

// Minden győzelem jobb esély: elsőre a fele, a harmadikra biztos.
bool lord_beaten(Trades *t, int hall, Rng *rng)
{
    if (hall < 0 || hall >= LORD_COUNT || lord_known(t, hall))
        return false;
    t->kills[hall]++;
    if (t->kills[hall] < 3 && !rng_chance(rng, 1, 2))
        return false;
    t->lords |= 1 << hall;
    t->kills[hall] = 0;
    return true;
}

void trades_clean(Trades *t, const Craft *c)
{
    t->lords &= (1 << LORD_COUNT) - 1;
    for (int k = 0; k < LORD_COUNT; k++)
        if (t->kills[k] > 2)
            t->kills[k] = 0;
    batch_trim(t, c);
    if (t->side_prof >= PROF_COUNT || t->side_prof == c->prof || !c->prof)
        t->side_prof = 0;
    if (!t->side_prof)
        t->side_rank = t->side_skill = t->side_known = 0;
    memset(t->spare, 0, sizeof(t->spare));
}

// --- Szétszedés --------------------------------------------------------------

static void yield(Craft *c, Salvage *out, int mat, int n)
{
    n = craft_add(c, mat, n);
    for (int k = 0; k < SALVAGE_KINDS && n > 0; k++)
        if (!out->mats[k] || out->mats[k] == mat)
        {
            out->mats[k] = mat;
            out->counts[k] += n;
            return;
        }
}

void craft_salvage(Rng *rng, Craft *c, const Item *item, Salvage *out)
{
    memset(out, 0, sizeof(*out));
    out->recipe = -1;
    const ItemDef *def = content_item(item->base_id);
    Parts p;
    if (!def)
        return;
    if (parts_of(item, &p)) // A készítettből a saját részei jönnek vissza, nagyjából a fele
    {
        yield(c, out, parts_material(&p, PART_MAIN), (parts_need(&p, PART_MAIN, item->base_id) + 1) / 2);
        if (p.bind)
            yield(c, out, parts_material(&p, PART_BIND), 1);
        if (p.deco && !parts_lord(&p) && rng_chance(rng, 1, 2))
            yield(c, out, parts_material(&p, PART_DECO), 1);
        if (p.heart && rng_chance(rng, 1, 2))
            yield(c, out, MAT_BOSSHEART, 1);
        return;
    }
    int tier = item->level < 13 ? 0 : item->level < 23 ? 1 : item->level < 36 ? 2 : 3, group;
    switch (def->kind)
    {
        case KIND_CLOTH: case KIND_LEATHER:                                  group = GROUP_FIBER; break;
        case KIND_STAFF: case KIND_WAND: case KIND_ORB: case KIND_TOTEM:     group = GROUP_RUNE;  break;
        case KIND_ANY:                                                       group = GROUP_GEM;   break;
        default:                                                             group = GROUP_ORE;   break;
    }
    yield(c, out, craft_gathered(group, tier), 1 + (item->rarity + 1) / 2 + rng_range(rng, 0, 1));
    if (def->kind == KIND_LEATHER || rng_chance(rng, 1, 3))
        yield(c, out, tier > 1 ? MAT_THICKHIDE : MAT_HIDE, 1);
    if (item->rarity >= RARITY_RARE) // A ritkábban van valami díszítő is
    {
        static const uint8_t bits[] = { MAT_FEATHER, MAT_BONE, MAT_SLIME, MAT_QUARTZ, MAT_DUST2, MAT_MOSSTONE, MAT_LAVAEYE, MAT_FROSTGLASS };
        yield(c, out, bits[rng_range(rng, 0, tier > 1 ? 7 : 5)], 1);
    }
    if (item->rarity >= RARITY_LEGENDARY)
        yield(c, out, rng_chance(rng, 1, 4) ? MAT_BOSSHEART : craft_rare(group), 1);
    if (c->prof == PROF_RUNECARVER)
        yield(c, out, craft_gathered(GROUP_RUNE, tier), 1 + item->rarity);

    // Aki szétszedi, néha rájön, hogyan készült: ugyanoda való darab receptje.
    if (!c->prof || !rng_chance(rng, 8 + 8 * item->rarity, 100))
        return;
    for (int i = 0; i < craft_recipe_count(c->prof); i++)
    {
        const RecipeDef *r = craft_recipe(c->prof, i);
        if (r->out == OUT_ITEM && r->source != FROM_QUEST && !craft_knows(c, i)
            && content_item(r->id)->slot == def->slot)
        {
            craft_learn(c, i);
            out->recipe = i;
            return;
        }
    }
}
