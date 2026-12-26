// A készített holmik bolondságai a képernyőn: a füstölgő tárgy pöfékel, a beszélő
// beleszól. A társakén is látszik, de csak a sajátom beszél hozzám.

#ifndef KNACK_SHOW_H
#define KNACK_SHOW_H

#include "hero.h"

typedef enum { SAY_IDLE, SAY_KILL, SAY_HURT, SAY_CHEST } SayWhen;

void knack_show(const Hero *hero, bool mine, int turn); // Képkockánként, minden látható koboldra
void knack_say(SayWhen when); // Történt valami: néha megszólal tőle a tárgyam

#endif
