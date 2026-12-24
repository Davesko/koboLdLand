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
    uint8_t kin;         // Csak ez a nép hallja: BREED_ + 1, 0: mindenki
    const char *speaker; // NULL: leírás
    const char *text;
} DialogLine;

#define QUEST_BEFORE 0xffff // A DONE() nem tudja, melyik küldetésé: a megelőző QUEST-é

extern const DialogLine dialog_lines[]; // DSi módon kívül tilos olvasni, lásd dialog_text.twl.c
extern const int dialog_line_count;

void dialog_listen(int breed);         // Ki hallgatja, BREED_. Amíg nem tudni (-1), minden sor látszik
int dialog_find(int quest, bool done); // Az első sora, vagy -1
int dialog_next(int line);             // A következő sor, vagy -1, ha vége

#endif
