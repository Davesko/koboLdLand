#include "carry.h"

#include <string.h>

Carry carry_new(int class_id, int level)
{
    Carry c = { .class_id = class_id, .level = level };
    Progress progress = { class_id, level, 0 };
    SkillBook book;
    SkillBar bar;
    skill_defaults(&book, &bar, &progress);
    memcpy(c.rank, book.rank, sizeof(c.rank));
    for (int i = 0; i < SKILL_SLOTS; i++)
        c.bar[i] = bar.id[i];
    return c;
}

static bool book_ok(const Carry *c)
{
    Progress progress = { c->class_id, c->level, 0 };
    SkillBook book;
    memcpy(book.rank, c->rank, sizeof(book.rank));
    for (int i = 0; i < SKILL_NODES; i++)
    {
        if (!c->rank[i])
            continue;
        const SkillDef *skill = skill_at(c->class_id, i);
        if (!skill || c->rank[i] > SKILL_RANK_MAX || skill->level > c->level
            || (skill->tier && !c->rank[i - 1]))
            return false;
    }
    return skill_points_left(&progress, &book) >= 0;
}

void carry_clean(Carry *c, int class_id)
{
    if (c->level < 1 || c->level > LEVEL_MAX)
        c->level = 1;
    if (c->class_id != class_id || !book_ok(c))
    {
        // Más kaszté, vagy közben változott a képességfa: a pontok visszajárnak.
        Carry fresh = carry_new(class_id, c->level);
        memcpy(c->bar, fresh.bar, sizeof(c->bar));
        memcpy(c->rank, fresh.rank, sizeof(c->rank));
        c->class_id = class_id;
    }
    for (int i = 0; i < SKILL_SLOTS; i++)
    {
        const SkillDef *skill = content_skill(c->bar[i]);
        bool good = skill && skill->class_id == class_id && c->rank[skill_node(skill)];
        for (int k = 0; k < i; k++)
            good = good && c->bar[k] != c->bar[i];
        if (!good)
            c->bar[i] = 0;
    }
    uint32_t next = xp_to_next(c->level);
    if (c->xp >= next)
        c->xp = next ? next - 1 : 0;
    if (c->garas > GARAS_MAX)
        c->garas = GARAS_MAX;
    if (c->bond > BOND_MAX)
        c->bond = BOND_MAX;
    if (c->potions > CARRY_POTIONS)
        c->potions = CARRY_POTIONS;
    for (int i = 0; i < LINES; i++)
    {
        if (c->journal.stage[i] > STAGES)
            c->journal.stage[i] = STAGES;
        const Quest *quest = journal_current(&c->journal, i);
        if (!quest || !(c->journal.taken >> i & 1))
        {
            c->journal.taken &= ~(1 << i);
            c->journal.count[i] = 0;
        }
        else if (c->journal.count[i] > quest->count)
            c->journal.count[i] = quest->count;
    }
    c->journal.taken &= (1 << LINES) - 1;
    memset(c->spare, 0, sizeof(c->spare));
}

// --- Darabok ---------------------------------------------------------------

#define WORN_AT (PIECE * PIECE_WORN)
_Static_assert(sizeof(Carry) + 2 == WORN_AT, "A viselt tárgyak a 14. darabnál kezdődnek");
_Static_assert(2 * (SLOT_COUNT - 1) + 1 == PIECE * (PIECES - PIECE_WORN), "A viselt tárgyak helye");

static uint16_t check(const uint8_t *data, int size)
{
    uint16_t crc = 0xffff; // CRC-16/CCITT
    for (int i = 0; i < size; i++)
    {
        crc ^= data[i] << 8;
        for (int bit = 0; bit < 8; bit++)
            crc = crc & 0x8000 ? crc << 1 ^ 0x1021 : crc << 1;
    }
    return crc;
}

void carry_pack(const Carry *carry, const Item worn[SLOT_COUNT], uint8_t out[PIECE * PIECES])
{
    memcpy(out, carry, sizeof(*carry));
    uint16_t crc = check(out, sizeof(*carry));
    out[sizeof(*carry)] = crc;
    out[sizeof(*carry) + 1] = crc >> 8;
    uint8_t *at = out + WORN_AT;
    for (int slot = 1; slot < SLOT_COUNT; slot++)
    {
        uint16_t packed = worn[slot].base_id | worn[slot].rarity << 12;
        *at++ = packed;
        *at++ = packed >> 8;
    }
    *at = check(out + WORN_AT, at - out - WORN_AT);
}

void piece_add(PieceBox *box, int part, const uint8_t bytes[PIECE])
{
    if (part < 0 || part >= PIECES)
        return;
    memcpy(box->data + part * PIECE, bytes, PIECE);
    box->have |= 1u << part;
}

bool piece_carry(PieceBox *box, Carry *out)
{
    const uint32_t all = (1u << PIECE_WORN) - 1;
    if ((box->have & all) != all)
        return false;
    const uint8_t *crc = box->data + sizeof(*out);
    if (check(box->data, sizeof(*out)) != (crc[0] | crc[1] << 8))
    {
        box->have &= ~all; // Közben változott, két állapot keveredett
        return false;
    }
    memcpy(out, box->data, sizeof(*out));
    return true;
}

bool piece_worn(PieceBox *box, Item worn[SLOT_COUNT])
{
    const uint32_t all = ((1u << PIECES) - 1) & ~((1u << PIECE_WORN) - 1);
    if ((box->have & all) != all)
        return false;
    box->have &= ~all;
    const uint8_t *at = box->data + WORN_AT;
    if ((uint8_t)check(at, 2 * (SLOT_COUNT - 1)) != at[2 * (SLOT_COUNT - 1)])
        return false;
    for (int slot = 1; slot < SLOT_COUNT; slot++, at += 2)
    {
        int packed = at[0] | at[1] << 8, base = packed & 0xfff, rarity = packed >> 12;
        const ItemDef *def = content_item(base);
        worn[slot] = def && (int)def->slot == slot && content_rarity(rarity)
                     ? (Item){ .base_id = base, .rarity = rarity, .level = 1 } : (Item){ 0 };
    }
    return true;
}
