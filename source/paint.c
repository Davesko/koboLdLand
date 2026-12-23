#include "paint.h"

#include <string.h>

#define RGB(r, g, b) ((r) | (g) << 5 | (b) << 10)

const PaintDef paint_defs[PAINT_COLORS] = {
    { "Festetlen", 0, 0, 0 },
    { "Korom", RGB(3, 3, 4), RARITY_COMMON, 20 },
    { "Mész", RGB(30, 30, 29), RARITY_COMMON, 20 },
    { "Rozsda", RGB(22, 6, 4), RARITY_COMMON, 20 },
    { "Moha", RGB(8, 18, 6), RARITY_COMMON, 20 },
    { "Tengerkék", RGB(4, 11, 25), RARITY_COMMON, 20 },
    { "Mustár", RGB(28, 22, 4), RARITY_COMMON, 20 },
    { "Sár", RGB(13, 8, 4), RARITY_COMMON, 20 },
    { "Pinceszürke", RGB(15, 15, 17), RARITY_COMMON, 20 },
    { "Répa", RGB(31, 14, 2), RARITY_FINE, 60 },
    { "Macskanyelv", RGB(31, 17, 22), RARITY_FINE, 60 },
    { "Tegnapi ég", RGB(14, 24, 31), RARITY_FINE, 60 },
    { "Püspöklila", RGB(18, 5, 25), RARITY_FINE, 60 },
    { "Sárkányepe", RGB(20, 31, 4), RARITY_RARE, 0 },
    { "Hősvér", RGB(31, 2, 7), RARITY_HEROIC, 0 },
    { "Folyékony arany", RGB(31, 26, 8), RARITY_LEGENDARY, 0 },
};

PaintBox paint_mine;

int paint_place(const Item *item)
{
    const ItemDef *def = content_item(item->base_id);
    if (!def)
        return -1;
    switch (def->slot)
    {
        case SLOT_HEAD:    return PAINT_HEAD;
        case SLOT_BODY:    return PAINT_BODY;
        case SLOT_HANDS:   return PAINT_HANDS;
        case SLOT_LEGS:    return PAINT_LEGS;
        case SLOT_OFFHAND: return def->kind == KIND_SHIELD ? PAINT_SHIELD : -1;
        default:           return -1;
    }
}

SlotId paint_slot(int place)
{
    static const uint8_t slots[PAINT_PLACES] = { SLOT_HEAD, SLOT_BODY, SLOT_HANDS, SLOT_LEGS, SLOT_OFFHAND };
    return slots[place];
}

const char *paint_face_name(int place, int face)
{
    static const char *const names[PAINT_PLACES][PAINT_FACES] = {
        { "Elöl", "Hátul", "Jobb", "Bal", "Teteje" }, { "Elöl", "Hátul", "Jobb", "Bal", "Ujja" },
        { "Elöl", "Hátul", "Kívül", "Belül", "Ujjak" }, { "Elöl", "Hátul", "Kívül", "Belül", "Csizma" },
        { "Elöl", "Hátul", "Jobb", "Bal", "Teteje" },
    };
    return names[place][face];
}

const uint8_t *paint_art_in(const PaintBox *box, const Item *item)
{
    int at = item_paint(item);
    return at && at <= ITEM_ART_MAX && paint_place(item) >= 0 ? box->art[at - 1] : NULL;
}

const uint8_t *paint_art(const Item *item) { return paint_art_in(&paint_mine, item); }

int paint_get(const uint8_t *art, int face, int x, int y)
{
    return art[face * PAINT_FACE + y * PAINT_ROW + x / 2] >> (x & 1) * 4 & 15;
}

void paint_put(uint8_t *art, int face, int x, int y, int color)
{
    uint8_t *at = &art[face * PAINT_FACE + y * PAINT_ROW + x / 2];
    *at = x & 1 ? (*at & 15) | color << 4 : (*at & 0xf0) | color;
}

bool paint_blank(const uint8_t *art)
{
    for (int i = 0; i < PAINT_BYTES; i++)
        if (art[i])
            return false;
    return true;
}

void paint_cost(const uint8_t *before, const uint8_t *now, uint16_t cost[PAINT_COLORS])
{
    memset(cost, 0, PAINT_COLORS * sizeof(*cost));
    for (int i = 0; i < PAINT_BYTES; i++)
        for (int shift = 0; shift <= 4 && before[i] != now[i]; shift += 4)
        {
            int was = before[i] >> shift & 15, is = now[i] >> shift & 15;
            if (is && is != was)
                cost[is]++;
        }
}

bool paint_enough(const uint8_t *before, const uint8_t *now, int color)
{
    uint16_t cost[PAINT_COLORS];
    paint_cost(before, now, cost);
    return !color || cost[color] < paint_mine.stock[color];
}

void paint_fill(const uint8_t *before, uint8_t *now, int face, int x, int y, int color)
{
    int from = paint_get(now, face, x, y);
    if (from == color)
        return;
    uint16_t cost[PAINT_COLORS];
    paint_cost(before, now, cost);
    int left = color ? paint_mine.stock[color] - cost[color] : PAINT_SIDE * PAINT_SIDE;
    uint8_t queue[PAINT_SIDE * PAINT_SIDE]; // Szélességben terjed, így a kevés festék is kerek foltot ad
    uint16_t seen[PAINT_SIDE] = { 0 };
    int head = 0, tail = 0;
    queue[tail++] = y * PAINT_SIDE + x;
    seen[y] |= 1 << x;
    while (head < tail)
    {
        static const int8_t step[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        int cx = queue[head] % PAINT_SIDE, cy = queue[head] / PAINT_SIDE;
        head++;
        bool free = !color || paint_get(before, face, cx, cy) == color; // Ott már eleve ilyen volt
        if (!free && left-- <= 0)
            return;
        paint_put(now, face, cx, cy, color);
        for (int i = 0; i < 4; i++)
        {
            int nx = cx + step[i][0], ny = cy + step[i][1];
            if (nx < 0 || ny < 0 || nx >= PAINT_SIDE || ny >= PAINT_SIDE || seen[ny] >> nx & 1
                || paint_get(now, face, nx, ny) != from)
                continue;
            seen[ny] |= 1 << nx;
            queue[tail++] = ny * PAINT_SIDE + nx;
        }
    }
}

int paint_free(const Item *worn, const Item *bag, int bag_size)
{
    uint32_t used = 0;
    for (int i = 0; i < SLOT_COUNT; i++)
        used |= 1u << item_paint(&worn[i]);
    for (int i = 0; i < bag_size; i++)
        used |= 1u << item_paint(&bag[i]);
    for (int i = 1; i <= ITEM_ART_MAX; i++)
        if (!(used >> i & 1))
            return i;
    return 0;
}

bool paint_commit(Item *item, const uint8_t *now, const Item *worn, const Item *bag, int bag_size)
{
    static const uint8_t nothing[PAINT_BYTES];
    const uint8_t *before = paint_art(item);
    uint16_t cost[PAINT_COLORS];
    paint_cost(before ? before : nothing, now, cost);
    for (int i = 1; i < PAINT_COLORS; i++)
        if (cost[i] > paint_mine.stock[i])
            return false;
    if (paint_blank(now))
    {
        item->affixes[EXTRA_PAINT].extra = 0;
        return true;
    }
    int at = item_paint(item) ? item_paint(item) : paint_free(worn, bag, bag_size);
    if (!at || paint_place(item) < 0)
        return false;
    memcpy(paint_mine.art[at - 1], now, PAINT_BYTES);
    item->affixes[EXTRA_PAINT].extra = at;
    for (int i = 1; i < PAINT_COLORS; i++)
        paint_mine.stock[i] -= cost[i];
    return true;
}

int paint_add(int color, int amount)
{
    if (color < 1 || color >= PAINT_COLORS)
        return 0;
    int room = PAINT_MAX - paint_mine.stock[color];
    if (amount > room)
        amount = room;
    paint_mine.stock[color] += amount;
    return amount;
}

void paint_starter(PaintBox *box)
{
    for (int i = 1; i <= 6; i++)
        box->stock[i] = 2 * PAINT_JAR;
}

int paint_loot(Rng *rng, int rank)
{
    static const uint8_t chance[] = { 12, 45, 100 };
    // Ritkaságonként a súlya, rangonként
    static const uint8_t weights[3][5] = { { 60, 30, 8, 2, 0 }, { 25, 35, 25, 12, 3 }, { 0, 10, 35, 35, 20 } };
    if (!rng_chance(rng, chance[rank], 100))
        return 0;
    int total = 0, count[5] = { 0 };
    for (int i = 0; i < 5; i++)
        total += weights[rank][i];
    int roll = rng_range(rng, 1, total), rarity = 0;
    while (roll > weights[rank][rarity])
        roll -= weights[rank][rarity++];
    for (int i = 1; i < PAINT_COLORS; i++)
        count[paint_defs[i].rarity]++;
    int pick = rng_range(rng, 1, count[rarity]);
    for (int i = 1; i < PAINT_COLORS; i++)
        if (paint_defs[i].rarity == rarity && --pick == 0)
            return i;
    return 0;
}
