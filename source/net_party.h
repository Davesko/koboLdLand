#ifndef NET_PARTY_H
#define NET_PARTY_H

#include "net.h"
#include "loot.h"
#include "combat.h"

typedef struct {
    uint32_t id;
    int16_t x, y;
    char name[8];
    uint16_t attack, zone;
    uint8_t class_id, pet;
    uint16_t sequence;
} PlayerPacket;

typedef struct {
    Progress progress;
    Item last_drop;
    uint16_t drops, kills;
} NetReward;

typedef struct {
    PlayerPacket players[NET_MAX_PLAYERS];
    NetReward rewards[NET_MAX_PLAYERS];
    uint16_t zone, hp, respawn, sequence;
} HostPacket;

_Static_assert(sizeof(PlayerPacket) == 24, "PlayerPacket");
_Static_assert(sizeof(HostPacket) == 176, "HostPacket");

typedef struct {
    HostPacket view;
    Fighter enemy;
    Rng rng;
    uint16_t cooldown[NET_MAX_PLAYERS];
} NetParty;

bool party_newer(uint16_t next, uint16_t old);
void party_init(NetParty *party, uint32_t seed);
void party_tick(NetParty *party, const PlayerPacket inputs[NET_MAX_PLAYERS]);
int party_smooth(int current, int target);
void net_controls(bool attack, bool toggle_pet, bool change_zone);
const HostPacket *net_party(void);

#endif
