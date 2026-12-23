// A még alvó táborok lakói messziről. A gazda csak a közeli falkákat mozgatja, a
// többit minden gép maga állítja ki a táborok közös listájából: így már a ködben ott
// vannak, és ébredéskor ugyanott mozdulnak meg. Csak rajz, a szabályokba nem szól bele.

#ifndef HERDS_H
#define HERDS_H

#include "net_party.h"

void herds_update(const HostPacket *view, int32_t x, int32_t z, bool shown); // A creature_update előtt
void herds_draw(int frame);
bool herds_waking(const HostPacket *view, int mob); // Most ébred, még az alvó alakja látszik

#endif
