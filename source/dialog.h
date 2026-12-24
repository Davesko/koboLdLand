// A küldetések párbeszédei (content/quests): egy a felvételhez, egy a leadáshoz.
// Csak adat és léptetés, nem rajzol.

#ifndef DIALOG_H
#define DIALOG_H

#include <stdbool.h>
#include <stdint.h>

#define DIALOG_TEXT_MAX 90 // Karakter, nem bájt

// quest: ha nem 0, itt kezdődik egy jelenet. Különben egy sor szöveg.
typedef struct
{
    uint16_t quest;
    bool done;           // A leadásé
    const char *speaker; // NULL: leírás
    const char *text;
} DialogLine;

extern const DialogLine dialog_lines[];
extern const int dialog_line_count;

int dialog_find(int quest, bool done); // Az első sora, vagy -1
int dialog_next(int line);             // A következő sor, vagy -1, ha vége

#endif
