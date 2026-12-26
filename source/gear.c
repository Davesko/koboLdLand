#include "gear.h"

#include "craft.h"
#include "tiles.h"

#define RGB(r, g, b) ((r) | (g) << 5 | (b) << 10)
#define PICK(list, bits) (list)[(bits) % (sizeof(list) / sizeof((list)[0]))]

uint16_t gear_mix(uint16_t a, uint16_t b, int t)
{
    int out = 0;
    for (int shift = 0; shift <= 10; shift += 5)
    {
        int from = (a >> shift) & 31, to = (b >> shift) & 31;
        out |= (from + (to - from) * t / 31) << shift;
    }
    return out;
}

static uint32_t hash(uint32_t v)
{
    v ^= v >> 16;
    v *= 0x45d9f3bu;
    v ^= v >> 15;
    v *= 0x2c1b3c6du;
    return v ^ v >> 13;
}

// A négy darab azonos palettát és formanyelvet használ. A mag adja az árnyalatot.
static const struct {
    uint16_t main,trim,gem;
    uint8_t tile,shape,pads,emblem,size,cape;
} suits[] = {
    { RGB(26,13,5), RGB(31,24,9), RGB(9,28,26), TILE_RIVET, HELM_VISOR, PADS_LAYERED, EMBLEM_CROSS, 2, 0 }, // Réz
    { RGB(8,23,23), RGB(31,14,10), RGB(31,28,17), TILE_SCALES, COIF_RIDGE, PADS_FINS, EMBLEM_GEM, 1, 0 }, // Korall
    { RGB(10,17,5), RGB(20,26,8), RGB(31,18,3), TILE_STITCH, HOOD_EARED, PADS_LEAF, EMBLEM_BUTTONS, 0, 1 }, // Moha
    { RGB(22,5,12), RGB(31,18,8), RGB(31,28,15), TILE_STRIPES, HAT_TURBAN, PADS_ROUND, EMBLEM_STRIPE, 1, 1 }, // Selyem
    { RGB(9,8,12), RGB(28,8,3), RGB(31,20,4), TILE_RIBS, HELM_HORNED, PADS_SPIKED, EMBLEM_GEM, 3, 0 }, // Bazalt
    { RGB(12,19,29), RGB(22,30,31), RGB(8,30,31), TILE_RINGS, COIF_KETTLE, PADS_GLASS, EMBLEM_STRIPE, 2, 1 }, // Dér
    { RGB(17,5,4), RGB(31,16,6), RGB(25,30,6), TILE_SCALES, HOOD_BANDIT, PADS_FINS, EMBLEM_CROSS, 2, 0 }, // Drák
    { RGB(8,5,19), RGB(21,12,30), RGB(9,31,31), TILE_STARS, HAT_WIZARD, PADS_GEM, EMBLEM_GEM, 3, 1 }, // Éj
    { RGB(29,24,13), RGB(31,17,2), RGB(31,31,23), TILE_ENGRAVED, HELM_WINGED, PADS_WING, EMBLEM_CROSS, 3, 1 }, // Nap
    { RGB(5,9,20), RGB(12,22,31), RGB(31,30,11), TILE_RIBS, COIF_NASAL, PADS_FINS, EMBLEM_GEM, 3, 1 }, // Vihar
    { RGB(6,14,12), RGB(13,28,13), RGB(31,7,17), TILE_STUDS, HOOD_FEATHER, PADS_LEAF, EMBLEM_STRIPE, 1, 1 }, // Tövis
    { RGB(23,19,29), RGB(10,26,28), RGB(31,13,22), TILE_QUILT, HAT_MITRE, PADS_GLASS, EMBLEM_GEM, 2, 1 }, // Opál
};
_Static_assert(4 * sizeof(suits)/sizeof(suits[0]) == ITEM_OPAL_LEGS-ITEM_BRASS_HEAD+1, "Szettek");

// Készített tárgy: a színe a fő anyagáé, a köve a díszéé, a szegélye a kötéséé.
static void built(const Item *item, const ItemDef *def, Gear *g)
{
    static const uint16_t ores[MAIN_COUNT] = { RGB(29, 17, 9), RGB(20, 22, 25), RGB(28, 10, 5), RGB(14, 23, 31), RGB(31, 25, 7) };
    static const uint16_t fibers[MAIN_COUNT] = { RGB(25, 22, 14), RGB(27, 27, 31), RGB(30, 11, 6), RGB(15, 24, 31), RGB(31, 27, 15) };
    static const uint16_t dusts[MAIN_COUNT] = { RGB(18, 18, 24), RGB(10, 25, 13), RGB(31, 14, 5), RGB(22, 13, 31), RGB(31, 27, 9) };
    static const uint16_t gems[DECO_ALL] = { RGB(18, 18, 18), RGB(30, 17, 9), RGB(30, 6, 7), RGB(9, 30, 8), RGB(30, 28, 22),
                                               RGB(31, 31, 31), RGB(23, 26, 30), RGB(10, 30, 20), RGB(9, 24, 10),
                                               RGB(31, 13, 2), RGB(12, 29, 31),
                                               // A bossok színei, a csarnokok sorrendjében
                                               RGB(22, 30, 6), RGB(31, 22, 8), RGB(18, 27, 31), RGB(4, 18, 31), RGB(31, 9, 3),
                                               RGB(27, 27, 20), RGB(31, 28, 6), RGB(31, 20, 12), RGB(27, 4, 22),
                                               RGB(20, 15, 27), RGB(29, 31, 29), RGB(16, 31, 31) };
    static const uint16_t trims[2] = { RGB(29, 24, 9), RGB(27, 28, 30) };
    Parts p;
    parts_from_seed(item_seed(item), &p);
    bool soft = def->kind == KIND_CLOTH || def->kind == KIND_LEATHER, rune = def->kind == KIND_STAFF || def->kind == KIND_WAND;
    g->main = (soft ? fibers : rune ? dusts : ores)[p.main];
    if (def->kind == KIND_LEATHER)
        g->main = gear_mix(g->main, RGB(16, 9, 4), 9);
    g->gem = gems[p.deco];
    g->trim = p.deco ? gear_mix(trims[p.bind], g->gem, 8) : trims[p.bind];
    g->size = p.main > 2 ? 3 : 1 + p.main / 2;
    g->glow = item->rarity >= RARITY_LEGENDARY || parts_lord(&p) || item_knacks(item) & KNACK_ELEMENTS;
}

Gear gear_of(const Item *item)
{
    static const uint16_t metals[] = {
        RGB(25, 26, 28), RGB(19, 21, 24), RGB(12, 13, 16), RGB(28, 20, 11), RGB(30, 25, 9), RGB(25, 14, 9),
        RGB(15, 20, 28), RGB(13, 22, 16), RGB(24, 9, 9), RGB(30, 30, 31), RGB(20, 13, 25), RGB(9, 22, 23),
    };
    static const uint16_t hides[] = {
        RGB(31, 31, 31), RGB(20, 21, 22), RGB(31, 24, 16), RGB(22, 31, 20), RGB(31, 18, 16), RGB(15, 15, 17),
        RGB(20, 26, 31), RGB(28, 22, 31),
    };
    static const uint16_t cloths[] = {
        RGB(24, 6, 8), RGB(6, 12, 25), RGB(8, 19, 9), RGB(18, 8, 24), RGB(28, 21, 6), RGB(27, 27, 28), RGB(8, 8, 10),
        RGB(7, 21, 22), RGB(29, 14, 20), RGB(28, 13, 4), RGB(16, 11, 7), RGB(14, 17, 20),
    };
    static const uint16_t dull[] = { RGB(17, 14, 10), RGB(14, 14, 16), RGB(20, 16, 9), RGB(11, 9, 8) };
    static const uint16_t rich[] = { RGB(30, 24, 7), RGB(28, 28, 30), RGB(29, 18, 10), RGB(8, 8, 10) };
    static const uint16_t rarities[] = {
        RGB(20, 20, 21), RGB(9, 25, 9), RGB(8, 16, 31), RGB(23, 10, 29), RGB(31, 18, 3),
    };
    static const uint16_t gems[] = {
        RGB(31, 6, 8), RGB(8, 28, 12), RGB(8, 18, 31), RGB(26, 10, 31), RGB(31, 27, 8), RGB(10, 30, 30),
        RGB(31, 16, 26), RGB(31, 31, 31),
    };
    static const uint8_t plates[] = { TILE_PLATE, TILE_RIVET, TILE_RIBS, TILE_ENGRAVED };
    static const uint8_t mails[] = { TILE_MAIL, TILE_SCALES, TILE_RINGS };
    static const uint8_t leathers[] = { TILE_LEATHER, TILE_STUDS, TILE_STITCH, TILE_QUILT };
    static const uint8_t fabrics[] = { TILE_CLOTH, TILE_STITCH, TILE_QUILT, TILE_STRIPES, TILE_STARS, TILE_CHECKS };
    static const uint8_t heads[] = { HELM_COUNT, COIF_COUNT, HOOD_COUNT, HAT_COUNT };

    const ItemDef *def = content_item(item->base_id);
    int seed = item_seed(item);
    Gear g = { .main = RGB(14, 11, 8), .trim = RGB(17, 14, 10), .tile = TILE_RAGS };
    if (!def)
        return g;
    int rarity = item->rarity < 5 ? item->rarity : 4;
    uint32_t a = hash(item->base_id * 7349u + seed * 65599u + 11), b = hash(a + 0x9e3779b9u);
    if (seed == SEED_RAG && def->slot != SLOT_WEAPON)
    {
        static const uint16_t rags[] = { RGB(17, 13, 9), RGB(14, 13, 12), RGB(19, 16, 11), RGB(13, 14, 9) };
        g.rag = true;
        g.main = PICK(rags, item->base_id);
        g.shape = HAT_BAND;
        return g;
    }

    int stuff;
    switch (def->kind)
    {
        case KIND_PLATE:
            stuff = 0, g.tile = PICK(plates, a), g.main = PICK(metals, a >> 4);
            break;
        case KIND_MAIL:
            stuff = 1, g.tile = PICK(mails, a), g.main = PICK(metals, a >> 4);
            break;
        case KIND_LEATHER:
            stuff = 2, g.tile = PICK(leathers, a), g.main = PICK(hides, a >> 4);
            // Ezek a csempék szürkék, a bőr színe itt a festésből jön.
            if (g.tile != TILE_LEATHER)
                g.main = gear_mix(g.main, RGB(16, 9, 4), 20);
            break;
        case KIND_CLOTH:
            stuff = 3, g.tile = PICK(fabrics, a), g.main = PICK(cloths, a >> 4);
            break;
        default: // Fegyver, pajzs, ékszer: a fémje színe
            stuff = 0, g.tile = TILE_PLATE, g.main = gear_mix(RGB(31, 31, 31), PICK(metals, a >> 4), 18);
            break;
    }
    g.shape = (a >> 9) % heads[stuff];
    // A ritkaság a dísz színén is felismerhető marad.
    g.trim = rarity == 0 ? PICK(dull, a >> 13) : gear_mix(rarities[rarity], PICK(rich, a >> 13), rarity >= 3 ? 9 : 5);
    g.gem = PICK(gems, a >> 16);
    g.size = b & 3;
    g.lopsided = (b >> 2 & 7) == 0;
    bool plate = def->kind == KIND_PLATE;
    if (def->slot == SLOT_BODY)
    {
        int bold = rarity + (plate ? 2 : 0); // A lemez magában is vállas
        g.pads = bold < 2 ? (b >> 5 & 3 ? PADS_NONE : PADS_ROUND)
               : bold == 2 ? PADS_ROUND + (b >> 5) % 2 : PADS_ROUND + (b >> 5) % (PADS_FINS - 1);
        g.cape = rarity >= RARITY_RARE && (b >> 9 & 7) < (unsigned)rarity * 2 - 1;
        g.skirt = def->kind == KIND_CLOTH ? (b >> 12 & 7) != 0 : (b >> 12 & 3) == 0;
        g.collar = rarity >= 1 && (b >> 14 & 1);
    }
    g.emblem = rarity == 0 ? (b >> 15 & 1 ? EMBLEM_NONE : EMBLEM_BUTTONS) : 1 + (b >> 15) % (EMBLEM_COUNT - 1);
    g.spikes = rarity < 1 ? 0 : (b >> 18) % (rarity + 1);
    if (g.spikes > 3)
        g.spikes = 3;
    g.cuff = rarity >= 1 || (b >> 20 & 1);
    g.crest = rarity >= 1 || (b >> 21 & 3) == 0;
    g.glow = rarity >= RARITY_LEGENDARY;
    int id=item->base_id;
    if ((id>=ITEM_BRASS_HEAD && id<=ITEM_OPAL_LEGS) || (id>=ITEM_BRASS_SHIELD && id<=ITEM_SUN_SHIELD))
    {
        static const int shields[]={0,1,4,8};
        int k=id>=ITEM_BRASS_SHIELD?shields[id-ITEM_BRASS_SHIELD]:(id-ITEM_BRASS_HEAD)/4;
        g.main=gear_mix(suits[k].main,g.main,a%5);
        g.trim=gear_mix(suits[k].trim,g.trim,rarity+1);
        g.gem=suits[k].gem;
        g.tile=suits[k].tile;
        g.shape=suits[k].shape;
        g.size=suits[k].size;
        g.cuff=true;
        g.lopsided=false;
        if(def->slot==SLOT_BODY)
        {
            g.pads=suits[k].pads;
            g.cape=suits[k].cape;
            g.emblem=suits[k].emblem;
            g.skirt=def->kind==KIND_CLOTH || k==8;
            g.collar=g.size>=2;
        }
    }
    if((id>=ITEM_RIME && id<=ITEM_QUAKE) || (id>=ITEM_CALL_WARRIOR && id<=ITEM_CALL_WARDEN))
    {
        switch(weapon_perk(id)->perk)
        {
            case PERK_CHILL: case PERK_SLOW: g.gem=RGB(7,28,31); break;
            case PERK_DRAIN: case PERK_EXECUTE: g.gem=RGB(31,4,12); break;
            case PERK_BRAND: g.gem=RGB(31,20,4); break;
            case PERK_POISON: case PERK_HEAL3: g.gem=RGB(9,31,13); break;
            default: g.gem=RGB(22,10,31); break;
        }
        g.main=gear_mix(g.main,g.gem,13);
        g.trim=gear_mix(g.gem,g.trim,8);
        if(item_unique(id) || item_calling(id)) { g.glow=true; g.size=3; }
    }
    if (item_crafted(item))
        built(item, def, &g);
    return g;
}
