// Ki mit ejt és mekkora eséllyel: a content/loot.def táblázata. A gazda ebből
// sorsol, a Guide pedig ugyanezt mutatja, ezért amit kiír, az mindig igaz.

#ifndef DROP_TABLE_H
#define DROP_TABLE_H

#include "loot.h"

typedef enum { DROP_JUNK, DROP_SKIN, DROP_MAT, DROP_ARMOR, DROP_WEAPON, DROP_JEWEL, DROP_ITEM } DropType;

typedef struct
{
    uint8_t mob, type, what, pct;
} Drop;

enum
{
#define JUNK(id, key, ...) JUNK_##key = id,
#include "junk.def"
#undef JUNK
    JUNK_END = 32,
    JUNK_BASE = 128 // Közös számozásban a készletek után, lásd craft.h
};

typedef struct
{
    const char *name;
    uint8_t price;
} JunkDef;

const JunkDef *junk_def(int id); // Ismeretlenre NULL

const Drop *drop_rows(int mob, int *count); // Egy szörny sorai
// Ennek a kasztnak és mesterségnek ennyi % az esélye.
int drop_pct(const Drop *drop, int class_id, int prof);
bool drop_named(const Drop *drop); // Főellenségnél csak csapatban jár
// Kisorsolja a tárgyat az ARMOR, WEAPON, JEWEL és ITEM sorokhoz.
bool drop_item(Rng *rng, const Drop *drop, int min_rarity, int level, int class_id, Item *out);
void drop_name(const Drop *drop, char *out, int size);

#endif
