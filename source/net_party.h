#ifndef NET_PARTY_H
#define NET_PARTY_H

#include "net.h"
#include "boss.h"
#include "hall.h"
#include "journal.h"
#include "loot.h"
#include "skills.h"

#define WAVE_COUNT 3          // A játékosok körül élő hullám
#define BOSS       WAVE_COUNT // A Bányarém helye a mobs tömbben
#define MOB_COUNT  (WAVE_COUNT + 1)
// Az utolsó kettő szálanként egy: CLAIM + LINE_, illetve ACCEPT + LINE_.
enum { BASIC, X_SKILL, Y_SKILL, L_SKILL, R_SKILL, EVADE, DRINK, BUY_DRINK, UPGRADE,
       CLAIM, ACCEPT = CLAIM + LINES, ACTION_END = ACCEPT + LINES };

#define DRINK_PRICE  25
#define DRINK_MAX    9
#define UPGRADE_PRICE(rarity) (150 << (rarity)) // A következő ritkaságig
#define BOND_LEVELS  5
#define MATE_RANGE   (14 * 16) // Ennyin belül számít a társ közelinek
#define LIFT_FRAMES  120       // Ennyi idő felsegíteni valakit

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
    uint8_t rarity, charge, echo;
    uint8_t lift; // Ennyire segítették már fel, LIFT_FRAMES-ig
    uint16_t mark_x, mark_y;
    uint8_t pulse, potions;
    uint16_t potion_wait, garas;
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
    HallView hall;
    uint16_t bond; // Közösen megölt szörnyek: ebből nő a csapatkötelék
} HostPacket;

_Static_assert(sizeof(PlayerPacket) == 76, "PlayerPacket");
_Static_assert(sizeof(HostPacket) == 552, "HostPacket");

// A gazda csomagjában a felszerelés értékei nem kellenek, így két darabba fér.
#define HOST_WIRE_SIZE ((int)(sizeof(HostPacket) - NET_MAX_PLAYERS * STAT_COUNT * sizeof(int16_t)))

typedef struct NetParty {
    HostPacket view;
    int area, spawn_x, spawn_z;
    Fighter enemy[MOB_COUNT], heroes[NET_MAX_PLAYERS];
    SkillBar bars[NET_MAX_PLAYERS];
    uint16_t swing[MOB_COUNT], dodge[NET_MAX_PLAYERS], down[NET_MAX_PLAYERS];
    uint8_t target[MOB_COUNT], combo[MOB_COUNT];
    Item weapons[NET_MAX_PLAYERS];
    Rng rng;
    uint16_t hold;   // A feladat számlálója másodpercen belül
    uint8_t blow;    // Hányadik csapásnál tart a főellenség
    uint8_t calls;   // Hányszor hívott már segítséget
    bool open, wiped;
    Item gifts[NET_MAX_PLAYERS][4]; // Sorban, egyenként jutnak el a játékoshoz
    uint8_t gift_wait[NET_MAX_PLAYERS];
    uint16_t cooldown[NET_MAX_PLAYERS];
    BossBrain brain;
} NetParty;

void party_pack(const HostPacket *state, uint8_t out[]);
void party_unpack(const uint8_t in[], HostPacket *state);
int bond_level(int bond);
bool boss_kind(int kind); // Egy csarnok ura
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
