// A lakók jelenetei (content/dialogs.def). Csak adat és léptetés, nem rajzol.

#ifndef DIALOG_H
#define DIALOG_H

#include <stdbool.h>
#include <stdint.h>

#define STAGE_END 255      // Akárhány szakaszos a szál, a végéig
#define DIALOG_TEXT_MAX 90 // Karakter, nem bájt

// scene: ha nem 0, itt kezdődik egy jelenet. Különben egy sor szöveg.
typedef struct
{
    int scene;
    const char *who; // A lakó neve
    int first, last;
    const char *speaker; // NULL: leírás
    const char *text;
} DialogLine;

extern const DialogLine dialog_lines[];
extern const int dialog_line_count;

bool dialog_present(const char *who, int stage); // Van jelenete ebben a szakaszban
// A lakó következő, még nem hallott jelenetének első sora, vagy -1. Ha again
// igaz, és mindet hallottuk, elölről kezdi. A kiválasztott hallottnak számít.
int dialog_start(const char *who, int stage, bool again);
uint64_t dialog_memory(void);          // Mit hallottunk már, a mentésbe
void dialog_remember(uint64_t heard);
int dialog_next(int line); // A következő sor, vagy -1, ha vége

#endif
