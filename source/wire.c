#include "wire.h"

#include <stddef.h>
#include <string.h>

#define PLAYERS offsetof(HostPacket, players)
#define REWARDS offsetof(HostPacket, rewards)
#define REST    offsetof(HostPacket, zone)

static const uint16_t starts[WIRE_PARTS + 1] = { PLAYERS, REWARDS, REST, sizeof(HostPacket) };

_Static_assert(PLAYERS == 0 && REWARDS - PLAYERS <= sizeof(((WirePacket *)0)->data), "1. rész");
_Static_assert(REST - REWARDS <= sizeof(((WirePacket *)0)->data), "2. rész");
_Static_assert(sizeof(HostPacket) - REST <= sizeof(((WirePacket *)0)->data), "3. rész");

void wire_pack(const HostPacket *view, int part, WirePacket *out)
{
    memset(out, 0, sizeof(*out));
    out->sequence = view->sequence;
    out->part = part;
    memcpy(out->data, (const uint8_t *)view + starts[part], starts[part + 1] - starts[part]);
}

bool wire_unpack(const WirePacket *in, HostPacket *view)
{
    if (in->part >= WIRE_PARTS)
        return false;
    memcpy((uint8_t *)view + starts[in->part], in->data,
           starts[in->part + 1] - starts[in->part]);
    view->sequence = in->sequence;
    return true;
}
