// Két konzol egy játékban: az igazi net.c fut két folyamatban, köztük egy
// veszteséges műrádióval. A csatlakozó a mentett állásával érkezik, és semmi
// nem ronthatja el. Futtatás: make test

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include "journal.h"
#include "nodes.h"
#include "../source/net.c"
#include "save.h"
#include "world.h"

static int line;       // A másik konzol
static bool hosting, on_air = true, associated;
static WifiFromHostHandler from_host;
static WifiFromClientHandler from_client;
static struct { uint8_t kind, joined, live, size_low, size_high; uint8_t data[300]; } out, got;
static int tick_count, lost_every = 3;

bool Wifi_InitDefault(int flags) { (void)flags; return true; }
void Wifi_MultiplayerFromClientSetPacketHandler(WifiFromClientHandler h) { from_client = h; }
void Wifi_MultiplayerFromHostSetPacketHandler(WifiFromHostHandler h) { from_host = h; }
void Wifi_RxRawReadPacket(int base, int len, void *to) { memcpy(to, got.data + base, len); }
void Wifi_DisconnectAP(void) { associated = false; }
int Wifi_MultiplayerHostMode(int n, int a, int b) { (void)n; hosting = true; return a > WIRE_LIMIT || b > 276; }
int Wifi_MultiplayerClientMode(int a) { hosting = false; return a > 276; }
void Wifi_ConnectOpenAP(Wifi_AccessPoint *ap) { (void)ap; associated = true; }
int Wifi_GetData(int what, int size, void *to)
{
    (void)what;
    for (int i = 0; i < size; i++)
        ((uint8_t *)to)[i] = 7 * i + hosting;
    return size;
}
bool Wifi_LibraryModeReady(void) { return true; }
void Wifi_ScanMode(void) { }
void Wifi_SetChannel(int c) { (void)c; }
void Wifi_MultiplayerAllowNewClients(bool a) { (void)a; }
int Wifi_BeaconStart(const char *name, uint32_t id) { (void)name; (void)id; return 0; }
int Wifi_GetNumAP(void) { return 1; }
int Wifi_GetAPData(int i, Wifi_AccessPoint *ap)
{
    (void)i;
    *ap = (Wifi_AccessPoint){ { GAME_ID, { 'G' }, 1, 1, true } };
    return WIFI_RETURN_OK;
}
uint32_t Wifi_MultiplayerGetClientMask(void) { return got.joined ? 2 : 0; }
void Wifi_MultiplayerKickClientByAID(int aid) { (void)aid; }
int Wifi_AssocStatus(void) { return associated ? ASSOCSTATUS_ASSOCIATED : ASSOCSTATUS_DISCONNECTED; }

static int send_frame(const void *data, int size)
{
    if (on_air)
    {
        out.kind = 1;
        out.size_low = size;
        out.size_high = size >> 8;
        memcpy(out.data, data, size);
    }
    return 0;
}
int Wifi_MultiplayerHostCmdTxFrame(const void *data, int size) { return send_frame(data, size); }
int Wifi_MultiplayerClientReplyTxFrame(const void *data, int size) { return send_frame(data, size); }

// Egy képkocka mindkét oldalon, egymást bevárva.
static void frame(NetPosition at[NET_MAX_PLAYERS])
{
    out.kind = 0;
    net_update();
    if (at && (state == NET_HOSTING || state == NET_CONNECTED || state == NET_LOST))
        net_exchange(at);
    out.joined = associated;
    assert(write(line, &out, sizeof(out)) == sizeof(out));
    for (size_t have = 0; have < sizeof(got); )
    {
        ssize_t n = read(line, (uint8_t *)&got + have, sizeof(got) - have);
        assert(n > 0);
        have += n;
    }
    // Hol minden harmadik, hol két csomagból egy elvész.
    ++tick_count;
    if (!got.kind || tick_count % lost_every == 0)
        return;
    int size = got.size_low | got.size_high << 8;
    if (hosting && from_client)
        from_client(WIFI_MPTYPE_REPLY, 1, 0, size);
    else if (!hosting && from_host && associated)
        from_host(WIFI_MPTYPE_CMD, 0, size);
}

enum { HICCUP = 45, JOINED_BY = 400, PURCHASE = 500, QUIET = 1000, BACK = 1300, GONE = 1600, END = 2100 };

// Két oldalán festett felső, hogy a darabokból kelljen összerakni.
static const uint8_t *drawing(int seed)
{
    static uint8_t art[PAINT_BYTES];
    memset(art, 0, sizeof(art));
    for (int i = 0; i < PAINT_SIDE * PAINT_SIDE; i++)
    {
        paint_put(art, FACE_FRONT, i % PAINT_SIDE, i / PAINT_SIDE, i * seed % 13);
        paint_put(art, FACE_EXTRA, i % PAINT_SIDE, i / PAINT_SIDE, i * seed % 7);
    }
    return art;
}

static void host(void)
{
    SaveHero h;
    save_new(&h, "Gazda\0\0", CLASS_WARRIOR, ITEM_SWORD, &(KoboldLook){ .skin = 5, .horns = HORNS_RAM });
    h.carry = carry_new(CLASS_WARRIOR, 20);
    h.carry.garas = 1000;
    net_character(h.name, &h.look, &h.equipment[0], &h.carry, 77);
    net_gear(h.equipment, false);
    net_art(PAINT_HEAD, NULL);
    net_quests((uint16_t[OUTFIT_QUESTS]){ [3] = 7, [OUTFIT_QUESTS - 1] = 300 | OUTFIT_READY });
    net_art(PAINT_BODY, drawing(3));
    // Mindketten rajzolnak a térképre, a másiké is odaér.
    ink_mine.count = 0;
    ink_begin(1, 70, 50);
    for (int i = 1; i < 9; i++)
        ink_to(70 + i * 4, 50 + i % 2 * 20, 1);
    net_host();
    NetPosition at[NET_MAX_PLAYERS] = { { 68 * 16, 48 * 16 } };
    bool seen = false, painted = false, inked = false;
    for (int f = 0; f < END; f++)
    {
        on_air = f < GONE;
        frame(at);
        const NetReward *r = &party.view.rewards[1];
        if (party.view.players[1].id)
        {
            // Ha bent van, akkor a saját állásával van bent.
            assert(r->progress.level == 7 && r->garas >= 320 && r->rarity == RARITY_RARE);
            assert(!memcmp(party.view.players[1].name, "Bof\x80\0\0\0", 8));
        }
        seen |= party.view.players[1].id && net_outfit(1)->worn[SLOT_BODY].base_id == ITEM_MAIL_BODY
                && net_outfit(1)->worn[SLOT_BODY].rarity == RARITY_HEROIC && net_outfit(1)->look.nose == NOSE_TRUNK;
        painted |= !memcmp(net_paint(1, PAINT_BODY), drawing(7), PAINT_BYTES);
        int a[2], b[2], color;
        inked |= ink_count(1) == 3 && ink_line(1, 2, a, b, &color) && b[0] == 120 && b[1] == 90 && color == 2;
        if (f > BACK - 60 && f < BACK - 20)
            assert(!party.view.players[1].id); // A csendes társ kiesett
        assert(party.view.rewards[0].progress.level == 20 || !party.view.players[0].id);
    }
    assert(inked);
    assert(seen && (painted || lost_every <= 3) && party.view.bond >= 44);
}

static void client(void)
{
    SaveHero h;
    Rng dice;
    rng_init(&dice, 6);
    save_new(&h, "Bof\x80\0\0\0", CLASS_SHAMAN, ITEM_STAFF, &(KoboldLook){ .skin = 9, .nose = NOSE_TRUNK });
    item_make(&dice, ITEM_STAFF, RARITY_RARE, 6, &h.equipment[SLOT_WEAPON]);
    item_make(&dice, ITEM_MAIL_BODY, RARITY_HEROIC, 6, &h.equipment[SLOT_BODY]);
    h.carry = carry_new(CLASS_SHAMAN, 7);
    h.carry.garas = 345;
    h.carry.xp = 123;
    h.carry.potions = 1;
    h.carry.bond = 44;
    h.carry.breed = BREED_SHAGGY;
    net_purse(4321);
    net_character(h.name, &h.look, &h.equipment[0], &h.carry, 5);
    net_gear(h.equipment, false);
    net_art(PAINT_BODY, drawing(7));
    ink_mine.count = 0;
    ink_begin(2, 100, 90);
    ink_to(110, 60, 1);
    ink_to(120, 90, 1);
    net_scan();
    NetPosition at[NET_MAX_PLAYERS] = { [1] = { 69 * 16, 48 * 16 } };
    at[0] = at[1];
    bool lost = false, painted = false, inked = false, listed = false;
    for (int f = 0; f < END; f++)
    {
        on_air = f < QUIET || f >= BACK; // Közben hallgat, a gazda kiejti
        if (f >= PURCHASE && f < PURCHASE + HICCUP)
            on_air = false; // Épp a fizetéskor akad meg a wifi: a művelet így se vesszen el
        if (state == NET_SCANNING && net_host_count())
            net_join(0);
        if (f == GONE + 60) // Akinek adja, az már nincs ott: a tárgy visszajár
            assert(net_give(&h.equipment[SLOT_BODY], 0));
        if (f == PURCHASE)
            net_craft_action(BUY_DRINK, 0, 0);
        else // Közben tovább verekszik: az ütés nem írhatja felül
            net_controls(f == GONE + 400 ? BUY_DRINK : f > PURCHASE && f < PURCHASE + 90 && f % 10 == 0 ? BASIC : -1, false);
        frame(state == NET_CONNECTED || state == NET_LOST ? at : NULL);
        if (f == JOINED_BY)
        {
            assert(state == NET_CONNECTED && local_slot == 1);
            assert(party.view.rewards[0].progress.level == 20);
        }
        // A mentésbe kerülő állás soha, egyetlen képkockára sem romolhat el.
        const Carry *c = net_carry();
        int bought = f >= GONE + 400 ? 2 : f > PURCHASE + 99 ? 1 : 0;
        assert(c->level == 7 && c->xp == 123 && c->breed == BREED_SHAGGY && c->bond >= 44);
        assert(c->garas <= 345 && c->garas >= 295 && (f % 100 || c->garas == 345 - 25 * bought));
        lost |= state == NET_LOST;
        int a[2], b[2], color;
        listed |= local_slot == 1 && net_outfit(0)->quests[3] == 7 && net_outfit(0)->quests[OUTFIT_QUESTS - 1] == (300 | OUTFIT_READY);
        inked |= local_slot == 1 && ink_count(0) == 9 && ink_line(0, 8, a, b, &color) && b[0] == 102 && b[1] == 50 && color == 1;
        painted |= local_slot == 1 && net_outfit(0)->look.horns == HORNS_RAM
                   && !memcmp(net_paint(0, PAINT_BODY), drawing(3), PAINT_BYTES);
    }
    assert(party.view.rewards[local_slot].last_drop.base_id == ITEM_MAIL_BODY);
    assert(inked && listed);
    if (!painted || !lost || net_carry()->potions != 3)
        printf("%d. veszik: rajz %d, szakadás %d, ital %d\n", lost_every, painted, lost, net_carry()->potions);
    // Ha szabályosan elvész minden n., a rajz csak percek alatt ér át.
    assert((painted || lost_every <= 3) && lost && net_carry()->potions == 3 && party.view.rewards[local_slot].rarity == RARITY_RARE);
    assert(net_chips() == 4321); // A zseton is átjött, és semmi nem veszett el belőle
}

int main(void)
{
    world_init();
    nodes_init();
    for (int run = 0; run < 3; run++)
    {
        int pair[2];
        assert(!socketpair(AF_UNIX, SOCK_STREAM, 0, pair));
        fflush(stdout);
        pid_t child = fork();
        assert(child >= 0);
        lost_every = run == 0 ? 1000000 : run == 1 ? 3 : 2;
        line = pair[!child];
        close(pair[!!child]);
        if (!child)
        {
            client();
            _exit(0);
        }
        host();
        int status;
        waitpid(child, &status, 0);
        assert(WIFEXITED(status) && !WEXITSTATUS(status));
        close(line);
        // A következő menet tiszta lappal indul.
        net_leave();
        memset(&got, 0, sizeof(got));
        memset(&out, 0, sizeof(out));
        tick_count = 0;
    }
    puts("Rádió: a mentett karakter épségben oda-vissza");
    return 0;
}
