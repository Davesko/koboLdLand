// A vándorló kalandorok bejárata: a játékos oldalán a többi modul csak ezen át éri el őket.
// A kódjuk (rovers.twl.c, rovers_ui.twl.c) a DSi többletmemóriájába kerül, mert a DS mód
// memóriájába nem fér be. DS módban ott semmi sincs, ezért ott nem járnak kalandorok.
// A gazda szabályait (rovers.h) csak akkor szabad hívni, ha rovers_live igaz.

#ifndef ROVERS_DOOR_H
#define ROVERS_DOOR_H

#include "hero.h"
#include "net_party.h"

void rovers_door_reset(void);
void rovers_door_update(const HostPacket *view, const Hero *hero, int local); // Képkockánként
void rovers_door_draw(const Hero *hero, int frame);
bool rovers_door_offer(const Hero *hero);       // Megszólítható valaki
const char *rovers_door_hint(const Hero *hero); // "A: ...", vagy NULL
void rovers_door_talk(const Hero *hero);
bool rovers_door_spot(int slot, int32_t *x, int32_t *z, bool *down);
bool rovers_door_row(char *out, int size); // Hamis: ezen a gépen nincsenek
void rovers_door_book(void);
int rovers_door_pace(void); // A gazda gyakorisága, ROVERS_

#endif
