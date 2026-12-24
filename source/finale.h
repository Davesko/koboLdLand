// A történet vége: A Záróra után újra ég a Lángoszlop, és a felső képernyőn
// lefut a záró felirat. Aki már végigjátszotta, annál betöltéskor is ég.

#ifndef FINALE_H
#define FINALE_H

#include <stdbool.h>
#include <stdint.h>

#include "journal.h"
#include "net_party.h"

// A csapatból valaki végigvitte a főszálat.
static inline bool finale_done(void) { return party_story(net_party()) >= STAGES; }
void finale_reset(void);
// Képkockánként. A stage a saját főszál állása, a hely a tűzijátéké.
void finale_update(int stage, int32_t x, int32_t y, int32_t z);

#endif
