// Az időjárás: tájanként más, és időnként változik. A látvány minden gépen a sajátja,
// de hogy rossz idő van-e, azt a gazda dönti el (air.h).

#ifndef WEATHER_H
#define WEATHER_H

#include <nds.h>

void weather_update(int mood, bool inside); // MOOD_
void weather_draw(void);                    // A kamera beállítása után, a világ fölé
bool weather_foul(void);                    // Rossz idő jár-e
void weather_follow(bool foul);             // A vendég a gazda idejét követi
rgb weather_tint(rgb color);                // Borult ég: a látóhatár és az ég színe

#endif
