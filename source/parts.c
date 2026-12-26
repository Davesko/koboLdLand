#include "parts.h"

#include "craft.h"

#define CRAFTED ITEM_CRAFTED // + a fogása

static const struct
{
    uint8_t skill, level, affix;
} mains[MAIN_COUNT] = {
    { 1, 15, AFFIX_STAMINA }, { 60, 25, AFFIX_TOUGHNESS }, { 135, 38, AFFIX_SHARPNESS },
    { 210, LEVEL_MAX, AFFIX_PRECISION }, { 210, LEVEL_MAX, AFFIX_HEALTH },
};

static const struct
{
    uint8_t mat, skill, affix;
} binds[BIND_COUNT] = {
    [1] = { MAT_HIDE, 1, AFFIX_STAMINA },         { MAT_FLAX, 1, AFFIX_MANA },
    { MAT_BONE, 10, AFFIX_STRENGTH },             { MAT_FEATHER, 10, AFFIX_AGILITY },
    { MAT_SPIDERSILK, 60, AFFIX_INTELLECT },      { MAT_IRON, 60, AFFIX_TOUGHNESS },
    { MAT_THICKHIDE, 100, AFFIX_HEALTH },         { MAT_FIRECOTTON, 135, AFFIX_SHARPNESS },
    { MAT_FROSTSILK, 210, AFFIX_PRECISION },      { MAT_MOONLEAF, 210, AFFIX_INTELLECT },
};

// Ugyanaz a dísz mást tud fegyveren, ruhán és ékszeren.
static const struct
{
    uint8_t mat, skill, weapon, armor, jewel;
} decos[DECO_COUNT] = {
    [1] = { MAT_COPPER, 15, KNACK_GREED, KNACK_GREED, KNACK_GREED },
    { MAT_SPOTCAP, 15, KNACK_FUME, KNACK_FUME, KNACK_FUME },
    { MAT_SLIME, 25, KNACK_VENOM, KNACK_BURP, KNACK_BURP },
    { MAT_BONE, 40, KNACK_TWIN, KNACK_THORN, KNACK_TWIN },
    { MAT_FEATHER, 50, KNACK_SPRING, KNACK_SWIFT, KNACK_SWIFT },
    { MAT_QUARTZ, 60, KNACK_NOSE, KNACK_NOSE, KNACK_NOSE },
    { MAT_DUST2, 75, KNACK_TALK, KNACK_TALK, KNACK_TALK },
    { MAT_MOSSTONE, 90, KNACK_HARVEST, KNACK_HARVEST, KNACK_HARVEST },
    { MAT_LAVAEYE, 135, KNACK_FIRE, KNACK_THORN, KNACK_SPRING },
    { MAT_FROSTGLASS, 180, KNACK_FROST, KNACK_SHELL, KNACK_SHELL },
};

static const struct
{
    const char *name, *text;
} knacks[KNACK_COUNT] = {
    [KNACK_FIRE] = { "Tüzes", "Az ütés éget, a 3. lángra kap" },
    [KNACK_FROST] = { "Fagyos", "Az ütés lassít, a 3. jeges" },
    [KNACK_VENOM] = { "Mérges", "Az ütés mérgez" },
    [KNACK_TWIN] = { "Dupla", "Néha kétszer üt" },
    [KNACK_SPRING] = { "Rugós", "Gurulás után +30% ütés" },
    [KNACK_THORN] = { "Tüskés", "Aki megüt, az megbánja" },
    [KNACK_SHELL] = { "Héjas", "Gurulás után rövid pajzs" },
    [KNACK_SWIFT] = { "Fürge", "8%-kal gyorsabban futsz" },
    [KNACK_GREED] = { "Kapzsi", "Több garas az ellenfelekből" },
    [KNACK_HARVEST] = { "Bőkezű", "Gyakran eggyel több anyag" },
    [KNACK_NOSE] = { "Szimatoló", "A ládák látszanak a térképen" },
    [KNACK_TALK] = { "Beszélő", "Mindenhez van egy szava" },
    [KNACK_FUME] = { "Füstölgő", "Magától pöfékel, kis füstöt ad" },
    [KNACK_BURP] = { "Böfögő", "Ital után lassító böfögés" },
};

static const struct
{
    const char *name, *text;
    uint8_t skill, one, two;
} lords[LORD_COUNT] = {
    { "Spórás", "Mérgez, és magától pöfékel", 200, KNACK_VENOM, KNACK_FUME },
    { "Kalapált", "Tüskés, gurulás után pajzs", 130, KNACK_THORN, KNACK_SHELL },
    { "Kántáló", "Fagyaszt, és van hozzá szava", 225, KNACK_FROST, KNACK_TALK },
    { "Áradó", "Gyorsabb futás, rugós ütés", 80, KNACK_SWIFT, KNACK_SPRING },
    { "Izzó", "Éget, és aki megüt, megbánja", 150, KNACK_FIRE, KNACK_THORN },
    { "Holdfényes", "Néha duplán üt, ládát szimatol", 110, KNACK_TWIN, KNACK_NOSE },
    { "Vámos", "Több garas, és ládát szimatol", 40, KNACK_GREED, KNACK_NOSE },
    { "Gágogó", "Néha duplán üt, ital után böfög", 60, KNACK_TWIN, KNACK_BURP },
    { "Zárórás", "Éget, és néha duplán üt", 240, KNACK_FIRE, KNACK_TWIN },
    { "Kongó", "Rugós ütés, gurulás után pajzs", 170, KNACK_SPRING, KNACK_SHELL },
    { "Sós", "Mérgez, és több anyagot ad", 185, KNACK_VENOM, KNACK_HARVEST },
    { "Szilánkos", "Fagyaszt, és néha duplán üt", 215, KNACK_FROST, KNACK_TWIN },
};

static bool lordly(int knack) { return knack >= KNACK_COUNT && knack < KNACK_COUNT + LORD_COUNT; }
int lord_skill(int hall) { return lords[hall].skill; }

const char *knack_name(int knack)
{
    return lordly(knack) ? lords[knack - KNACK_COUNT].name : knack > 0 && knack < KNACK_COUNT ? knacks[knack].name : "";
}

const char *knack_text(int knack)
{
    return lordly(knack) ? lords[knack - KNACK_COUNT].text : knack > 0 && knack < KNACK_COUNT ? knacks[knack].text : "";
}

unsigned knack_mask(int knack)
{
    return lordly(knack) ? KNACK_BIT(lords[knack - KNACK_COUNT].one) | KNACK_BIT(lords[knack - KNACK_COUNT].two)
           : knack > 0 && knack < KNACK_COUNT ? KNACK_BIT(knack) : 0;
}

int parts_lord(const Parts *p) { return p->deco >= DECO_COUNT ? p->deco - DECO_COUNT + 1 : 0; }

bool knack_stat(int knack, int *stat, int *value, bool *scales)
{
    *scales = knack != KNACK_TALK;
    *stat = knack == KNACK_TALK ? STAT_CRIT : knack == KNACK_FUME ? STAT_MANA : STAT_HP;
    *value = knack == KNACK_TALK ? 12 : 5;
    return knack == KNACK_TALK || knack == KNACK_FUME || knack == KNACK_BURP;
}

int parts_group(int prof)
{
    switch (prof)
    {
        case PROF_TAILOR:     return GROUP_FIBER;
        case PROF_RUNECARVER: return GROUP_RUNE;
        case PROF_JEWELER:    return GROUP_GEM;
        default:              return GROUP_ORE;
    }
}

int parts_material(const Parts *p, PartId part)
{
    if (part == PART_MAIN)
        return p->main < TIERS ? craft_gathered(p->group, p->main) : craft_rare(p->group);
    if (part == PART_DECO && parts_lord(p))
        return MAT_BOSSHEART;
    return part == PART_BIND ? binds[p->bind].mat : decos[p->deco].mat;
}

int parts_need(const Parts *p, PartId part, int base_id)
{
    static const uint8_t mass[SLOT_COUNT] = { [SLOT_WEAPON] = 5, [SLOT_OFFHAND] = 4, [SLOT_HEAD] = 4, [SLOT_BODY] = 6,
                                              [SLOT_HANDS] = 4, [SLOT_LEGS] = 5, [SLOT_RING] = 3, [SLOT_AMULET] = 3 };
    if (!parts_material(p, part))
        return 0;
    if (part != PART_MAIN)
        return (part == PART_BIND && binds[p->bind].mat == MAT_MOONLEAF) || (part == PART_DECO && parts_lord(p)) ? 1 : 2;
    return p->main < TIERS ? mass[content_item(base_id)->slot] : 2;
}

static int most(int a, int b) { return a > b ? a : b; }

int parts_skill(const Parts *p)
{
    int skill = most(mains[p->main].skill, most(binds[p->bind].skill,
                     parts_lord(p) ? lords[parts_lord(p) - 1].skill : decos[p->deco].skill));
    return p->heart ? most(skill, HEART_SKILL) : skill;
}

int parts_level(const Parts *p) { return mains[p->main].level; }

int parts_teach(const Parts *p) { return p->main < TIERS - 1 ? mains[p->main + 1].skill : SKILL_CAP; }

const char *parts_name(PartId part, int base_id)
{
    const ItemDef *def = content_item(base_id);
    if (part == PART_DECO)
        return "Dísz";
    bool main = part == PART_MAIN;
    switch (def->kind)
    {
        case KIND_SWORD: case KIND_AXE: case KIND_DAGGER: case KIND_SPEAR: case KIND_CHAKRAM:
            return main ? "Penge" : "Markolat";
        case KIND_BOW: case KIND_CROSSBOW:
            return main ? "Ív" : "Húr";
        case KIND_MACE: case KIND_HAMMER: case KIND_STAFF: case KIND_WAND: case KIND_TOTEM: case KIND_ORB:
            return main ? "Feje" : "Nyele";
        case KIND_SHIELD:
            return main ? "Lapja" : "Fogója";
        case KIND_ANY:
            return main ? "Köve" : "Foglalat";
        case KIND_PLATE: case KIND_MAIL:
            return main ? "Fémje" : "Bélés";
        default:
            return main ? "Anyaga" : "Varrás";
    }
}

int parts_knack(const Parts *p, int base_id)
{
    if (parts_lord(p))
        return KNACK_COUNT + parts_lord(p) - 1;
    int slot = content_item(base_id)->slot;
    return slot == SLOT_WEAPON ? decos[p->deco].weapon
           : slot == SLOT_OFFHAND || slot == SLOT_RING || slot == SLOT_AMULET ? decos[p->deco].jewel : decos[p->deco].armor;
}

// --- A tárgyban --------------------------------------------------------------

static uint16_t pack(const Parts *p)
{
    // A dísz ötödik bitje a legfelső, mert a bossrajzok később jöttek.
    return p->main | p->bind << 3 | (p->deco & 15) << 7 | p->heart << 11 | p->group << 12 | p->deco >> 4 << 15;
}

bool parts_of(const Item *item, Parts *out)
{
    const ItemAffix *a = &item->affixes[ITEM_AFFIX_MAX - 1];
    if (a->id < CRAFTED)
        return false;
    *out = (Parts){ .main = a->value & 7, .bind = a->value >> 3 & 15, .deco = (a->value >> 7 & 15) | a->value >> 15 << 4,
                    .heart = a->value >> 11 & 1, .group = a->value >> 12 & 7 };
    return true;
}

// A formák egyszerűek, a bossok holmija viszont eleve erősebb alapú. A jó anyag ezt
// hozza be: dérércből a készített annyit ér, mint az ő zsákmányuk. Az egyedi receptek
// munkái maguktól is erősek.
void parts_base(const Item *item, int *attack, int *armor)
{
    static const uint8_t weapon[MAIN_COUNT] = { 10, 12, 14, 16, 17 }, more[MAIN_COUNT] = { 0, 10, 20, 25, 30 };
    static const uint8_t jewel[MAIN_COUNT][2] = { { 2, 1 }, { 3, 2 }, { 5, 2 }, { 6, 3 }, { 7, 3 } };
    static const uint8_t offhand[MAIN_COUNT][2] = { { 2, 1 }, { 3, 1 }, { 4, 2 }, { 4, 4 }, { 5, 4 } };
    const ItemDef *def = content_item(item->base_id);
    Parts p;
    *attack = def->attack;
    *armor = def->armor;
    if (!parts_of(item, &p) || p.main >= MAIN_COUNT || (def->id >= ITEM_HOWL_HELM && def->id <= ITEM_POCKET_WATCH))
        return;
    if (def->slot == SLOT_WEAPON)
        *attack = most(def->attack, weapon[p.main]);
    else if (def->kind == KIND_ANY)
    {
        const uint8_t *least = def->slot == SLOT_OFFHAND ? offhand[p.main] : jewel[p.main];
        *attack = most(def->attack, least[0]);
        *armor = most(def->armor, least[1]);
    }
    else
        *armor = (def->armor * (100 + more[p.main]) + 99) / 100;
}

bool parts_valid(const Item *item)
{
    Parts p;
    return parts_of(item, &p) && p.main < MAIN_COUNT && p.bind < BIND_COUNT && p.deco < DECO_ALL
           && p.group < GATHER_GROUPS && item->affixes[ITEM_AFFIX_MAX - 1].id == CRAFTED + parts_knack(&p, item->base_id);
}

int item_knack(const Item *item)
{
    int id = item->affixes[ITEM_AFFIX_MAX - 1].id;
    return id > CRAFTED && id < CRAFTED + KNACK_COUNT + LORD_COUNT ? id - CRAFTED : KNACK_NONE;
}

unsigned item_knacks(const Item *item) { return knack_mask(item_knack(item)); }

unsigned knack_mine;

unsigned parts_worn(const Item *worn)
{
    unsigned mask = 0;
    for (int s = 0; s < SLOT_COUNT; s++)
        if (worn[s].base_id)
            mask |= item_knacks(&worn[s]);
    return mask;
}

static void set_affix(Item *item, int at, int id, bool full)
{
    const AffixDef *a = content_affix(id);
    int value = full ? a->max : (a->min + a->max + 1) / 2;
    item->affixes[at].id = id;
    item->affixes[at].value = a->scales ? scale_by_level(value, item->level) : value;
}

void parts_apply(Item *item, const Parts *p)
{
    int room = content_rarity(item->rarity)->affixes;
    if (room > ITEM_AFFIX_MAX - 1)
        room = ITEM_AFFIX_MAX - 1;
    int own[2] = { mains[p->main].affix, binds[p->bind].affix };
    if (own[1] == own[0]) // Kétszer ugyanaz nem lehet: ilyenkor a fő anyag engedi át a helyét
        own[0] = AFFIX_HEALTH == own[1] ? AFFIX_STAMINA : AFFIX_HEALTH;
    if (own[1])
    {
        int swap = own[0]; // Ha csak egy hely van, azt a kötés kapja: azt választotta külön
        own[0] = own[1];
        own[1] = swap;
    }
    int at = 0;
    for (int k = 0; k < 2 && at < room; k++)
        if (own[k])
            set_affix(item, at++, own[k], true);
    for (; at < room; at++) // A többi véletlen, de ne ismételje a részekét
    {
        int id = item->affixes[at].id;
        bool taken = !content_affix(id);
        for (int k = 0; k < at; k++)
            taken |= item->affixes[k].id == id;
        for (id = 1; taken && id <= content_affix_count; id++)
        {
            taken = false;
            for (int k = 0; k < at; k++)
                taken |= item->affixes[k].id == id;
            if (!taken)
                set_affix(item, at, id, false);
        }
    }
    ItemAffix *mark = &item->affixes[ITEM_AFFIX_MAX - 1];
    mark->id = CRAFTED + parts_knack(p, item->base_id);
    mark->value = pack(p);
    item->affixes[EXTRA_SEED].extra = parts_seed(p);
}

void parts_make(Rng *rng, int base_id, int rarity, int level, const Parts *p, Item *out)
{
    item_make(rng, base_id, rarity, level, out);
    if (out->base_id)
        parts_apply(out, p);
}

// --- Kinézet -----------------------------------------------------------------

int parts_seed(const Parts *p)
{
    return SEED_FIRST + p->main + MAIN_COUNT * (p->deco + DECO_ALL * (p->bind & 1));
}
_Static_assert(SEED_FIRST + MAIN_COUNT * DECO_ALL * 2 <= 256, "A mag egy bájt");

void parts_from_seed(int seed, Parts *out)
{
    seed = seed < SEED_FIRST ? 0 : seed - SEED_FIRST;
    *out = (Parts){ .main = seed % MAIN_COUNT, .deco = seed / MAIN_COUNT % DECO_ALL,
                    .bind = seed / (MAIN_COUNT * DECO_ALL) & 1 };
}

void parts_show(Item *item)
{
    Parts p;
    if (!content_item(item->base_id))
        return;
    parts_from_seed(item_seed(item), &p);
    ItemAffix *mark = &item->affixes[ITEM_AFFIX_MAX - 1];
    mark->id = CRAFTED + parts_knack(&p, item->base_id);
    mark->value = pack(&p);
}
