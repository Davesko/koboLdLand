// A gazda játékállása nagyobb, mint egy rádiócsomag, ezért darabokban megy.
// Csak számol, a rádióhoz nem nyúl: a tesztek a saját gépen is futtatják.

#ifndef NET_SPLIT_H
#define NET_SPLIT_H

#include <stdbool.h>
#include <stdint.h>

// A DSWifi (v2.0.2) CMD-puffere 320 bájt, ebből 44 a fejléc. Nagyobb csomagnál
// a Wifi_MultiplayerHostMode() hibát ad, és a gazda el sem indul.
#define NET_CMD_MAX    276
#define NET_PART_BYTES 264
#define NET_STATE_MAX  (3 * NET_PART_BYTES)

typedef struct
{
    uint16_t sequence; // Melyik állás darabja
    uint8_t part, count;
    uint8_t data[NET_PART_BYTES];
} NetPart;

_Static_assert(sizeof(NetPart) <= NET_CMD_MAX, "Nem fér egy rádiócsomagba");

typedef struct
{
    uint16_t sequence;
    uint8_t mask; // A már megjött darabok
    uint8_t data[NET_STATE_MAX];
} NetJoin;

int net_split_count(int size);
void net_split(const void *state, int size, uint16_t sequence, int part, NetPart *out);
// Igaz, ha ezzel a darabbal teljes lett az állás: ekkor a join->data olvasható.
bool net_join_part(NetJoin *join, const NetPart *part, int size);

#endif
