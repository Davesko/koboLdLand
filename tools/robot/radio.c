// Műrádió a robotnak. Egyedül néma: nincs wifi. Több robotnál (lásd radio_pair) a gazda és a
// legfeljebb három csatlakozó képkockánként egymást bevárva cserél csomagot, és néha elveszít egyet.

#include <dswifi9.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "net.h"
#include "wire.h"

static int lines[NET_MAX_PLAYERS - 1], line_count; // A gazdának minden csatlakozóhoz egy, nekik egy a gazdához
static int number; // Hányadik konzol, a wifi címe ebből lesz
static bool hosting, associated;
static WifiFromHostHandler from_host;
static WifiFromClientHandler from_client;
static struct { uint8_t kind, joined, live, kick, size_low, size_high; uint8_t data[300]; } out, inbox[NET_MAX_PLAYERS - 1], *got = inbox;
static int tick_count, lost_every, kicked;

bool Wifi_InitDefault(int flags) { (void)flags; return line_count > 0; }
void Wifi_MultiplayerFromClientSetPacketHandler(WifiFromClientHandler h) { from_client = h; }
void Wifi_MultiplayerFromHostSetPacketHandler(WifiFromHostHandler h) { from_host = h; }
void Wifi_RxRawReadPacket(int base, int len, void *to) { memcpy(to, got->data + base, len); }
void Wifi_DisconnectAP(void) { associated = false; }
int Wifi_MultiplayerHostMode(int n, int a, int b) { (void)n; hosting = true; return !line_count || a > WIRE_LIMIT || b > WIRE_LIMIT; }
int Wifi_MultiplayerClientMode(int a) { hosting = false; return !line_count || a > WIRE_LIMIT; }
void Wifi_ConnectOpenAP(Wifi_AccessPoint *ap) { (void)ap; associated = true; }
int Wifi_GetData(int what, int size, void *to) { (void)what; for (int i = 0; i < size; i++) ((uint8_t *)to)[i] = i * 37 + 5 + number; return size; }
bool Wifi_LibraryModeReady(void) { return line_count > 0; }
void Wifi_ScanMode(void) { }
void Wifi_SetChannel(int channel) { (void)channel; }
void Wifi_MultiplayerAllowNewClients(bool allow) { (void)allow; }
int Wifi_BeaconStart(const char *name, uint32_t game_id) { (void)name; (void)game_id; return 0; }
int Wifi_GetNumAP(void) { return inbox[0].live && !hosting ? 1 : 0; }
int Wifi_GetAPData(int index, Wifi_AccessPoint *to)
{
    (void)index;
    *to = (Wifi_AccessPoint){ { 0x4B4F0000u | NET_PROTOCOL_VERSION, { 'G' }, 1, 1, true } };
    return WIFI_RETURN_OK;
}
uint32_t Wifi_MultiplayerGetClientMask(void)
{
    uint32_t mask = 0;
    for (int i = 0; i < line_count; i++)
        mask |= inbox[i].joined ? 2u << i : 0;
    return mask;
}
void Wifi_MultiplayerKickClientByAID(int aid) { kicked = aid; }
int Wifi_AssocStatus(void) { return associated ? ASSOCSTATUS_ASSOCIATED : ASSOCSTATUS_DISCONNECTED; }

static int send_frame(const void *data, int size)
{
    out.kind = 1;
    out.size_low = size;
    out.size_high = size >> 8;
    memcpy(out.data, data, size);
    return 0;
}
int Wifi_MultiplayerHostCmdTxFrame(const void *data, int size) { return send_frame(data, size); }
int Wifi_MultiplayerClientReplyTxFrame(const void *data, int size) { return send_frame(data, size); }

void radio_pair(int socket, int lost, int side)
{
    lines[line_count++] = socket;
    lost_every = lost;
    number = side;
}

void radio_forget(void)
{
    while (line_count)
        close(lines[--line_count]);
}

// Képkockánként egyszer. Hamis, ha valamelyik másik már végzett.
bool radio_tick(void)
{
    out.joined = associated;
    out.live = hosting && net_state() == NET_HOSTING;
    out.kick = kicked;
    kicked = 0;
    for (int i = 0; i < line_count; i++)
        if (write(lines[i], &out, sizeof(out)) != sizeof(out))
            return false;
    out.kind = 0;
    for (int i = 0; i < line_count; i++)
    {
        got = &inbox[i];
        for (size_t have = 0; have < sizeof(*got);)
        {
            ssize_t n = read(lines[i], (uint8_t *)got + have, sizeof(*got) - have);
            if (n <= 0)
                return false;
            have += n;
        }
    }
    for (int i = 0; i < line_count; i++)
    {
        got = &inbox[i];
        if (!hosting && got->kick == number - 1 && got->kick)
            associated = false;
        // Negatív veszteség: szakaszonként hosszabb időre teljesen elhallgat ez a vonal.
        ++tick_count;
        bool lost = lost_every > 0 ? tick_count % lost_every == 0
                                   : lost_every && (tick_count / line_count + (number + i) * 397) % 1900 < -lost_every;
        if (!got->kind || lost)
            continue;
        int size = got->size_low | got->size_high << 8;
        // KEVER=n: átlagosan minden n. csomagban összekeveredik pár bájt. A játéknak ezt is túl kell élnie.
        static int mix = -1;
        static unsigned roll = 12345;
        if (mix < 0)
            mix = getenv("KEVER") ? atoi(getenv("KEVER")) : 0;
        if (mix && (roll = roll * 1103515245u + 12345 + number) / 65536 % mix == 0)
            for (int k = 0; k < 6; k++)
            {
                roll = roll * 1103515245u + 12345;
                got->data[roll / 65536 % size] = k & 1 ? 255 : roll >> 8;
            }
        if (hosting && from_client && got->joined)
            from_client(WIFI_MPTYPE_REPLY, i + 1, 0, size);
        else if (!hosting && from_host && associated)
            from_host(WIFI_MPTYPE_CMD, 0, size);
    }
    return true;
}
