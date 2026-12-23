// Névtáblák a felső képernyőn: név, alatta a foglalkozás. Állandó méretűek, képpontra
// igazítva, hogy a kis felbontáson is olvashatók legyenek, de a fal takarja őket.
// A rajzolás elején gyűlnek, a kép legvégén kerülnek ki egyszerre.

#ifndef NAMEPLATE_H
#define NAMEPLATE_H

#include "gfx.h"

#define PLATES 8 // Négy lakó, három társ, és egy ráadás

// Az x, y, z a fej teteje. A job lehet NULL. icon: ICON_ vagy 0. close: épp őt lehet megszólítani.
void nameplate_add(const char *name, const char *job, int32_t x, int32_t y, int32_t z,
                   rgb name_tint, rgb job_tint, int icon, bool close);
void nameplate_draw(int frame, bool show); // show nélkül csak eldobja, ami összegyűlt
void nameplate_upload(void); // Közvetlenül a VBlank után, a gfx_paint_upload mellett

#endif
