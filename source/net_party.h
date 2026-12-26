#ifndef NET_PARTY_H
#define NET_PARTY_H

#include "boons.h"
#include "casino.h"
#include "net.h"
#include "stack.h"
#include "boss.h"
#include "camps.h"
#include "carry.h"
#include "craft_net.h"
#include "events.h"
#include "hall.h"
#include "delve.h"
#include "trial.h"
#include "live.h"
#include "pals.h"
#include "loot.h"
#include "skills.h"
#include "talents.h"
#include "waves.h"
#include "air.h"
#include "elements.h"
#include "traits.h"


// LEARN + hely: pont a képességfára.
// EQUIP + gomb * SKILL_NODES + képesség (skill_node): képesség a gombra.
enum
{
    BASIC, X_SKILL, Y_SKILL, L_SKILL, R_SKILL,
    HEAVY, PERFECT, // Feltöltött ütés, és ha a felvillanáskor engedte el
    EVADE, DRINK, BUY_DRINK, UPGRADE,
    RESPEC = 15,
    LEARN = 16,
    EQUIP = LEARN + TREE_NODES,
    QUEST = EQUIP + SKILL_SLOTS * SKILL_NODES, // Küldetésjutalom, lásd prize_pay
    SWARM,  // arg: MOB_, arg2: darab, WAVE_ELITE. Lásd waves.h
    USE,   // Mesterségek: craft_net.c. Az arg és az arg2 mezővel együtt
    GATHER, PAY, GIFT, GIVE,
    BUY,   // arg: bolt, arg2: hely a pulton
    ADOPT, // arg: PET_BYTE, hátas vagy kísérő
    SELL,  // arg | arg2 << 8: ennyi garast ad érte a boltos
    DUTY,  // arg: mesterség, arg2: a kész lépés. Lásd duties.h
    SKIN,  // arg: tetem, arg2: ügyesség + sorszám * 4
    GRADE, // arg: a kért csarnokfokozat
    TAME,  // A közeli elfáradt ritka vadat
    TAVERN, // arg: TABLE_, arg2: az értéke
    EVENT, // arg: az éjféli kereskedő árusora
    ORDER, // arg: a mesterségszint tizede. Lásd orders.h
    MAP, // arg: egy kincses térkép szintje, arg2: a magja
    SEARCH, // Sikerült a kisjáték. arg: SEARCH_BODY, arg2: pont
    REST, // arg: REST_, arg2: a járat célja. Lásd rests.h
    TIES, // arg: ties_bits(), arg2: TIES_. Lásd mafia.h
    ERRAND, // arg: egy munka bére, lásd errand_pay
    DELVE, // arg: DELVE_, arg2: a dungeon vagy a terem. Lásd delve.h
    ROVER, // arg: hely + ROVER_ * 4, arg2: a serial. Lásd rovers.h
    ACTION_END,
};
_Static_assert(ACTION_END <= 256, "A művelet egy bájtban utazik");

#define DRINK_PRICE  25
#define DRINK_MAX    9
#define UPGRADE_PRICE(rarity) (150 << (rarity)) // A következő ritkaságig
#define BOND_LEVELS  5
#define MATE_RANGE   (14 * 16) // Ennyin belül számít a társ közelinek
#define LIFT_FRAMES  120       // Ennyi idő felsegíteni valakit

#define HOLD_FRAMES    34 // Ennyi töltés kell a nagy ütéshez
#define PERFECT_FRAMES 14 // Ennyi ideig tart a felvillanás

// NetReward.event: mi történt utoljára. Az events számláló jelzi az újat.
enum { EVENT_NONE, EVENT_COMBO, EVENT_TEAM, EVENT_BREAK, EVENT_DODGE, EVENT_FREE,
       EVENT_ROB, EVENT_SHELL, EVENT_BEHIND,
       EVENT_FUSE, EVENT_HELP,
       EVENT_AMBUSH, EVENT_GRUDGE, EVENT_REVENGE, EVENT_ROUT,
       EVENT_REACT = 32 }; // + REACT_.  // A liba lopott, a páncél fogott, hátba találta. HELP: segített egy küldetésben

// NetReward.cast: képesség azonosítója, vagy alaptámadás.
enum { CAST_GOOD = 128, // + G_ azonosító: bomba
       CAST_LIGHT = 200, CAST_HEAVY, CAST_PERFECT };

// ArenaMob.state bitjei
enum
{
    MOB_ANGRY = 1, MOB_LEAVING = 2, MOB_SLOWED = 4, MOB_POISONED = 8,
    MOB_MARKED = 16, MOB_STUNNED = 32, MOB_OPEN = 64, // Kábítás utáni ráépülés
    MOB_CRIT = 128, // Az utolsó találat kritikus volt
};

// Az eleje a társakra is tartozik, azt a gazda továbbküldi. Az attack mezőtől
// minden csak neki szól: négy játékos így is elfér egy csomagrészben (wire.c).
typedef struct {
    uint32_t id;
    uint16_t x, y; // 16 egység egy mező
    char name[8];
    uint16_t zone, sequence;
    int16_t yaw, height;
    uint8_t class_id, pet; // pet: PET_BYTE, lásd pets.h
    uint8_t weapon, page, pose; // page: 0 a karakter, 1+ a festése, lásd piece
    uint8_t craft;        // Mesterség + rang * 16
    uint8_t work;         // WORK_
    // A 0. lapon a karakter egy darabja, lásd carry.h. A többin a festése: a cím
    // (page - 1) * 256 + part, darabonként négy bájt a PAINT_ helyek oldalain. Az
    // INK_PAGE laptól a térképre írt rajza, lásd ink.h.
    uint8_t part, piece[PIECE];
    uint8_t mate, mate_hue, mate_level; // A szelíd társa, lásd tame.h. 0: nincs
    uint8_t den;          // Kinek az odújában van: hely + 1, lásd den.h
    Item hand;
    // Innen csak a gazdának.
    uint16_t attack;
    uint8_t action, arg, arg2; // Az arg a mesterségek műveleteihez, lásd craft_net.c
    uint8_t quality, revision;
    uint8_t ring, amulet;
    uint8_t vow;          // VOW_, lásd vows.h
    uint8_t lock;         // A befogott ellenfél a mobs tömbben + 1, 0: nincs
    uint16_t aim_x, aim_y; // A térképen kijelölt hely
    int16_t gear[STAT_COUNT];
    uint16_t knacks;      // A viselt készített holmik fogásai, KNACK_BIT
    Bid bid; // Kaszinó, lásd casino.h
} PlayerPacket;

// Az eleje harc közben folyton változik, a progress mezőtől a lassú rész jön:
// az ritkábban utazik, lásd wire.c.
typedef struct {
    uint16_t hp, mana, max_hp, max_mana;
    uint8_t cooldown[4], evade, flash;
    uint8_t charge, echo;
    uint16_t mark_x, mark_y;
    uint8_t lift; // Ennyire segítették már fel, LIFT_FRAMES-ig
    uint8_t pulse;
    uint16_t potion_wait;
    // Az utolsó támadás. A casts változásából rajzolja mindenki a lövedéket.
    uint8_t cast, casts, fly, aim; // fly: képkocka a becsapódásig, aim: mob + 1
    uint16_t cast_x, cast_y;
    uint8_t event, events;
    uint16_t heard; // A játékos utolsó attack száma, ami ideért: addig küldi a műveletét
    // Innen a lassú rész.
    Progress progress;
    Item last_drop;
    uint16_t garas;
    uint8_t drops, kills;
    uint8_t rarity, potions;
    uint8_t bar[SKILL_SLOTS];  // Képességek a gombokon
    uint8_t rank[SKILL_NODES]; // A képességfa
    uint8_t breed; // BREED_, a fajta passzívjaihoz
    uint8_t grade; // Legjobb csarnokfokozat
} NetReward;

typedef struct ArenaMob {
    uint16_t hp, max_hp;
    uint16_t x, y;
    uint8_t kind, warning, level;
    uint8_t span, state; // A warning teljes ideje, MOB_ bitek
} ArenaMob;

// A level felső bitje az elit: nagyobb, erősebb, és a tetemét át lehet kutatni.
#define MOB_ELITE 128
static inline int mob_level(const ArenaMob *mob) { return mob->level & ~MOB_ELITE; }
static inline bool mob_elite(const ArenaMob *mob) { return mob->level & MOB_ELITE; }

typedef struct HostPacket {
    PlayerPacket players[NET_MAX_PLAYERS];
    NetReward rewards[NET_MAX_PLAYERS];
    // Innen a csomag harmadik része, lásd wire.c.
    uint16_t zone, respawn, sequence;
    ArenaMob mobs[MOB_COUNT];
    BossView boss;
    uint8_t wave;
    HallView hall;
    uint16_t bond; // Közösen megölt szörnyek: ebből nő a csapatkötelék
    CampView camps;
    CraftView craft; // Innen külön rész
    TrialView trial;
    Corpse corpses[CORPSE_MAX];
    LiveView live;   // Külön rész
    CasinoView casino; // Az utolsó két rész
} HostPacket;

_Static_assert(sizeof(PlayerPacket) == 104, "PlayerPacket");

// Kilőtt, de még be nem csapódott támadás.
typedef struct {
    uint8_t frames;       // 0: szabad
    uint8_t skill, target; // skill 0: alaptámadás, target: mob, 255: hely
    uint8_t splash;
    uint16_t power;
    uint16_t x, y;
} Shot;
#define SHOTS 4

#define GIFTS 8

// Egy csomagban játékosonként egy esemény fér el. Ami épp nem fér ki, az itt vár a sorára.
#define EVENT_GAP 10
typedef struct
{
    uint8_t wait, count, late[4];
} EventLine;

typedef struct NetParty {
    HostPacket view;
    int area; // A kazamata, ahol valaki harcol, különben -1
    DelveHost delve;
    TrialHost trial;
    uint16_t corpse_left[CORPSE_MAX]; // Képkocka
    uint8_t fury[NET_MAX_PLAYERS];    // Készlet: eddig üthet nagyobbat
    uint16_t hold; // A feladat számlálója másodpercen belül
    uint8_t blow;  // Hányadik csapásnál tart a főellenség
    uint8_t calls; // Hányszor hívott már segítséget
    uint8_t cleared; // Aki már végzett a dungeonjével, és még ott áll. Játékosonként egy bit
    uint16_t calm;   // Ennyi képkocka óta nem mozdul és nem harcol senki a dungeonben
    uint16_t steps;  // Az ott lévők helyének összege: ebből látszik, hogy mozdult-e valaki
    Carry carry[NET_MAX_PLAYERS];    // Ezzel a karakterrel érkezik
    bool ready[NET_MAX_PLAYERS];     // A carry érvényes
    PieceBox boxes[NET_MAX_PLAYERS]; // Csatlakozó: ebből áll össze a carry
    Item gifts[NET_MAX_PLAYERS][GIFTS]; // Sorban, egyenként jutnak el a játékoshoz
    uint8_t gift_wait[NET_MAX_PLAYERS];
    uint16_t pet_clock[NET_MAX_PLAYERS];
    CampState camps;
    CraftHost craft;
    MobBrain minds[MOB_COUNT];
    Shot shots[NET_MAX_PLAYERS][SHOTS];
    SkillBook books[NET_MAX_PLAYERS];
    TalentHost talents; // A képességfa passzív helyei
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
    uint8_t hitter[MOB_COUNT]; // Ki ütötte utoljára
    uint8_t venom[MOB_COUNT];  // A mérge ereje: a halál a hatásokat törli
    PowerBrain powers;
    BoonBrain boons;
    ElementBrain elements;
    uint8_t vengeful[MOB_COUNT]; // Ennyi győzelemmel ébredt, lásd grudge.h
    EventLine lines[NET_MAX_PLAYERS];
    TraitBrain traits;
    StackBrain stacks; // Egymásra rakott varázslatok
    bool fused;        // A most becsapódó összeolvadt: a csapatkombó helyett az jár
    TrickBrain tricks;
    uint8_t wish, fresh; // Kért fokozat, és meddig kérhető még a belépés után
    uint8_t wish_seed;   // A kért kincses térkép magja
    uint32_t week;       // A gazda hete, a szabályok visszaállításához
    bool regrade;
    uint8_t tough; // A főellenség ennyi százalékkal kevesebb sebzést kap, lásd grades.c
    uint16_t rain;
    uint8_t rare_kind, tame_clock;
    uint16_t mate_clock[NET_MAX_PLAYERS];
    Pal pals[NET_MAX_PLAYERS][PAL_MEMORY]; // Elöl a legutóbb kint járt
    uint8_t pal_calm[NET_MAX_PLAYERS], pal_clock;
    HappenBrain happen;
    WaveBrain waves;
    MafiaBrain mafia;
    RoverBrain rovers;
    TavernBrain table;
    CasinoBrain casino;
    uint32_t purse[NET_MAX_PLAYERS]; // Ennyi zsetonnal érkezik
    uint8_t foes; // Az új ellenfelek életének és ütésének százaléka, 0: 100
    uint8_t owed; // A tempóból összegyűlt késés, százalék
} NetParty;

int bond_level(int bond);
bool boss_kind(int kind); // Egy csarnok ura
bool party_behind(const NetParty *party, int i); // Van nála jóval nagyobb szintű társ
bool party_newer(uint16_t next, uint16_t old);
void party_init(NetParty *party, uint32_t seed);
bool party_beat(NetParty *party, const PlayerPacket inputs[NET_MAX_PLAYERS]); // Igaz, ha ebben a képkockában lépni kell: a view.live.pace szerint
// A helyi játékos karaktere. A csatlakozókét a tick rakja össze a darabokból:
// amíg nincs meg, nem kerülnek be a játékba.
void party_welcome(NetParty *party, int i, const Carry *carry);
// Az i. játékos mostani állása. Hamis, ha még nincs bent.
bool party_carry(const HostPacket *view, int i, Carry *out);
void party_tick(NetParty *party, const PlayerPacket inputs[NET_MAX_PLAYERS]);
int party_smooth(int current, int target);
int arena_weapon(int class_id, int index);
int mob_reach(int kind); // Eddig ér el az ütése
bool mob_has(const ArenaMob *mob, StatusId status); // Rá lehet-e épülni
// A gazda szabályaihoz, a camps és a boss használja.
void party_add_mob(NetParty *party, int slot, int kind, int level, int x, int y);
void party_elite(NetParty *party, int slot); // A most betett ellenfelet elitté teszi
void party_place_mob(NetParty *party, int slot, int kind, int level, int x, int y); // Pontosan ezen a szinten
void party_remove_mob(NetParty *party, int slot);
void party_mana(NetParty *party, int i, int pct);
void party_event(NetParty *party, int i, int event);
void party_refresh(NetParty *party, int i); // Változott az erősítése
bool party_aloft(const NetParty *party, int i); // Hátason repül: nem érik el, és ő sem üt
bool party_give(NetParty *party, int i, const Item *item); // Hamis, ha még sok úton van
void party_gain(NetParty *party, int i, int xp, int garas);
// Az i. játékos bombája: a célpontra vagy előre, cast a rajzolt kép.
void party_throw(NetParty *party, int i, int cast, int radius, int power);
bool party_scald(NetParty *party, int i, int pct); // Az élete százaléka. Hamis, ha kigurult előle
void party_harm(NetParty *party, int i, int mob, int power); // Mint a robbanás, egy ellenfélre
void party_ail(NetParty *party, int i, StatusId status, int value, int frames); // Rossz hatás egy játékoson
void party_blast(NetParty *party, int i, int x, int y, int radius, int power, StatusId status, int value, int frames);
// A választott karakter. A seed a véletlen magja, minden induláskor más legyen.
void net_character(const char name[8], const KoboldLook *look, const Item *weapon, const Carry *carry, uint32_t seed);
uint32_t net_chips(void);            // A zsetonom, ahogy a gazda utoljára visszaigazolta
void net_purse(uint32_t chips);      // A mentett zseton, a net_character előtt
// Kaszinóparancs. Hamis, amíg az előzőt nem igazolta vissza a gazda.
bool net_bid(int op, int a, int b, int sum);
bool net_bid_busy(void);
const Carry *net_carry(void);        // A saját állásom, az utolsó, amit a gazda visszaigazolt
const Outfit *net_outfit(int slot);  // Ahogy egy társ kinéz. Az id nélküli hely üres
const uint8_t *net_paint(int slot, int place); // Egy társ festése, PAINT_BYTES
void net_art(int place, const uint8_t *art);   // A sajátom, NULL: festetlen
void net_gear(const Item *items, bool swapped);
void net_pose(int16_t yaw, int16_t height, uint8_t pose);
// DS módban a kalandorok kódja nincs a memóriában: ott a pace mindig 0, és így senki sem jön.
static inline bool rovers_live(const NetParty *p) { return p->rovers.pace || p->view.live.rovers[0].who || p->view.live.rovers[1].who; }
void net_controls(int action, bool change_zone);
void net_pets(int mount, int pet); // Amin ül, és aki kíséri
void net_den(int host, const DenLook *look); // Kinek az odújában vagyok (hely + 1), és a sajátom
void net_quests(const uint16_t *list); // A naplóm, OUTFIT_QUESTS
void net_mate(int species, int hue, int level); // A szelíd társam
void net_aim(int x, int y); // A nagy varázslat helye
void net_lock(int mob);     // -1: nincs befogva
void net_craft(int badge, int work); // Lásd craft_badge
void net_craft_action(int action, int arg, int arg2);
bool net_craft_busy(void); // Még úton van az előző művelet
bool net_give(const Item *item, int to); // Hamis, ha az előző ajándék még úton van
const HostPacket *net_party(void);

#endif
