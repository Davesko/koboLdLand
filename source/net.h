// Helyi többjátékos kapcsolat: egy gazda és legfeljebb három csatlakozó.
//
// Használat: net_host() vagy net_scan() + net_join(), majd képkockánként egyszer
// net_update(). Játék közben utána net_exchange(). Kilépéskor net_leave().

#ifndef NET_H
#define NET_H

#include <stdbool.h>
#include <stdint.h>

#define NET_MAX_PLAYERS 4

// Növeld, ha bármelyik csomag felépítése változik. Eltérő verziójú játékok nem
// tudnak csatlakozni egymáshoz.
#define NET_PROTOCOL_VERSION 30

typedef enum
{
    NET_OFF,       // Nincs kapcsolat, egyedül játszunk
    NET_STARTING,  // A rádió átáll a kért módra
    NET_HOSTING,   // Mi vagyunk a gazda
    NET_SCANNING,  // Gazdát keresünk
    NET_JOINING,   // Csatlakozunk, még nincs helyünk
    NET_CONNECTED, // Csatlakoztunk egy gazdához
    NET_LOST,      // Játék közben megszakadt a kapcsolat
    NET_ERROR,     // Nem sikerült, lásd net_error()
} NetState;

typedef struct
{
    uint16_t x;
    uint16_t y;
} NetPosition;

typedef struct
{
    char name[11];
    int players;
    bool same_version;
    bool joinable;
} NetHost;

// Mérőszámok a kapcsolat teszteléséhez. A tömbök indexe a játékos helye.
typedef struct
{
    int seconds;                  // A kapcsolat kora
    int drops;                    // Hány csatlakozó esett ki (csak a gazdánál)
    int rate[NET_MAX_PLAYERS];    // Csomag az utolsó másodpercben
    int max_gap[NET_MAX_PLAYERS]; // Leghosszabb szünet, képkockában
} NetStats;

void net_host(void);
void net_scan(void);
void net_join(int host_index);
void net_leave(void);
void net_update(void);

// Elküldi a saját pozíciónkat, és beírja a többiekét. A visszaadott maszk n.
// bitje jelzi, hogy az n. helyen van játékos. A saját helyünket nem írja felül.
uint32_t net_exchange(NetPosition positions[NET_MAX_PLAYERS]);

NetState net_state(void);
const char *net_error(void);
int net_local_slot(void); // A gazda és az egyedül játszó mindig 0
int net_host_count(void);
const NetHost *net_get_host(int index);
const NetStats *net_stats(void);

#endif
