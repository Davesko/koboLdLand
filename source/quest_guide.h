// Vezetés a küldetésekhez: a felső képernyő sora (mit, hol, milyen messze), a célnál álló
// fényoszlop, a helyszín tárgya a jelével és a fénykörével, és a keresett szörnyek jele.

#ifndef QUEST_GUIDE_H
#define QUEST_GUIDE_H

#include <stdbool.h>

#include "hero.h"
#include "journal.h"
#include "town.h"

void quest_guide_reset(void);
void quest_guide_update(const Hero *hero, bool quiet); // A target_update után. quiet: most az ellenfél táblája kell oda
void quest_guide_draw(const Hero *hero, int frame);    // A tárgyak, jelek és a fényoszlop
// Az A itt a küldetésé: a tárgya kézre esik, és közelebb van, mint a lakó.
bool quest_guide_first(const Hero *hero);
// A lakó, akivel az A innen beszél, vagy NULL.
const Npc *quest_guide_talk(const Hero *hero);
void quest_guide_push(int32_t *x, int32_t *z);         // A tárgyak tömörek

// A naplóban slot helyen álló küldetés teendője egy sorban, és alá az út. A way lehet üres.
void quest_guide_text(const Hero *hero, int slot, char *line, int size, char *way, int way_size);

#endif
