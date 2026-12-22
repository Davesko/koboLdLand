// Beszélgetés a lakókkal az alsó képernyőn. Csak a helyi játékost érinti, a
// társak semmit sem látnak belőle, ezért nem megy át a hálózaton.

#ifndef TALK_H
#define TALK_H

#include "dialog.h"
#include "hero.h"

int talk_stage(void); // A fő küldetésszál leadott szakaszai
const Resident *talk_near(const Hero *hero); // Akit meg lehet szólítani, vagy NULL
bool talk_calm(const Hero *hero); // Nincs a közelben ellenség: az A beszélget, nem üt
void talk_open(const Resident *who);
bool talk_active(void);
bool talk_close(void); // Hamis, ha nem volt beszélgetés
void talk_update(const Input *input);
void talk_draw(void);

#endif
