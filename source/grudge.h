// Bosszú: a vadon szörnye, aki leterít valakit, megjegyzi. Nevet kap, erősebb lesz, és ott
// vár a táborában, a térképen is látszik. Aki legyőzi, értékes zsákmányt kap. Ha újra ő
// nyer, még tovább erősödik. A gazda számolja, játékosonként egy él egyszerre.

#ifndef GRUDGE_H
#define GRUDGE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    uint16_t camp;  // Tábor + 1, 0: senki
    uint8_t member; // Hányadik lakója
    uint8_t wins;   // Ennyiszer győzött
} Grudge;

#define GRUDGE_ELITE 8 // Ettől a szinttől lesz elit belőle
#define GRUDGE_MAX   3 // Legfeljebb ennyi szinttel nő

struct NetParty;
struct HostPacket;

void grudge_fell(struct NetParty *p, int player, int mob); // A mob leterítette a játékost
int grudge_level(const struct NetParty *p, int camp, int member); // Ennyivel erősebben ébred
void grudge_wake(struct NetParty *p, int mob);
void grudge_killed(struct NetParty *p, int mob); // Még a tábora törlése előtt
const Grudge *grudge_on(const struct HostPacket *v, int mob); // Minden gépen: ő-e az, vagy NULL
const char *grudge_name(const Grudge *g);

#endif
