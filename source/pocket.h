// A limlom külön zsebe: nem foglal táskahelyet, a boltos egyben veszi meg.

#ifndef POCKET_H
#define POCKET_H

#include "drop_table.h"

extern uint8_t pocket_mine[JUNK_END]; // Limlomonként a darabszám

int pocket_add(int id, int n); // Ennyi fért el
int pocket_count(void);
int pocket_value(void); // Garas
void pocket_empty(void);
int item_value(const Item *item); // Ennyit ad érte a boltos

#endif
