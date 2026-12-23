// A jelenetek ablaka az alsó képernyőn. A town modul nyitja és zárja: utána
// jön a lakó feladata vagy boltja. Csak a helyi játékosé, nem megy át a hálózaton.

#ifndef TALK_H
#define TALK_H

#include "dialog.h"

// Hamis, ha a lakónak most nincs új jelenete.
bool talk_start(const char *who, int stage, bool again);
bool talk_active(void);
const DialogLine *talk_line(void); // Amit épp mondanak, vagy NULL
bool talk_next(void); // Hamis, ha vége
void talk_end(void);
void talk_draw(const char *title);

#endif
