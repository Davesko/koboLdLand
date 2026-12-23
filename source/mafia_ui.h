// A maffiák a játékos gépén: megszólítás, üzlet, sértés, béke, a viszony alakulása.

#ifndef MAFIA_UI_H
#define MAFIA_UI_H

#include "hero.h"
#include "net_party.h"

void mafia_ui_update(const HostPacket *view, int local); // Képkockánként
bool mafia_ui_offer(const Hero *hero, const HostPacket *view); // Itt lehet szólni hozzájuk
const char *mafia_ui_hint(const Hero *hero, const HostPacket *view); // Vagy NULL
void mafia_ui_open(int family, bool boss); // boss: a főnöknél békélni is lehet
void mafia_ui_talk(const HostPacket *view); // Az élő bandával
void mafia_ui_job_done(void);
bool mafia_ui_spot(int gang, int *family, int *x, int *z); // Hol jár, ahogy a térkép tudja

#endif
