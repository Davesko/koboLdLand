// A kocsmai játékok ablaka az alsó képernyőn. A szabályok: tavern.h.

#ifndef TAVERN_UI_H
#define TAVERN_UI_H

#include "hero.h"
#include "input.h"
#include "net_party.h"

void tavern_update(const Hero *hero, const HostPacket *view, int local); // Képkockánként
bool tavern_offer(const Hero *hero); // Játékasztal mellett állok
void tavern_open(void);              // Beül, vagy új játékot kínál
bool tavern_shown(void);
bool tavern_close(void);
const char *tavern_hint(const Hero *hero); // Vagy NULL
void tavern_key(const Input *input);
void tavern_touch(int x, int y);
void tavern_draw(void);

#endif
