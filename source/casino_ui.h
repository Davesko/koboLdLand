// A kaszinó ablakai az alsó képernyőn: pénztár, rulettasztal, saját lapok, tét a
// gépnél. A felső képernyő jelenete: casino_draw.c. A szabályok: casino.h.

#ifndef CASINO_UI_H
#define CASINO_UI_H

#include "casino_door.h"
#include "hero.h"
#include "input.h"
#include "net_party.h"
#include "slots.h"

// Csak DSi módban hívható, a casino_door.h dönti el.
void casino_window_update(const HostPacket *view, int local);
bool casino_window_shown(void);
bool casino_window_close(void);
int casino_window_stage(void);
void casino_open(const Hero *hero);
void casino_key(const Input *input);
void casino_touch(int x, int y);
void casino_draw(void);

// A felső képernyőnek
int casino_age(void); // Mióta tart az asztal mostani szakasza, képkockában
const SlotGame *casino_slot(int *t, int *frames, int *owner); // A nézett gép állása: a lépés ideje és hossza
uint32_t casino_slot_win(void); // Eddig ennyi zsetont hozott nekem ez a kör

#endif
