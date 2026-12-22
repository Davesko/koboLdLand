#ifndef NET_PARTY_H
#define NET_PARTY_H

#include "net.h"
#include "boss.h"
#include "journal.h"
#include "loot.h"
#include "skills.h"

#define WAVE_COUNT 3          // A játékosok körül élő hullám
#define BOSS       WAVE_COUNT // A Bányarém helye a mobs tömbben
#define MOB_COUNT  (WAVE_COUNT + 1)
enum { BASIC, X_SKILL, Y_SKILL, L_SKILL, R_SKILL, EVADE, DRINK, CLAIM };

typedef struct {
    uint32_t id;
    int16_t x, y;
    char name[8];
    uint16_t attack, zone;
    uint8_t class_id, pet;
    uint16_t sequence;
    uint8_t weapon, look, action, pose;
    int16_t yaw, height;
    int16_t gear[STAT_COUNT];
    uint8_t quality, revision;
    Item hand;
    uint8_t ring, amulet;
} PlayerPacket;

typedef struct {
    Progress progress;
    Item last_drop;
    uint16_t drops, kills;
    uint16_t hp, mana, max_hp, max_mana;
    uint8_t cooldown[4], evade, flash;
    uint8_t rarity, charge, echo, spare;
    uint16_t mark_x, mark_y;
    uint8_t pulse, potions;
    uint16_t potion_wait;
    Journal journal;
} NetReward;

typedef struct {
    uint16_t hp, max_hp;
    uint16_t x, y;
    uint8_t kind, warning, level;
} ArenaMob;

typedef struct {
    PlayerPacket players[NET_MAX_PLAYERS];
    NetReward rewards[NET_MAX_PLAYERS];
    uint16_t zone, hp, respawn, sequence;
    ArenaMob mobs[MOB_COUNT];
    BossView boss;
    uint8_t wave;
} HostPacket;

_Static_assert(sizeof(PlayerPacket) == 76, "PlayerPacket");
_Static_assert(sizeof(HostPacket) == 500, "HostPacket");

typedef struct NetParty {
    HostPacket view;
    int area, spawn_x, spawn_z;
    Fighter enemy[MOB_COUNT], heroes[NET_MAX_PLAYERS];
    SkillBar bars[NET_MAX_PLAYERS];
    uint16_t swing[MOB_COUNT], dodge[NET_MAX_PLAYERS], down[NET_MAX_PLAYERS];
    uint8_t target[MOB_COUNT], combo[MOB_COUNT];
    Item weapons[NET_MAX_PLAYERS];
    Rng rng;
    uint16_t cooldown[NET_MAX_PLAYERS];
    BossBrain brain;
} NetParty;

bool party_newer(uint16_t next, uint16_t old);
void party_init(NetParty *party, uint32_t seed);
void party_tick(NetParty *party, const PlayerPacket inputs[NET_MAX_PLAYERS]);
int party_smooth(int current, int target);
int arena_weapon(int class_id, int index);
const SkillDef *arena_skill(int class_id, int slot);
void net_character(int class_id, int weapon, int look);
void net_gear(const Item *items, bool swapped);
void net_pose(int16_t yaw, int16_t height, uint8_t pose);
void net_controls(int action, bool toggle_pet, bool change_zone);
const HostPacket *net_party(void);

#endif
