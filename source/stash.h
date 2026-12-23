// Minden, ami a játékosnál van, egy listában: a táska tárgyai, az anyagok, a
// készletek és a limlom. A Táska lap és a boltok eladó oldala is ezt mutatja.

#ifndef STASH_H
#define STASH_H

#include "craft.h"
#include "drop_table.h"
#include "hero.h"

enum { STASH_STUFF = 256 }; // Innen a közös számozás (craft.h), alatta a táska helyei
#define STASH_MAX (BAG_MAX + MAT_END + GOOD_END + JUNK_END)

int stash_list(const Hero *hero, uint16_t entries[STASH_MAX]); // Hány van
int stash_stuff(int kind);                    // Hány darab a közös számozás szerint
int stash_count(const Hero *hero, int entry); // Hány darab van egy helyen
const char *stash_name(const Hero *hero, int entry);
int stash_worth(int kind);                    // Egy darab ára a boltosnál. Mindent megvesz.
int stash_price(const Hero *hero, int entry);
bool stash_precious(const Hero *hero, int entry); // Eladás előtt kérdezzen rá
void stash_remove(Hero *hero, int entry, int count);

#endif
