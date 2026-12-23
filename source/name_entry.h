// Név beírása az alsó képernyőn, magyar billentyűzettel. Törléskor ugyanezzel
// kell visszaírni a karakter nevét.

#ifndef NAME_ENTRY_H
#define NAME_ENTRY_H

#include "input.h"
#include "names.h"

typedef enum { NAME_TYPING, NAME_DONE, NAME_BACK } NameResult;

void name_open(void);                          // Új név
void name_open_match(const char wanted[NAME_LEN]); // Törlés: pontosan ezt kell beírni
NameResult name_update(const Input *input);
const char *name_value(void); // NAME_LEN bájt
void name_draw(void);

#endif
