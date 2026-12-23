// Az időjárás: tájanként más, és időnként változik. Csak látvány, minden gépen magának.

#ifndef WEATHER_H
#define WEATHER_H

#include <nds.h>

void weather_update(int mood, bool inside); // MOOD_
void weather_draw(void);                    // A kamera beállítása után, a világ fölé
rgb weather_tint(rgb color);                // Borult ég: a látóhatár és az ég színe

#endif
