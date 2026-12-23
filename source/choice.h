// Választó az alsó képernyőn: cím, sorok, egy magyarázó sor. A csarnokfokozat, a
// szelídítés, a kocsma és az odú is ezt nyitja, a döntést a pick kapja meg.
// Nyilak és A, vagy érintés: első bökés kijelöl, a gomb dönt. B: bezár.

#ifndef CHOICE_H
#define CHOICE_H

#include "hero.h"
#include "input.h"

#define CHOICE_ROWS 24
typedef void (*ChoicePick)(Hero *hero, int id); // A sor azonosítója

void choice_open(const char *title, ChoicePick pick);  // Üres listával, a kijelölés az első választhatón. A cím maradjon meg
void choice_again(const char *title, ChoicePick pick); // Ugyanaz, de a kijelölés marad
// hint: a kijelölt sor magyarázata. Ha nem enabled, látszik, de nem választható.
void choice_row(int id, const char *text, const char *side, const char *hint, bool enabled);
bool choice_shown(void);
bool choice_close(void); // Igaz, ha nyitva volt
int choice_current(void); // A kijelölt sor azonosítója, vagy -1
void choice_key(Hero *hero, const Input *input);
void choice_touch(Hero *hero, int x, int y);
void choice_draw(void);

#endif
