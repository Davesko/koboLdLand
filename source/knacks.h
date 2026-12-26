// A készített tárgyak fogásai a gazdánál: mit csinál az ütés, a gurulás, az ital.
// Hogy kinek mije van, a PlayerPacket.knacks mondja meg, lásd parts.h.

#ifndef KNACKS_H
#define KNACKS_H

#include <stdbool.h>

struct NetParty;
int knacks_before(struct NetParty *p, int i); // Az alapütés sebzésének %-a. A boons_before előtt hívd
void knacks_after(struct NetParty *p, int i, int j, bool third); // Alapütés talált
void knacks_evade(struct NetParty *p, int i);
void knacks_struck(struct NetParty *p, int i, int j); // A j. szörny megütötte
void knacks_drink(struct NetParty *p, int i);
void knacks_burp(struct NetParty *p, int i);
int knacks_coins(const struct NetParty *p, int i, int garas);
int knacks_haul(struct NetParty *p, int i, int n); // Gyűjtött anyag darabja

#endif
