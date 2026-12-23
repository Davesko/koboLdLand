// Rajzok a térképen: a Toll gombbal saját jegyzeteket lehet a világ- és a helyi
// térképre írni. Világkoordinátás töréspontok, ezért minden nagyításban a
// helyükön maradnak. A karakterrel mentődnek. Ha betelik, a legrégebbi vonal tűnik el.

#ifndef INK_H
#define INK_H

#include <stdbool.h>
#include <stdint.h>

#define INK_POINTS 191
#define INK_COLORS 3

typedef struct
{
    uint16_t x; // 0-11. bit: mező, 12-13.: szín, 14.: új vonal kezdete
    uint16_t z;
} InkPoint;

typedef struct
{
    uint16_t count, spare;
    InkPoint list[INK_POINTS];
} Ink;
_Static_assert(sizeof(Ink) == 768, "Az Ink mérete a mentés része");

extern Ink ink_mine;

void ink_clean(Ink *ink);
void ink_begin(int color, int x, int z);
bool ink_to(int x, int z, int step); // Folytatja, ha legalább step mezővel arrébb ért
void ink_undo(void);                 // Az utolsó vonalat törli
// Az i. szakasz két vége és színe. Az első pontnál a két vége ugyanaz.
void ink_line(int i, int from[2], int to[2], int *color);

#endif
