// Lakók és jeleneteik (content/dialogs.def). Csak adat és léptetés, nem rajzol.

#ifndef DIALOG_H
#define DIALOG_H

#include <stdint.h>

#define STAGE_END 255 // Akárhány szakaszos a szál, a végéig
#define DIALOG_TEXT_MAX 90 // Karakter, nem bájt

typedef enum { BODY_KOBOLD, BODY_GOAT, BODY_VOICE, BODY_EXTRA } BodyId;

typedef struct
{
    int id;
    const char *name;
    int x, z; // Mező
    BodyId body;
    uint8_t breed, hair, skin, coat;
    int clothes; // Tárgyazonosító
} Resident;

// scene: ha nem 0, itt kezdődik egy jelenet. Különben egy sor szöveg.
typedef struct
{
    int scene, resident, first, last;
    const char *speaker; // NULL: leírás
    const char *text;
} DialogLine;

extern const Resident residents[];
extern const int resident_count;
extern const DialogLine dialog_lines[];
extern const int dialog_line_count;

// A mostani szakaszban van mondanivalója. Aki nem beszélhet, az ilyenkor nincs is ott.
int dialog_present(const Resident *who, int stage);
// A közelben megszólítható lakó, a legközelebbi. NULL, ha nincs. x, z: fixpontos.
const Resident *dialog_near(int32_t x, int32_t z, int stage);
// A lakó turn. jelenetének első sora (körbejár), vagy -1.
int dialog_start(const Resident *who, int stage, int turn);
int dialog_next(int line); // A következő sor, vagy -1, ha vége

#endif
