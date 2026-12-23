// Pótlék a dswifi helyett a radio_testhez: két folyamat játszik el két konzolt.

#ifndef STUB_DSWIFI9_H
#define STUB_DSWIFI9_H

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    uint32_t game_id;
    uint16_t name[10];
    uint8_t name_len, players_current;
    bool allows_connections;
} Wifi_NintendoVendorInfo;

typedef struct { Wifi_NintendoVendorInfo nintendo; } Wifi_AccessPoint;

typedef enum { WIFI_MPTYPE_CMD = 1, WIFI_MPTYPE_REPLY = 2 } Wifi_MPPacketType;
enum { ASSOCSTATUS_DISCONNECTED, ASSOCSTATUS_ASSOCIATED, ASSOCSTATUS_CANNOTCONNECT };
enum { WIFI_RETURN_OK };
enum { INIT_ONLY = 1, WIFI_LOCAL_ONLY = 2, WIFIGETDATA_MACADDRESS = 0 };

typedef void (*WifiFromHostHandler)(Wifi_MPPacketType, int base, int len);
typedef void (*WifiFromClientHandler)(Wifi_MPPacketType, int aid, int base, int len);

bool Wifi_InitDefault(int flags);
void Wifi_MultiplayerFromClientSetPacketHandler(WifiFromClientHandler handler);
void Wifi_MultiplayerFromHostSetPacketHandler(WifiFromHostHandler handler);
void Wifi_RxRawReadPacket(int base, int len, void *out);
void Wifi_DisconnectAP(void);
int Wifi_MultiplayerHostMode(int clients, int host_size, int client_size);
int Wifi_MultiplayerClientMode(int client_size);
void Wifi_ConnectOpenAP(Wifi_AccessPoint *ap);
int Wifi_GetData(int what, int size, void *out);
bool Wifi_LibraryModeReady(void);
void Wifi_ScanMode(void);
void Wifi_SetChannel(int channel);
void Wifi_MultiplayerAllowNewClients(bool allow);
int Wifi_BeaconStart(const char *name, uint32_t game_id);
int Wifi_GetNumAP(void);
int Wifi_GetAPData(int index, Wifi_AccessPoint *out);
uint32_t Wifi_MultiplayerGetClientMask(void);
void Wifi_MultiplayerKickClientByAID(int aid);
int Wifi_AssocStatus(void);
int Wifi_MultiplayerHostCmdTxFrame(const void *data, int size);
int Wifi_MultiplayerClientReplyTxFrame(const void *data, int size);

#endif
