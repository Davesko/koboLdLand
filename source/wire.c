#include "wire.h"

#include <stddef.h>
#include <string.h>

// Játékosonként a küldetések nélkül: azok a harmadik részben férnek el.
#define REWARD offsetof(NetReward, journal)
#define REST   offsetof(HostPacket, zone)
#define TAIL   offsetof(HostPacket, craft)
#define ROOM   sizeof(((WirePacket *)0)->data)

_Static_assert(sizeof(((HostPacket *)0)->players) <= ROOM, "1. rész");
_Static_assert(REWARD * NET_MAX_PLAYERS <= ROOM, "2. rész");
_Static_assert(sizeof(Journal) * NET_MAX_PLAYERS + TAIL - REST <= ROOM, "3. rész");
_Static_assert(sizeof(HostPacket) - TAIL <= ROOM, "4. rész");

static void copy(uint8_t **wire, void *state, int size, bool pack)
{
    memcpy(pack ? *wire : state, pack ? state : *wire, size);
    *wire += size;
}

static void move(HostPacket *view, int part, uint8_t *wire, bool pack)
{
    if (part == 0)
        copy(&wire, view->players, sizeof(view->players), pack);
    for (int i = 0; (part == 1 || part == 2) && i < NET_MAX_PLAYERS; i++)
        if (part == 1)
            copy(&wire, &view->rewards[i], REWARD, pack);
        else
            copy(&wire, &view->rewards[i].journal, sizeof(Journal), pack);
    if (part == 2)
        copy(&wire, &view->zone, TAIL - REST, pack);
    if (part == 3)
        copy(&wire, &view->craft, sizeof(HostPacket) - TAIL, pack);
}

uint8_t wire_tag(uint32_t id)
{
    return id ? id % 255 + 1 : 0;
}

int wire_turn(int turn)
{
    turn %= 10;
    return turn == 9 ? 3 : turn % 3;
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
