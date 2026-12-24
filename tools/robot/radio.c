// Műrádió a robotnak. Egyedül néma: nincs wifi. Két robotnál (lásd radio_pair) a két
// folyamat képkockánként egymást bevárva cserél csomagot, és néha elveszít egyet.

#include <dswifi9.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "net.h"
#include "wire.h"

static int line = -1; // A másik konzol
static bool hosting, associated;
static WifiFromHostHandler from_host;
static WifiFromClientHandler from_client;
static struct { uint8_t kind, joined, live, size_low, size_high; uint8_t data[300]; } out, got;
static int tick_count, lost_every;

bool Wifi_InitDefault(int flags) { (void)flags; return line >= 0; }
void Wifi_MultiplayerFromClientSetPacketHandler(WifiFromClientHandler h) { from_client = h; }
void Wifi_MultiplayerFromHostSetPacketHandler(WifiFromHostHandler h) { from_host = h; }
void Wifi_RxRawReadPacket(int base, int len, void *to) { memcpy(to, got.data + base, len); }
void Wifi_DisconnectAP(void) { associated = false; }
int Wifi_MultiplayerHostMode(int n, int a, int b) { (void)n; hosting = true; return line < 0 || a > WIRE_LIMIT || b > WIRE_LIMIT; }
int Wifi_MultiplayerClientMode(int a) { hosting = false; return line < 0 || a > WIRE_LIMIT; }
void Wifi_ConnectOpenAP(Wifi_AccessPoint *ap) { (void)ap; associated = true; }
int Wifi_GetData(int what, int size, void *to) { (void)what; for (int i = 0; i < size; i++) ((uint8_t *)to)[i] = i * 37 + 5 + hosting; return size; }
bool Wifi_LibraryModeReady(void) { return line >= 0; }
void Wifi_ScanMode(void) { }
void Wifi_SetChannel(int channel) { (void)channel; }
void Wifi_MultiplayerAllowNewClients(bool allow) { (void)allow; }
int Wifi_BeaconStart(const char *name, uint32_t game_id) { (void)name; (void)game_id; return 0; }
int Wifi_GetNumAP(void) { return got.live ? 1 : 0; }
int Wifi_GetAPData(int index, Wifi_AccessPoint *to)
{
    (void)index;
    *to = (Wifi_AccessPoint){ { 0x4B4F0000u | NET_PROTOCOL_VERSION, { 'G' }, 1, 1, true } };
    return WIFI_RETURN_OK;
}
uint32_t Wifi_MultiplayerGetClientMask(void) { return got.joined ? 2 : 0; }
void Wifi_MultiplayerKickClientByAID(int aid) { (void)aid; }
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

void radio_pair(int socket, int lost)
{
    line = socket;
    lost_every = lost;
}

// Képkockánként egyszer. Hamis, ha a másik már végzett.
bool radio_tick(void)
{
    if (line < 0)
        return true;
    out.joined = associated;
    out.live = hosting && net_state() == NET_HOSTING;
    if (write(line, &out, sizeof(out)) != sizeof(out))
        return false;
    out.kind = 0;
    for (size_t have = 0; have < sizeof(got);)
    {
        ssize_t n = read(line, (uint8_t *)&got + have, sizeof(got) - have);
        if (n <= 0)
            return false;
        have += n;
    }
    if (!got.kind || (lost_every && ++tick_count % lost_every == 0))
        return true;
    int size = got.size_low | got.size_high << 8;
    if (hosting && from_client)
        from_client(WIFI_MPTYPE_REPLY, 1, 0, size);
    else if (!hosting && from_host && associated)
        from_host(WIFI_MPTYPE_CMD, 0, size);
    return true;
}
