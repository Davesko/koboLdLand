// A gazda csomagja hat részben. A dswifi egy gazdacsomagban legfeljebb 276
// bájtot enged (MAC_CMDBUF_SIZE a dswifi forrásában), a teljes állapot ennél
// nagyobb. Képkockánként egy rész megy el: a játékosok és az ellenfelek
// másodpercenként 14-18-szor frissülnek, a harc 14-szer, az élő világ (live.h) 7-szer,
// a ritkán változó kettő (jutalmak és napló, mesterségek) 4-szer. A részek külön is érvényesek: egy elveszett csomag nem
// akasztja meg a többit.

#ifndef WIRE_H
#define WIRE_H

#include "net_party.h"

#define WIRE_PARTS 6
#define WIRE_ROUND 17 // Ennyi képkocka alatt megy körbe minden rész. Prím, hogy a
                      // szabályosan vesző csomagok ne mindig ugyanazt a részt vigyék
#define WIRE_LIMIT 276
#define WIRE_ALL   ((1 << WIRE_PARTS) - 1)

typedef struct
{
    uint16_t sequence;
    uint8_t part;
    uint8_t who[NET_MAX_PLAYERS]; // Kiké a helyek adatai, lásd wire_tag()
    uint8_t data[268];
} WirePacket;

_Static_assert(sizeof(WirePacket) <= WIRE_LIMIT, "Nem fér el a wifi csomagjában");

int wire_turn(int turn); // Az ennyiedik képkockában melyik rész megy
void wire_pack(const HostPacket *view, int part, WirePacket *out);
uint8_t wire_tag(uint32_t id); // 0: üres hely
bool wire_unpack(const WirePacket *in, HostPacket *view); // Hamis, ha hibás

#endif
