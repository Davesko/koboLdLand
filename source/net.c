#include "net_party.h"
#include "vows.h"
#include "ink.h"
#include "parts.h"
#include "sets.h"
#include "paint.h"
#include "pets.h"
#include "prefs.h"
#include "wire.h"
#include <stddef.h>
#include <stdio.h>

#include <string.h>
#include <time.h>

#include <nds.h>
#include <dswifi9.h>

// A jeladó azonosítója: felső fele a játék, alsó fele a protokoll verziója.
#define GAME_ID_BASE 0x4B4F0000u
#define GAME_ID      (GAME_ID_BASE | NET_PROTOCOL_VERSION)
#define GAME_ID_MASK 0xFFFF0000u

#define CHANNEL       7
#define MAX_HOSTS     4
#define SETTLE_FRAMES 10        // Várakozás módváltás után
#define START_TIMEOUT (5 * 60)
#define JOIN_TIMEOUT  (10 * 60)
#define PEER_TIMEOUT  (3 * 60)  // Ennyi csend után a másik fél kiesett

typedef struct
{
    bool present;
    bool seen;    // Jött már tőle csomag
    int silence;  // Képkockák az utolsó csomag óta
    int received; // Csomagok a mostani másodpercben
} Peer;

static NetState state = NET_OFF;
static const char *error_text = "";
static bool wifi_ready;
static bool want_host;
static int state_frames;
static int session_frames;
static int local_slot;
static PlayerPacket me;
static PlayerPacket known[NET_MAX_PLAYERS];
static Peer peers[NET_MAX_PLAYERS];
static NetStats stats;

static Wifi_AccessPoint access_points[MAX_HOSTS];
static NetHost hosts[MAX_HOSTS];
static int host_count;

// Ezeket a csomagkezelők írják, amelyek megszakításból is futhatnak. A fő
// program csak kritikus szakaszban nyúlhat hozzájuk.
static volatile bool rx_enabled;
static PlayerPacket rx_players[NET_MAX_PLAYERS]; // A gazdánál
static WirePacket rx_parts[WIRE_PARTS];         // A csatlakozónál
static int rx_part_count[WIRE_PARTS];
static int parts_seen; // Melyik részek érkeztek már meg
static uint8_t next_turn;
static Item weapon_hand;   // A saját fegyverem, amíg az ajándék foglalja a me.hand helyét
static bool swap_waits;
static int craft_wait;     // Addig semmi más művelet ne írja felül
static int gift_frames;    // Legalább ennyi ideig küldöm az ajándékot
static bool unheard;       // Pénzről vagy tárgyról szóló művelet, amit a gazda még nem nyugtázott
#define LATER 4
static struct { uint8_t action, arg, arg2; } later[LATER]; // Ami közben jött, sorban
static Item refused;       // Ajándék, ami már nem ért oda: visszajár
static int later_count;
static NetParty party;
static uint32_t displayed[NET_MAX_PLAYERS];
static uint16_t displayed_zone;
static uint32_t chips;         // A zsetonom, ugyanígy
static Carry mine;             // Az állásom, ahogy a gazda utoljára visszaigazolta
static uint32_t seed;
static Outfit outfit;          // Ahogy kinézek
static uint8_t art[PAINT_PLACES][PAINT_BYTES];
#define QUEST_PAGE (INK_PAGE - 1)
_Static_assert((sizeof(art) / PIECE >> 8) + 2 < QUEST_PAGE && INK_MATES == NET_MAX_PLAYERS, "A festés és a rajz lapjai nem érhetnek össze");
static uint8_t next_part;
static int next_art;
static struct                  // A társak külseje a darabjaikból
{
    uint32_t id;
    PieceBox box;
    Outfit outfit;
    uint8_t art[PAINT_PLACES][PAINT_BYTES];
} looks[NET_MAX_PLAYERS];

const HostPacket *net_party(void)
{
    return &party.view;
}

const Carry *net_carry(void) { return &mine; }
uint32_t net_chips(void) { return chips; }
void net_purse(uint32_t sum) { chips = sum; }

bool net_bid_busy(void) { return me.bid.seq != party.view.casino.ack[local_slot]; }

bool net_bid(int op, int a, int b, int sum)
{
    if (net_bid_busy())
        return false;
    me.bid = (Bid){ me.bid.seq + 1, op, a, b, sum, sum >> 8 };
    return true;
}
const Outfit *net_outfit(int slot) { return &looks[slot].outfit; }
const uint8_t *net_paint(int slot, int place) { return looks[slot].art[place]; }

void net_art(int place, const uint8_t *from)
{
    if (!from && !(outfit.faces >> place * PAINT_FACES & ((1 << PAINT_FACES) - 1)))
        return;
    for (int face = 0; face < PAINT_FACES; face++)
    {
        uint8_t *to = art[place] + face * PAINT_FACE, any = 0;
        if (from)
            memcpy(to, from + face * PAINT_FACE, PAINT_FACE);
        else
            memset(to, 0, PAINT_FACE);
        for (int i = 0; i < PAINT_FACE; i++)
            any |= to[i];
        uint32_t bit = 1u << (place * PAINT_FACES + face);
        outfit.faces = any ? outfit.faces | bit : outfit.faces & ~bit;
    }
}

// Tiszta lap: a gazda szabályai velem kezdődnek, a mostani állásommal.
static void begin_party(uint32_t start)
{
    party_init(&party, start);
    grades_week(&party, time(NULL) / (7 * 24 * 60 * 60));
    party_welcome(&party, local_slot, &mine);
    party.purse[local_slot] = chips;
    party.view.casino.ack[local_slot] = me.bid.seq;
}

void net_character(const char name[8], const KoboldLook *look, const Item *weapon, const Carry *carry, uint32_t start)
{
    mine = *carry;
    seed = start;
    me.class_id = carry->class_id;
    me.weapon = weapon->base_id;
    me.quality = weapon->rarity;
    me.hand = weapon_hand = *weapon;
    outfit.look = *look;
    me.zone = 2;
    memcpy(me.name, name, sizeof(me.name));
    if (state == NET_OFF)
    {
        me.pet = 0;
        me.id = 1;
        begin_party(seed);
    }
}

// A festésem következő négy bájtja. A gazda legfeljebb négy képkockánként adja
// tovább a játékosokat (wire_turn), ezért egy darab négyszer megy el egymás után.
// A lista hossza prímre kerekül, hogy ne mindig ugyanazok a darabok vesszenek el.
static void next_paint(void)
{
    enum { CHUNKS = PAINT_FACE / PIECE, REPEAT = 4 };
    if ((next_part - PIECES) % REPEAT)
        return; // A csomagban marad az előző
    // A naplóm két-két küldetése önmagában is érvényes, ezért nem kell hozzá ellenőrző összeg.
    static uint8_t turn, list;
    turn = (turn + 1) & 3;
    if (!turn || !(outfit.faces || ink_wants()))
    {
        list = (list + 1) % (OUTFIT_QUESTS / 2);
        me.page = QUEST_PAGE;
        me.part = list;
        for (int i = 0; i < PIECE; i++)
            me.piece[i] = outfit.quests[list * 2 + i / 2] >> i % 2 * 8;
        return;
    }
    // A friss rajz azonnal megy, a régi csak minden hetedik darab a festés közt.
    static uint8_t since;
    since = (since + 1) % 7;
    if ((ink_fresh() || !outfit.faces || !since) && ink_next(&me.page, &me.part, me.piece))
        return;
    if (!outfit.faces)
        return;
    int faces = 0;
    for (uint32_t left = outfit.faces; left; left &= left - 1)
        faces++;
    int count = faces * CHUNKS, length = count + 1;
    for (int i = 2; i * i <= length; i++)
        if (length % i == 0)
            length++, i = 1;
    next_art = (next_art + 1) % length;
    int index = next_art < count ? next_art : next_art - count, face = 0;
    for (int skip = index / CHUNKS; !(outfit.faces >> face & 1) || skip--; face++) {}
    int at = face * CHUNKS + index % CHUNKS;
    me.page = 1 + (at >> 8);
    me.part = at;
    memcpy(me.piece, &art[0][0] + at * PIECE, PIECE);
}

// Minden válaszban elmegy a karakterem egy darabja. Körönként új pillanatkép,
// utána a festésem egy része. Amíg csatlakozom, a gazdának csak az állásom kell.
// A gazda állására viszont senki sem kíváncsi, ő a külsejével kezdi.
// Amíg friss vonal vár a térképen, addig a karakter darabjai ritkábban mennek.
enum { HOST_ROUND = 79, GUEST_ROUND = 67, INK_ROUND = 199 };
static void next_piece(void)
{
    static uint8_t pieces[PIECE * PIECES];
    int first = want_host ? PIECE_WORN : 0;
    int round = ink_fresh() ? INK_ROUND : want_host ? HOST_ROUND : GUEST_ROUND; // Prímek, ahogy a PIECES is, és a WIRE_ROUND körében is hamar minden darab sorra kerül
    if (next_part < first)
        next_part = first;
    if (next_part >= PIECES)
        next_paint();
    else
    {
        if (next_part == first)
            carry_pack(&mine, chips, &outfit, pieces);
        me.page = 0;
        me.part = next_part;
        memcpy(me.piece, pieces + PIECE * next_part, PIECE);
    }
    bool painted = (outfit.faces || ink_wants()) && state != NET_JOINING;
    // Festés nélkül is marad a végén pár hely a naplónak, a hossz itt is prím.
    int plain = state == NET_JOINING ? PIECES : first + (want_host ? 23 : 37);
    if (++next_part >= (painted ? first + round : plain))
        next_part = first;
}

void net_quests(const uint16_t *list) { memcpy(outfit.quests, list, sizeof(outfit.quests)); }

static uint8_t full_set; // SET_, a gazdának a work felső bitjeiben

void net_gear(const Item *items, bool swapped)
{
    Stats gear={0};
    memcpy(outfit.worn,items,sizeof(outfit.worn));
    me.ring=items[SLOT_RING].base_id;
    me.amulet=items[SLOT_AMULET].base_id;
    for (int i=1;i<SLOT_COUNT;i++) item_add_stats(&items[i], &gear);
    sets_add(items,&gear);
    full_set=set_full(items);
    me.knacks=knack_mine=parts_worn(items);
    for (int i=0;i<STAT_COUNT;i++) me.gear[i]=gear.value[i];
    if(swapped)
    {
        me.weapon=items[0].base_id;
        me.quality=items[0].rarity;
        weapon_hand=items[0];
        if(gift_frames) swap_waits=true; // Az ajándék után jelenti be
        else { me.hand=items[0]; ++me.revision; }
    }
}

void net_pose(int16_t yaw, int16_t height, uint8_t pose)
{
    me.yaw=yaw;
    me.height=height;
    me.pose=pose;
}

void net_craft(int badge, int work)
{
    me.craft = badge;
    me.vow = vow_mine;
    me.work = work | full_set << 4;
}

void net_craft_action(int action, int arg, int arg2)
{
    if (net_craft_busy() && !(state == NET_OFF || state == NET_LOST))
    {
        // Az előzőt nem írhatja felül, amíg az oda nem ért.
        if (later_count < LATER)
        {
            later[later_count].action = action;
            later[later_count].arg = arg;
            later[later_count++].arg2 = arg2;
        }
        return;
    }
    if (gift_frames)
        return;
    me.action = action;
    me.arg = arg;
    me.arg2 = arg2;
    ++me.attack;
    craft_wait = 20;
    unheard = state == NET_CONNECTED;
}

bool net_craft_busy(void) { return gift_frames || craft_wait || unheard || later_count; }

bool net_give(const Item *item, int to)
{
    if (net_craft_busy())
        return false;
    net_craft_action(GIVE, 0, to);
    weapon_hand = me.hand;
    me.hand = *item;
    gift_frames = 40;
    return true;
}

void net_pets(int mount, int pet)
{
    me.pet = PET_BYTE(mount, pet);
}

void net_den(int host, const DenLook *look)
{
    me.den = host;
    outfit.den = *look;
}

void net_mate(int species, int hue, int level)
{
    me.mate = species;
    me.mate_hue = hue;
    me.mate_level = level;
}

void net_controls(int action, bool change_zone)
{
    if (state != NET_CONNECTED || party.view.rewards[local_slot].heard == me.attack)
        unheard = false;
    // A művelet és az ajándék együtt utazik, addig más nem írhatja felül.
    if (gift_frames && !(gift_frames == 1 && unheard) && --gift_frames == 0)
    {
        me.hand = weapon_hand;
        if (swap_waits)
            ++me.revision;
        swap_waits = false;
    }
    if (craft_wait)
        craft_wait--;
    if (later_count && !gift_frames && !craft_wait && !unheard)
    {
        int count = later_count;
        later_count = 0;
        net_craft_action(later[0].action, later[0].arg, later[0].arg2);
        later_count = count - 1;
        memmove(later, later + 1, later_count * sizeof(later[0]));
    }
    if (action >= 0 && !gift_frames && !unheard && craft_wait < 14)
    {
        me.action = action;
        ++me.attack;
    }
    if (change_zone && (state == NET_HOSTING || state == NET_OFF))
        me.zone = me.zone == 1 ? 2 : 1;
}

void net_aim(int x, int y)
{
    me.aim_x = x;
    me.aim_y = y;
}

void net_lock(int mob)
{
    me.lock = mob + 1;
}

static int rx_count[NET_MAX_PLAYERS];

static void reply(void)
{
    static WireReply packet;
    packet.player = me;
    packet.sum = wire_sum(&packet.player, sizeof(packet.player));
    Wifi_MultiplayerClientReplyTxFrame(&packet, sizeof(packet));
}

// Csomagkezelők: itt tilos a printf, a malloc és minden lassú művelet.

static void on_client_packet(Wifi_MPPacketType type, int aid, int base, int len)
{
    if (!rx_enabled || type != WIFI_MPTYPE_REPLY)
        return;
    if (aid < 1 || aid >= NET_MAX_PLAYERS || len < (int)sizeof(WireReply))
        return;

    static WireReply packet;
    Wifi_RxRawReadPacket(base, sizeof(packet), &packet);
    if (packet.sum != wire_sum(&packet.player, sizeof(packet.player)))
        return;
    rx_players[aid] = packet.player;
    rx_count[aid]++;
}

static void on_host_packet(Wifi_MPPacketType type, int base, int len)
{
    if (!rx_enabled || type != WIFI_MPTYPE_CMD || len < (int)sizeof(WirePacket))
        return;

    static WirePacket packet;
    Wifi_RxRawReadPacket(base, sizeof(packet), &packet);
    if (packet.part >= WIRE_PARTS || packet.sum != wire_sum(&packet, offsetof(WirePacket, sum)))
        return;
    rx_parts[packet.part] = packet;
    rx_part_count[packet.part]++;
}

static void set_state(NetState new_state)
{
    state = new_state;
    state_frames = 0;
}

static void reset_session(void)
{
    int old_ime = enterCriticalSection();
    memset(rx_players, 0, sizeof(rx_players));
    memset(rx_part_count, 0, sizeof(rx_part_count));
    parts_seen = next_turn = gift_frames = craft_wait = later_count = 0;
    unheard = false;
    memset(rx_count, 0, sizeof(rx_count));
    leaveCriticalSection(old_ime);

    me.attack = me.pet = me.sequence = 0;
    me.zone = 2;
    me.hand = weapon_hand;
    swap_waits = false;
    next_part = 0;
    local_slot = 0;
    begin_party(me.id ^ seed);
    memset(looks, 0, sizeof(looks));
    for (int i = 0; i < NET_MAX_PLAYERS; i++)
        ink_forget(i);
    memset(displayed, 0, sizeof(displayed));
    memset(known, 0, sizeof(known));
    memset(peers, 0, sizeof(peers));
    memset(&stats, 0, sizeof(stats));
    session_frames = 0;
}

static void radio_off(void)
{
    rx_enabled = false;
    if (wifi_ready)
        Wifi_DisconnectAP(); // Gazdaként is üres módba tesz, és elküldi a többieket
}

static void fail(const char *text)
{
    radio_off();
    error_text = text;
    set_state(NET_ERROR);
}

static bool start_wifi(void)
{
    if (wifi_ready)
        return true;

    if (!Wifi_InitDefault(INIT_ONLY | WIFI_LOCAL_ONLY))
        return false;

    Wifi_MultiplayerFromClientSetPacketHandler(on_client_packet);
    Wifi_MultiplayerFromHostSetPacketHandler(on_host_packet);
    wifi_ready = true;
    return true;
}

static void start(bool as_host)
{
    if (!start_wifi())
    {
        fail("A wifi nem indul el");
        return;
    }

    reset_session();
    host_count = 0;
    want_host = as_host;

    int result = as_host
        ? Wifi_MultiplayerHostMode(NET_MAX_PLAYERS - 1, sizeof(WirePacket),
                                   sizeof(PlayerPacket))
        : Wifi_MultiplayerClientMode(sizeof(WireReply));

    if (result != 0)
        fail("Hibás csomagméret");
    else
        set_state(NET_STARTING);
}

void net_host(void)
{
    start(true);
}

void net_scan(void)
{
    start(false);
}

void net_join(int host_index)
{
    if (state != NET_SCANNING || host_index < 0 || host_index >= host_count)
        return;
    if (!hosts[host_index].joinable)
        return;

    reset_session();
    rx_enabled = true;
    Wifi_ConnectOpenAP(&access_points[host_index]);
    set_state(NET_JOINING);
}

void net_leave(void)
{
    radio_off();
    reset_session();
    set_state(NET_OFF);
}

static void read_local_id(void)
{
    // A MAC-cím utolsó négy bájtja minden konzolon más.
    uint8_t mac[6] = { 0 };
    Wifi_GetData(WIFIGETDATA_MACADDRESS, sizeof(mac), mac);
    me.id = ((uint32_t)mac[2] << 24) | (mac[3] << 16) | (mac[4] << 8) | mac[5];
    if (me.id == 0)
        me.id = 1;

    begin_party(me.id ^ seed);
}

static void update_starting(void)
{
    if (state_frames > START_TIMEOUT)
    {
        fail("A wifi nem válaszol. Próbáld újra!");
        return;
    }
    if (!Wifi_LibraryModeReady() || state_frames < SETTLE_FRAMES)
        return;

    read_local_id();

    if (!want_host)
    {
        Wifi_ScanMode();
        set_state(NET_SCANNING);
        return;
    }

    Wifi_SetChannel(CHANNEL);
    Wifi_MultiplayerAllowNewClients(true);
    if (Wifi_BeaconStart("koboLdLand", GAME_ID) != 0)
    {
        fail("A csapat nem indult el. Próbáld újra!");
        return;
    }

    rx_enabled = true;
    set_state(NET_HOSTING);
}

static void copy_name(char *out, int out_size, const Wifi_NintendoVendorInfo *info)
{
    // A konzol betűtípusa csak ASCII, minden más karakter helyére ? kerül.
    int max = sizeof(info->name) / sizeof(info->name[0]);
    int len = info->name_len < max ? info->name_len : max;
    if (len > out_size - 1)
        len = out_size - 1;

    for (int i = 0; i < len; i++)
    {
        uint16_t c = info->name[i];
        out[i] = (c >= 32 && c < 127) ? (char)c : '?';
    }
    out[len] = '\0';
}

static void update_scanning(void)
{
    int found = Wifi_GetNumAP();
    host_count = 0;

    for (int i = 0; i < found && host_count < MAX_HOSTS; i++)
    {
        Wifi_AccessPoint *ap = &access_points[host_count];
        if (Wifi_GetAPData(i, ap) != WIFI_RETURN_OK)
            continue;
        if ((ap->nintendo.game_id & GAME_ID_MASK) != GAME_ID_BASE)
            continue;

        NetHost *host = &hosts[host_count];
        copy_name(host->name, sizeof(host->name), &ap->nintendo);
        host->players = ap->nintendo.players_current;
        host->same_version = ap->nintendo.game_id == GAME_ID;
        host->joinable = host->same_version && ap->nintendo.allows_connections
                         && host->players < NET_MAX_PLAYERS;
        host_count++;
    }
}

// Átveszi a csomagkezelőktől az új adatokat.
static void take_players(PlayerPacket packets[NET_MAX_PLAYERS], int counts[NET_MAX_PLAYERS])
{
    int old_ime = enterCriticalSection();
    memcpy(packets, rx_players, sizeof(rx_players));
    memcpy(counts, rx_count, sizeof(rx_count));
    memset(rx_count, 0, sizeof(rx_count));
    leaveCriticalSection(old_ime);
}

// A gazda részeit egyenként fűzi be, a régieket eldobja. Hamis, ha nem jött
// olyan csomag, amelyben a gazda minket is felsorol.
static bool take_parts(void)
{
    static WirePacket parts[WIRE_PARTS];
    int counts[WIRE_PARTS];
    int old_ime = enterCriticalSection();
    memcpy(parts, rx_parts, sizeof(parts));
    memcpy(counts, rx_part_count, sizeof(counts));
    memset(rx_part_count, 0, sizeof(rx_part_count));
    leaveCriticalSection(old_ime);

    static uint16_t last[WIRE_PARTS];
    bool alive = false;
    for (int part = 0; part < WIRE_PARTS; part++)
    {
        if (!counts[part]
            || (parts_seen & BIT(part) && !party_newer(parts[part].sequence, last[part])))
            continue;
        if (part == 0)
        {
            // Ebből tudjuk meg a helyünket, és azt is, ha a gazda már
            // kiesettnek tekint.
            static HostPacket view;
            if (!wire_unpack(&parts[0], &view))
                continue;
            int my_slot = -1;
            for (int slot = 1; slot < NET_MAX_PLAYERS; slot++)
                if (view.players[slot].id == me.id)
                    my_slot = slot;
            if (my_slot < 0)
                continue;
            local_slot = my_slot;
            memcpy(known, view.players, sizeof(known));
        }
        else if (!(parts_seen & BIT(0)) || parts[part].who[local_slot] != wire_tag(me.id))
            continue; // Ha a gazda épp nem lát minket, a mi helyünkön nullák állnak
        if (!wire_unpack(&parts[part], &party.view))
            continue;
        if (part == 0)
        {
            // Amit csak a gazdának küldünk, azt nem kapjuk vissza.
            enum { SECRET = offsetof(PlayerPacket, attack) };
            memcpy((uint8_t *)&party.view.players[local_slot] + SECRET, (uint8_t *)&me + SECRET, sizeof(me) - SECRET);
        }
        last[part] = parts[part].sequence;
        parts_seen |= BIT(part);
        alive = true;
    }
    return alive;
}

static void count_packets(int slot, int received)
{
    Peer *peer = &peers[slot];

    if (received > 0)
        peer->seen = true;

    peer->received += received;
    peer->silence = received > 0 ? 0 : peer->silence + 1;
    if (peer->seen && peer->silence > stats.max_gap[slot])
        stats.max_gap[slot] = peer->silence;
}

static void update_hosting(void)
{
    PlayerPacket packets[NET_MAX_PLAYERS];
    int counts[NET_MAX_PLAYERS];
    take_players(packets, counts);

    uint32_t mask = Wifi_MultiplayerGetClientMask();

    for (int slot = 1; slot < NET_MAX_PLAYERS; slot++)
    {
        Peer *peer = &peers[slot];
        bool associated = (mask & BIT(slot)) != 0;

        if (associated && !peer->present)
        {
            // Új csatlakozó: a hely előző gazdájának adatai már nem érvényesek.
            memset(peer, 0, sizeof(*peer));
            peer->present = true;
            stats.max_gap[slot] = 0;
            stats.rate[slot] = 0;
        }
        else if (!associated)
        {
            if (peer->present)
                stats.drops++;
            peer->present = false;
            stats.rate[slot] = 0;
            known[slot].id = 0;
            continue;
        }

        count_packets(slot, counts[slot]);
        if (counts[slot] > 0 && (known[slot].id != packets[slot].id
            || party_newer(packets[slot].sequence, known[slot].sequence)))
            known[slot] = packets[slot];

        // A könyvtár nem veszi észre, ha egy konzolt kikapcsolnak. Felszabadítjuk
        // a helyét, hogy vissza tudjon jönni.
        if (peer->silence > PEER_TIMEOUT)
        {
            Wifi_MultiplayerKickClientByAID(slot);
            known[slot].id = 0;
            peer->silence = 0;
        }
    }
}

static void update_client(void)
{
    if (state == NET_JOINING)
    {
        if (Wifi_AssocStatus() == ASSOCSTATUS_CANNOTCONNECT)
        {
            fail("Nem sikerült csatlakozni");
            return;
        }
        if (state_frames > JOIN_TIMEOUT)
        {
            fail("A gazda nem válaszol");
            return;
        }
    }

    bool alive = take_parts();
    if (parts_seen == WIRE_ALL)
    {
        me.zone = party.view.zone;
        if (state == NET_JOINING)
            set_state(NET_CONNECTED);
    }

    if (state != NET_CONNECTED)
        return;

    count_packets(0, alive);
    if (peers[0].silence > PEER_TIMEOUT)
    {
        radio_off();
        begin_party(me.id ^ seed); // Egyedül folytatja, ahol a gazdánál tartott
        if (unheard) // Amit a gazda már nem kapott meg, az itthon történik meg
        {
            if (me.action == GIVE)
                refused = me.hand;
            else if (later_count < LATER)
            {
                memmove(later + 1, later, later_count++ * sizeof(later[0]));
                later[0].action = me.action;
                later[0].arg = me.arg;
                later[0].arg2 = me.arg2;
            }
            unheard = false;
            craft_wait = 20; // Előbb a saját játékom álljon fel
        }
        me.hand = weapon_hand;
        gift_frames = 0;
        set_state(NET_LOST);
    }
}

static void update_stats(void)
{
    session_frames++;
    if (session_frames % 60 != 0)
        return;

    stats.seconds++;
    for (int slot = 0; slot < NET_MAX_PLAYERS; slot++)
    {
        stats.rate[slot] = peers[slot].received;
        peers[slot].received = 0;
    }
}

void net_update(void)
{
    state_frames++;

    switch (state)
    {
        case NET_STARTING:
            update_starting();
            break;
        case NET_SCANNING:
            update_scanning();
            break;
        case NET_HOSTING:
            update_hosting();
            break;
        case NET_JOINING:
            update_client();
            // A gazda csak a válaszunkból ismer meg minket.
            if (state == NET_JOINING
                && Wifi_AssocStatus() == ASSOCSTATUS_ASSOCIATED)
            {
                ++me.sequence; // Enélkül a gazda réginek venné a következő darabot
                next_piece();
                reply();
            }
            break;
        case NET_CONNECTED:
            update_client();
            break;
        default:
            break;
    }

    if (state == NET_HOSTING || state == NET_CONNECTED)
        update_stats();
}

static void host_tick(void)
{
    // Ha bármiért kiestem a saját játékomból, ugyanazzal az állással térek vissza.
    if (!party.view.players[local_slot].id)
    {
        party_welcome(&party, local_slot, &mine);
        party.purse[local_slot] = chips;
    }
    party.view.live.pace = prefs_pace();
    party.view.live.air = air_now();
    party.rovers.pace = isDSiMode() ? prefs_rovers() : ROVERS_OFF; // Lásd rovers_door.h
    party.foes = prefs_foes() == 100 ? 0 : prefs_foes();
    if (party_beat(&party, known))
        party_tick(&party, known);
}

static void remember(void)
{
    Carry now;
    if (party.view.players[local_slot].id == me.id && party_carry(&party.view, local_slot, &now)
        && now.class_id == mine.class_id)
    {
        mine = now;
        chips = casino_worth(&party.view.casino, local_slot);
    }
}

static void see(int slot, const PlayerPacket *remote)
{
    if (looks[slot].id != remote->id)
    {
        memset(&looks[slot], 0, sizeof(looks[slot]));
        looks[slot].id = remote->id;
        ink_forget(slot);
    }
    if (remote->page == QUEST_PAGE)
    {
        for (int i = 0; i < 2 && remote->part < OUTFIT_QUESTS / 2; i++)
            looks[slot].outfit.quests[remote->part * 2 + i] = remote->piece[i * 2] | remote->piece[i * 2 + 1] << 8;
        return;
    }
    if (remote->page >= INK_PAGE)
    {
        ink_take(slot, remote->page, remote->part, remote->piece);
        return;
    }
    if (remote->page)
    {
        int at = ((remote->page - 1) << 8 | remote->part) * PIECE;
        if (at < (int)sizeof(looks[slot].art) && looks[slot].outfit.faces >> at / PAINT_FACE & 1)
            memcpy(&looks[slot].art[0][0] + at, remote->piece, PIECE);
        return;
    }
    static Outfit now;
    piece_add(&looks[slot].box, remote->part, remote->piece);
    if (!piece_outfit(&looks[slot].box, &now))
        return;
    // Másik tárgyon ne maradjon ott az előző festése.
    for (int place = 0; place < PAINT_PLACES; place++)
    {
        const Item *is = &now.worn[paint_slot(place)], *was = &looks[slot].outfit.worn[paint_slot(place)];
        bool same = is->base_id == was->base_id && item_seed(is) == item_seed(was);
        for (int face = 0; face < PAINT_FACES; face++)
            if (!same || !(now.faces >> (place * PAINT_FACES + face) & 1))
                memset(looks[slot].art[place] + face * PAINT_FACE, 0, PAINT_FACE);
    }
    memcpy(now.quests, looks[slot].outfit.quests, sizeof(now.quests));
    looks[slot].outfit = now;
}

uint32_t net_exchange(NetPosition positions[NET_MAX_PLAYERS])
{
    uint32_t mask = BIT(local_slot);

    if (state == NET_OFF || state == NET_LOST)
    {
        me.x = positions[local_slot].x;
        me.y = positions[local_slot].y;
        memset(known, 0, sizeof(known));
        known[local_slot] = me;
        host_tick();
        if (refused.base_id && party_give(&party, local_slot, &refused))
            refused = (Item){ 0 };
        remember();
        return mask;
    }
    if (state != NET_HOSTING && state != NET_CONNECTED)
        return mask;

    ++me.sequence;
    me.x = positions[local_slot].x;
    me.y = positions[local_slot].y;
    next_piece();
    known[local_slot] = me;

    if (state == NET_HOSTING)
        host_tick();
    remember();

    for (int slot = 0; slot < NET_MAX_PLAYERS; slot++)
    {
        const PlayerPacket *remote = &party.view.players[slot];
        if (slot == local_slot || !remote->id || remote->zone != party.view.zone)
        {
            displayed[slot] = 0;
            continue;
        }
        bool snap = displayed[slot] != remote->id || displayed_zone != party.view.zone;
        positions[slot].x = snap ? remote->x : party_smooth(positions[slot].x, remote->x);
        positions[slot].y = snap ? remote->y : party_smooth(positions[slot].y, remote->y);
        displayed[slot] = remote->id;
        see(slot, remote);
        mask |= BIT(slot);
    }
    displayed_zone = party.view.zone;

    if (state == NET_HOSTING)
    {
        static WirePacket packet;
        wire_pack(&party.view, wire_turn(next_turn, wire_casino(&party.view)), &packet);
        next_turn = (next_turn + 1) % WIRE_ROUND;
        Wifi_MultiplayerHostCmdTxFrame(&packet, sizeof(packet));
    }
    else
    {
        // Minden képkockában kell új válasz, különben a gazda kiesettnek hisz.
        reply();
    }

    return mask;
}

NetState net_state(void)
{
    return state;
}

const char *net_error(void)
{
    return error_text;
}

int net_local_slot(void)
{
    return local_slot;
}

int net_host_count(void)
{
    return host_count;
}

const NetHost *net_get_host(int index)
{
    return &hosts[index];
}

const NetStats *net_stats(void)
{
    return &stats;
}
