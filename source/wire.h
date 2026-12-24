// A gazda csomagja nyolc részben. A dswifi egy gazdacsomagban legfeljebb 276
// bájtot enged (MAC_CMDBUF_SIZE a dswifi forrásában), a teljes állapot ennél
// nagyobb. Képkockánként egy rész megy el: a játékosok és az ellenfelek
// másodpercenként 14-18-szor frissülnek, a harc 14-szer, az élő világ (live.h) 7-szer,
// a ritkán változó kettő (jutalmak és napló, mesterségek) és a kaszinó kettő 3-szor.
// Ha mindenki kaszinóban van, az asztalok mennek sűrűn, a harc ritkán. A részek külön is érvényesek: egy elveszett csomag nem
// akasztja meg a többit.

#ifndef WIRE_H
#define WIRE_H

#include "net_party.h"

#define WIRE_PARTS 8
#define WIRE_ROUND 19 // Ennyi képkocka alatt megy körbe minden rész. Prím, hogy a
                      // szabályosan vesző csomagok ne mindig ugyanazt a részt vigyék
#define WIRE_LIMIT 276
#define WIRE_ALL   ((1 << WIRE_PARTS) - 1)

typedef struct
{
    uint16_t sequence;
    uint8_t part;
    uint8_t who[NET_MAX_PLAYERS]; // Kiké a helyek adatai, lásd wire_tag()
    uint8_t data[267];
    uint16_t sum; // wire_sum() az előtte lévőkből
} WirePacket;

// Egy csatlakozó válasza.
typedef struct
{
    PlayerPacket player;
    uint16_t sum;
} WireReply;

// Ha a gép lemarad, a kiolvasás alatt felülíródhat a csomag. A félbevágott olyan legyen,
// mintha meg sem jött volna: a benne lévő sorszámokkal különben kicímeznénk a táblákból.
uint16_t wire_sum(const void *data, int size); // Páros méret, szóhatáron

_Static_assert(sizeof(WirePacket) <= WIRE_LIMIT, "Nem fér el a wifi csomagjában");

int wire_turn(int turn, bool casino); // Az ennyiedik képkockában melyik rész megy
bool wire_casino(const HostPacket *view); // Mindenki kaszinóban van
void wire_pack(const HostPacket *view, int part, WirePacket *out);
uint8_t wire_tag(uint32_t id); // 0: üres hely
bool wire_unpack(const WirePacket *in, HostPacket *view); // Hamis, ha hibás

#endif
