// A kaszinó ablakai az alsó képernyőn: pénztár, rulettasztal, saját lapok, tét a
// gépnél. A felső képernyő jelenete: casino_draw.c. A szabályok: casino.h.

#ifndef CASINO_UI_H
#define CASINO_UI_H

#include "hero.h"
#include "input.h"
#include "net_party.h"
#include "slots.h"

extern uint16_t casino_day; // Melyik napon kaptam ingyenzsetont

void casino_update(const HostPacket *view, int local); // Képkockánként
bool casino_offer(const Hero *hero); // Asztal, gép vagy pénztár mellett állok
void casino_open(const Hero *hero);
bool casino_shown(void);
bool casino_close(void);
const char *casino_hint(const Hero *hero); // Vagy NULL
void casino_key(const Input *input);
void casino_touch(int x, int y);
void casino_draw(void);

// A felső képernyőnek: mit mutasson.
enum { STAGE_NONE, STAGE_WHEEL, STAGE_BLACKJACK, STAGE_POKER, STAGE_SLOT };
int casino_stage(void);
int casino_age(void); // Mióta tart az asztal mostani szakasza, képkockában
const SlotGame *casino_slot(int *t, int *frames, int *owner); // A nézett gép állása: a lépés ideje és hossza
uint32_t casino_slot_win(void); // Eddig ennyi zsetont hozott nekem ez a kör

#endif
