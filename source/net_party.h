#ifndef NET_PARTY_H
#define NET_PARTY_H

#include "net.h"
#include "boss.h"
#include "camps.h"
#include "journal.h"
#include "loot.h"
#include "skills.h"

#define WAVE_COUNT GROUP_SIZE                 // Kazamatában egy hullám, a mobs elején
#define BOSS       (GROUP_COUNT * GROUP_SIZE) // A Bányarém helye a mobs tömbben
#define MOB_COUNT  (BOSS + 1)

// CLAIM + szál: küldetésjutalom. LEARN + hely: pont a képességfára.
// EQUIP + gomb * SKILL_NODES + hely: képesség a gombra.
enum
{
    BASIC, X_SKILL, Y_SKILL, L_SKILL, R_SKILL,
    HEAVY, PERFECT, // Feltöltött ütés, és ha a felvillanáskor engedte el
    EVADE, DRINK, CLAIM,
    RESPEC = 15,
    LEARN = 16,
    EQUIP = LEARN + SKILL_NODES,
    ACTION_END = EQUIP + SKILL_SLOTS * SKILL_NODES,
};

#define HOLD_FRAMES    34 // Ennyi töltés kell a nagy ütéshez
#define PERFECT_FRAMES 14 // Ennyi ideig tart a felvillanás

// NetReward.event: mi történt utoljára. Az events számláló jelzi az újat.
enum { EVENT_NONE, EVENT_COMBO, EVENT_TEAM, EVENT_BREAK, EVENT_DODGE };

// NetReward.cast: képesség azonosítója, vagy alaptámadás.
enum { CAST_LIGHT = 200, CAST_HEAVY, CAST_PERFECT };

// ArenaMob.state bitjei
enum
{
    MOB_ANGRY = 1, MOB_LEAVING = 2, MOB_SLOWED = 4, MOB_POISONED = 8,
    MOB_MARKED = 16, MOB_STUNNED = 32, MOB_OPEN = 64, // Kábítás utáni ráépülés
    MOB_CRIT = 128, // Az utolsó találat kritikus volt
};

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
    int16_t aim_x, aim_y; // A térképen kijelölt hely
    uint8_t lock;         // A befogott ellenfél a mobs tömbben + 1, 0: nincs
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
    uint8_t bar[SKILL_SLOTS];  // Képességek a gombokon
    uint8_t rank[SKILL_NODES]; // A képességfa
    // Az utolsó támadás. A casts változásából rajzolja mindenki a lövedéket.
    uint8_t cast, casts, fly, aim; // fly: képkocka a becsapódásig, aim: mob + 1
    uint16_t cast_x, cast_y;
    uint8_t event, events;
} NetReward;

typedef struct {
    uint16_t hp, max_hp;
    uint16_t x, y;
    uint8_t kind, warning, level;
    uint8_t span, state; // A warning teljes ideje, MOB_ bitek
} ArenaMob;

typedef struct {
    PlayerPacket players[NET_MAX_PLAYERS];
    NetReward rewards[NET_MAX_PLAYERS];
    // Innen a csomag harmadik része, lásd wire.c.
    uint16_t zone, respawn, sequence;
    ArenaMob mobs[MOB_COUNT];
    BossView boss;
    uint8_t wave;
} HostPacket;

_Static_assert(sizeof(PlayerPacket) == 80, "PlayerPacket");
_Static_assert(sizeof(NetReward) == 88, "NetReward");

// Kilőtt, de még be nem csapódott támadás.
typedef struct {
    uint8_t frames;       // 0: szabad
    uint8_t skill, target; // skill 0: alaptámadás, target: mob, 255: hely
    uint8_t splash;
    uint16_t power;
    int16_t x, y;
} Shot;
#define SHOTS 4

typedef struct NetParty {
    HostPacket view;
    int area; // A kazamata, ahol valaki harcol, különben -1
    CampState camps;
    MobBrain minds[MOB_COUNT];
    Shot shots[NET_MAX_PLAYERS][SHOTS];
    SkillBook books[NET_MAX_PLAYERS];
    uint16_t since[NET_MAX_PLAYERS]; // Az utolsó támadás óta
    uint8_t owner[MOB_COUNT][STATUS_COUNT]; // Ki tette rá a hatást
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
int mob_reach(int kind); // Eddig ér el az ütése
bool mob_has(const ArenaMob *mob, StatusId status); // Rá lehet-e épülni
// A gazda szabályaihoz, a camps és a boss használja.
void party_add_mob(NetParty *party, int slot, int kind, int level, int x, int y);
void party_remove_mob(NetParty *party, int slot);
void party_mana(NetParty *party, int i, int pct);
void party_event(NetParty *party, int i, int event);
void net_character(int class_id, int weapon, int look);
void net_gear(const Item *items, bool swapped);
void net_pose(int16_t yaw, int16_t height, uint8_t pose);
void net_controls(int action, bool toggle_pet, bool change_zone);
void net_aim(int x, int y); // A nagy varázslat helye
void net_lock(int mob);     // -1: nincs befogva
const HostPacket *net_party(void);

#endif
