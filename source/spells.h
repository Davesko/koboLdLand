// A támadások látványa: lövedékek, becsapódások, felugró számok, rázkódás.
// Csak rajzol és hangot ad, a sebzésről a gazda dönt. Mindent a HostPacket
// változásaiból vesz észre, így a társak varázslatai is látszanak.

#ifndef SPELLS_H
#define SPELLS_H

#include "camera.h"
#include "hero.h"
#include "net_party.h"

void spells_init(void);
void spells_update(const HostPacket *view, const Hero heroes[], int local);
void spells_draw(const Hero *me, int frame);
int spells_flash(int mob);   // Hátralévő képkockák a felvillanásból
int32_t spells_shake(void);  // Ennyivel mozdul el most a kamera
// Célzás a nagy varázslattal: hatótáv a hős körül. 0: nincs célzás.
void spells_aim(int range);

#endif
