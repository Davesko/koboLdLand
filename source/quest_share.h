// Közös küldetés: ha egy közeli társ elvállalt valamit, ami nekem is szabad, a
// szalagon egy érintéssel én is elvállalhatom, nem kell visszamenni a megbízóhoz.

#ifndef QUEST_SHARE_H
#define QUEST_SHARE_H

#include <stdbool.h>

int quest_share_line(void);         // Melyik szálat ajánlja fel, vagy -1
const char *quest_share_hint(void); // A szalag szövege, vagy NULL
int quest_share_accept(void);       // Elvállalja. A szál, vagy -1, ha most nem lehet

#endif
