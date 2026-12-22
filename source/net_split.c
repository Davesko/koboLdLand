#include "net_split.h"

#include <string.h>

int net_split_count(int size)
{
    return (size + NET_PART_BYTES - 1) / NET_PART_BYTES;
}

static int part_size(int size, int part)
{
    int left = size - part * NET_PART_BYTES;
    return left < NET_PART_BYTES ? left : NET_PART_BYTES;
}

void net_split(const void *state, int size, uint16_t sequence, int part, NetPart *out)
{
    out->sequence = sequence;
    out->part = part;
    out->count = net_split_count(size);
    memcpy(out->data, (const uint8_t *)state + part * NET_PART_BYTES, part_size(size, part));
}

bool net_join_part(NetJoin *join, const NetPart *part, int size)
{
    int count = net_split_count(size);
    if (size > NET_STATE_MAX || part->count != count || part->part >= count)
        return false;
    // Új állás kezdődött: a régi hiányos darabjai már nem kellenek.
    if (part->sequence != join->sequence)
    {
        join->sequence = part->sequence;
        join->mask = 0;
    }
    if (join->mask & 1 << part->part)
        return false; // A rádió néha megismétli a csomagot
    memcpy(join->data + part->part * NET_PART_BYTES, part->data, part_size(size, part->part));
    join->mask |= 1 << part->part;
    return join->mask == (1 << count) - 1;
}
