#include "wire.h"

#include <stddef.h>
#include <string.h>

enum { PART_PLAYERS, PART_FIGHT, PART_MOBS, PART_SLOW, PART_CRAFT, PART_LIVE };

#define PUBLIC offsetof(PlayerPacket, attack)
#define FAST   offsetof(NetReward, progress)
#define SLOW   (sizeof(NetReward) - FAST)
#define REST   offsetof(HostPacket, zone)
#define TAIL   offsetof(HostPacket, craft)
#define LIVE   offsetof(HostPacket, live)
#define ROOM   sizeof(((WirePacket *)0)->data)

_Static_assert(PUBLIC * NET_MAX_PLAYERS <= ROOM, "Játékosok");
_Static_assert(FAST * NET_MAX_PLAYERS <= ROOM, "Harc");
_Static_assert(TAIL - REST <= ROOM, "Ellenfelek");
_Static_assert(SLOW * NET_MAX_PLAYERS <= ROOM, "Jutalmak");
_Static_assert(LIVE - TAIL <= ROOM, "Mesterségek, próbák, tetemek");
_Static_assert(sizeof(LiveView) <= ROOM, "Élő világ");

static void copy(uint8_t **wire, void *state, int size, bool pack)
{
    memcpy(pack ? *wire : state, pack ? state : *wire, size);
    *wire += size;
}

static void move(HostPacket *view, int part, uint8_t *wire, bool pack)
{
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
    {
        if (part == PART_PLAYERS)
            copy(&wire, &view->players[i], PUBLIC, pack);
        if (part == PART_FIGHT)
            copy(&wire, &view->rewards[i], FAST, pack);
        if (part == PART_SLOW)
            copy(&wire, (uint8_t *)&view->rewards[i] + FAST, SLOW, pack);
    }
    if (part == PART_MOBS)
        copy(&wire, (uint8_t *)view + REST, TAIL - REST, pack);
    if (part == PART_CRAFT)
        copy(&wire, (uint8_t *)view + TAIL, LIVE - TAIL, pack);
    if (part == PART_LIVE)
        copy(&wire, &view->live, sizeof(view->live), pack);
}

uint8_t wire_tag(uint32_t id)
{
    return id ? id % 255 + 1 : 0;
}

int wire_turn(int turn)
{
    // Két játékos-rész közt legfeljebb három másik jön, és páros meg páratlan
    // helyre is jut: a festés erre épít (net.c).
    static const uint8_t order[WIRE_ROUND] = {
        PART_PLAYERS, PART_FIGHT, PART_MOBS,
        PART_PLAYERS, PART_LIVE, PART_MOBS, PART_FIGHT,
        PART_PLAYERS, PART_SLOW, PART_MOBS,
        PART_PLAYERS, PART_FIGHT, PART_LIVE, PART_MOBS,
        PART_PLAYERS, PART_FIGHT, PART_CRAFT,
    };
    return order[turn % WIRE_ROUND];
}

void wire_pack(const HostPacket *view, int part, WirePacket *out)
{
    memset(out, 0, sizeof(*out));
    out->sequence = view->sequence;
    out->part = part;
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        out->who[i] = wire_tag(view->players[i].id);
    move((HostPacket *)view, part, out->data, true);
}

bool wire_unpack(const WirePacket *in, HostPacket *view)
{
    if (in->part >= WIRE_PARTS)
        return false;
    move(view, in->part, (uint8_t *)in->data, false);
    view->sequence = in->sequence;
    return true;
}
