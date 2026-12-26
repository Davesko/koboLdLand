// A vándorló kalandorok a játékos gépén: kirajzolás, beszélgetés, és amire emlékeznek.
// Maguktól sosem nyitnak ablakot: amíg nem szólítod meg őket, csak élik az életüket.

#ifndef ROVERS_UI_H
#define ROVERS_UI_H

#include "hero.h"
#include "net_party.h"

void rovers_ui_reset(void);
void rovers_ui_update(const HostPacket *view, const Hero *hero, int local); // Képkockánként
void rovers_ui_draw(const Hero *hero, int frame);
bool rovers_ui_offer(const Hero *hero);      // Megszólítható valaki
const char *rovers_ui_hint(const Hero *hero); // "A: ...", vagy NULL
void rovers_ui_talk(const Hero *hero);
bool rovers_ui_spot(int slot, int32_t *x, int32_t *z, bool *down); // Akit a játékos láthat

void rovers_ui_row(char *out, int size); // Egy sorban, kiket ismerek
void rovers_ui_book(void);               // Az ismerőseim listája és a gyakoriság

#endif
