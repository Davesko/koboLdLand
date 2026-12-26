#include "carry.h"
#include "parts.h"

#include <stddef.h>
#include <string.h>

#include "grades.h"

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
    return tree_valid(&book, &progress);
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
    SkillBook book;
    memcpy(book.rank, c->rank, sizeof(book.rank));
    for (int i = 0; i < SKILL_SLOTS; i++)
    {
        const SkillDef *skill = content_skill(c->bar[i]);
        bool good = skill && skill->class_id == class_id && skill_rank(&book, skill);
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
    if (c->breed >= BREED_COUNT)
        c->breed = BREED_EARED;
    if (c->grade > GRADE_MAX || c->level < GRADE_LEVEL)
        c->grade = 0;
    memset(c->spare, 0, sizeof(c->spare));
}

// --- Darabok ---------------------------------------------------------------

#define STATE_SIZE sizeof(Carry)
#define CHIPS_AT offsetof(Carry, spare) // A tartalék mindig 0, a helyén a zseton utazik
_Static_assert(sizeof(((Carry *)0)->spare) >= 4, "A zseton helye");
#define WORN_AT (PIECE * PIECE_WORN)
_Static_assert(STATE_SIZE + 2 <= WORN_AT, "A külső a PIECE_WORN. darabnál kezdődik");
#define WEAPON_MARK 0x800 // Az első nem fegyver helyén: a fegyvere készített. A tárgyak azonosítója 11 bites
_Static_assert(ITEM_OPAL_LEGS < WEAPON_MARK, "Az azonosító helye");
#define OUTFIT_SIZE (sizeof(KoboldLook) + 3 * (SLOT_COUNT - 1) + 1 + 4 + sizeof(DenLook))
_Static_assert(WORN_AT + OUTFIT_SIZE + 2 <= PIECE * PIECES, "A külső helye");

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

void carry_pack(const Carry *carry, uint32_t chips, const Outfit *outfit, uint8_t out[PIECE * PIECES])
{
    memset(out, 0, PIECE * PIECES);
    memcpy(out, carry, sizeof(*carry));
    for (int i = 0; i < 4; i++)
        out[CHIPS_AT + i] = chips >> i * 8;
    uint16_t crc = check(out, STATE_SIZE);
    out[STATE_SIZE] = crc;
    out[STATE_SIZE + 1] = crc >> 8;
    uint8_t *at = out + WORN_AT;
    memcpy(at, &outfit->look, sizeof(outfit->look));
    at += sizeof(outfit->look);
    *at++ = item_seed(&outfit->worn[SLOT_WEAPON]);
    for (int slot = 1; slot < SLOT_COUNT; slot++)
    {
        uint16_t packed = outfit->worn[slot].base_id | outfit->worn[slot].rarity << 12 | item_crafted(&outfit->worn[slot]) << 15;
        if (slot == 1 && item_crafted(&outfit->worn[SLOT_WEAPON]))
            packed |= WEAPON_MARK;
        *at++ = packed;
        *at++ = packed >> 8;
        *at++ = item_seed(&outfit->worn[slot]);
    }
    for (int i = 0; i < 4; i++)
        *at++ = outfit->faces >> i * 8;
    memcpy(at, &outfit->den, sizeof(outfit->den));
    at += sizeof(outfit->den);
    crc = check(out + WORN_AT, OUTFIT_SIZE);
    *at++ = crc;
    *at = crc >> 8;
}

void piece_add(PieceBox *box, int part, const uint8_t bytes[PIECE])
{
    if (part < 0 || part >= PIECES)
        return;
    memcpy(box->data + part * PIECE, bytes, PIECE);
    box->have |= 1ull << part;
}

bool piece_carry(PieceBox *box, Carry *out, uint32_t *chips)
{
    const uint64_t all = (1ull << PIECE_WORN) - 1;
    if ((box->have & all) != all)
        return false;
    const uint8_t *crc = box->data + STATE_SIZE;
    if (check(box->data, STATE_SIZE) != (crc[0] | crc[1] << 8))
    {
        box->have &= ~all; // Közben változott, két állapot keveredett
        return false;
    }
    memcpy(out, box->data, sizeof(*out));
    *chips = 0;
    for (int i = 0; i < 4; i++)
        *chips |= (uint32_t)box->data[CHIPS_AT + i] << i * 8;
    memset(out->spare, 0, sizeof(out->spare));
    return true;
}

bool piece_outfit(PieceBox *box, Outfit *outfit)
{
    const uint64_t all = ((1ull << PIECES) - 1) & ~((1ull << PIECE_WORN) - 1);
    if ((box->have & all) != all)
        return false;
    box->have &= ~all;
    const uint8_t *at = box->data + WORN_AT, *crc = at + OUTFIT_SIZE;
    if (check(at, OUTFIT_SIZE) != (crc[0] | crc[1] << 8))
        return false;
    memset(outfit, 0, sizeof(*outfit));
    memcpy(&outfit->look, at, sizeof(outfit->look));
    look_clean(&outfit->look);
    at += sizeof(outfit->look);
    outfit->worn[SLOT_WEAPON].affixes[EXTRA_SEED].extra = *at++;
    if (at[1] << 8 & WEAPON_MARK) // A fegyver fajtája külön jön, akkor lesz teljes: parts_show
        outfit->worn[SLOT_WEAPON].affixes[ITEM_AFFIX_MAX - 1].id = ITEM_CRAFTED;
    for (int slot = 1; slot < SLOT_COUNT; slot++, at += 3)
    {
        int packed = at[0] | at[1] << 8, base = packed & (WEAPON_MARK - 1), rarity = packed >> 12 & 7;
        const ItemDef *def = content_item(base);
        if (!def || (int)def->slot != slot || !content_rarity(rarity))
            continue;
        outfit->worn[slot] = (Item){ .base_id = base, .rarity = rarity, .level = 1 };
        outfit->worn[slot].affixes[EXTRA_SEED].extra = at[2];
        if (packed >> 15)
            parts_show(&outfit->worn[slot]);
    }
    for (int i = 0; i < 4; i++)
        outfit->faces |= (uint32_t)at[i] << i * 8;
    memcpy(&outfit->den, at + 4, sizeof(outfit->den));
    den_clean(&outfit->den);
    return true;
}
