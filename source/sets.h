// A főellenségek négy készlete. Két darab jellemzőt ad, négy darab a gurulásnak
// ad új hatást. A darabjai: content/items.def, 56-71.

#ifndef SETS_H
#define SETS_H

#include "loot.h"

enum { SET_NONE, SET_PLATE, SET_MAIL, SET_LEATHER, SET_CLOTH, SET_COUNT };

int set_of(int base_id);                   // SET_, vagy 0
int set_worn(const Item *worn, int set);   // Hány darabja van rajta. worn: SLOT_COUNT hely
int set_full(const Item *worn);            // A teljes készlet, vagy 0
void sets_add(const Item *worn, Stats *stats); // A kétdarabos hatások
const char *set_name(int set);
const char *set_text(int set, bool full);  // A két vagy a négy darab hatása
uint16_t set_color(int set);               // RGB15

struct NetParty;
void set_rolled(struct NetParty *party, int player, int set); // A gazdánál, gurulás elején

#endif
