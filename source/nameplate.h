// Névtáblák a felső képernyőn: név, alatta a foglalkozás. Közel állandó méretűek, képpontra
// igazítva, hogy a kis felbontáson is olvashatók legyenek. Messzebb a szereplővel együtt
// kicsinyednek, így a ködig ott vannak, és nem bukkannak fel hirtelen. A fal takarja őket.
// A rajzolás elején gyűlnek, a kép legvégén kerülnek ki egyszerre.

#ifndef NAMEPLATE_H
#define NAMEPLATE_H

#include "gfx.h"

#define PLATES 28 // Ennyi látszik egyszerre. Darabja 2 KB a textúrák tárából

#define PLATE_MARK 1000 // + MARK_: a foglalkozás elé kerülő kis jel
// Az x, y, z a fej teteje. A job lehet NULL. icon: ICON_, PLATE_MARK + MARK_ vagy 0. close: épp őt lehet megszólítani.
void nameplate_add(const char *name, const char *job, int32_t x, int32_t y, int32_t z,
                   rgb name_tint, rgb job_tint, int icon, bool close);
void nameplate_draw(int frame, bool show); // show nélkül csak eldobja, ami összegyűlt
void nameplate_init(void);   // A játék indulásakor: a textúrák helye
void nameplate_upload(void); // Megszakításból, a gfx_paint_upload mellett

#endif
