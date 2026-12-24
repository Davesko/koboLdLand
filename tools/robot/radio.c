// Néma rádió a robotnak: nincs wifi, egyedül játszik.

#include <dswifi9.h>

bool Wifi_InitDefault(int flags) { (void)flags; return false; }
void Wifi_MultiplayerFromClientSetPacketHandler(WifiFromClientHandler handler) { (void)handler; }
void Wifi_MultiplayerFromHostSetPacketHandler(WifiFromHostHandler handler) { (void)handler; }
void Wifi_RxRawReadPacket(int base, int len, void *out) { (void)base; (void)len; (void)out; }
void Wifi_DisconnectAP(void) { }
int Wifi_MultiplayerHostMode(int clients, int host_size, int client_size) { (void)clients; (void)host_size; (void)client_size; return 1; }
int Wifi_MultiplayerClientMode(int client_size) { (void)client_size; return 1; }
void Wifi_ConnectOpenAP(Wifi_AccessPoint *ap) { (void)ap; }
int Wifi_GetData(int what, int size, void *out) { (void)what; for (int i = 0; i < size; i++) ((uint8_t *)out)[i] = i * 37 + 5; return size; }
bool Wifi_LibraryModeReady(void) { return false; }
void Wifi_ScanMode(void) { }
void Wifi_SetChannel(int channel) { (void)channel; }
void Wifi_MultiplayerAllowNewClients(bool allow) { (void)allow; }
int Wifi_BeaconStart(const char *name, uint32_t game_id) { (void)name; (void)game_id; return 0; }
int Wifi_GetNumAP(void) { return 0; }
int Wifi_GetAPData(int index, Wifi_AccessPoint *out) { (void)index; (void)out; return 1; }
uint32_t Wifi_MultiplayerGetClientMask(void) { return 0; }
void Wifi_MultiplayerKickClientByAID(int aid) { (void)aid; }
int Wifi_AssocStatus(void) { return ASSOCSTATUS_DISCONNECTED; }
int Wifi_MultiplayerHostCmdTxFrame(const void *data, int size) { (void)data; (void)size; return 0; }
int Wifi_MultiplayerClientReplyTxFrame(const void *data, int size) { (void)data; (void)size; return 0; }
