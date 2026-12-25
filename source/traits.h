// Az elitek jellemvonásai: mindegyik mást kér a játékostól. A fajából és a szintjéből jön
// ki, ezért minden gép tudja, és ugyanaz az elit mindig ugyanolyan.

#ifndef TRAITS_H
#define TRAITS_H

#include <stdbool.h>
#include <stdint.h>

#include "camps.h"
#include "net.h"

typedef enum
{
    TRAIT_NONE,
    TRAIT_THORNS,   // A közelről jövő gyors ütés visszaszúr
    TRAIT_LEECH,    // Az ütése gyógyítja
    TRAIT_VOLATILE, // Halálakor robban
    TRAIT_LEADER,   // Amíg él, a társai keményebbek
    TRAIT_SHELL,    // Burka van, elemi reakció vagy villanó ütés töri fel
    TRAIT_STORMY,   // Időnként a lábad alá csap
    TRAITS
} TraitId;

#define TRAIT_LEVEL 6   // Ez alatt az elitek egyszerűek
#define LEADER_NEAR 128
#define SHELL_DOWN  480 // Ennyi ideig marad törve a burok
#define STORMY_WAIT 260
#define FEAR_FRAMES 200 // Az elit vezér halála után a falkája megfutamodik
#define FEAR_HURT   125 // Futás közben ennyi %-ot sebződik

struct NetParty;
struct ArenaMob;

typedef struct
{
    uint16_t open[MOB_COUNT]; // A burok ennyi ideig törött
    uint16_t wait[MOB_COUNT];
    uint8_t fear[MOB_COUNT]; // Ennyi ideig menekül
} TraitBrain;

TraitId trait_of(const struct ArenaMob *mob);
const char *trait_name(int trait); // "Tüskés"
const char *trait_hint(int trait); // Mit tegyek ellene

int trait_guard(struct NetParty *p, int i, int j, bool skill, bool mighty); // A sebzés %-a
int trait_fierce(const struct NetParty *p, int j);                          // Az ütése %-a
void trait_struck(struct NetParty *p, int j); // Eltalált egy játékost
void trait_crack(struct NetParty *p, int i, int j);
void trait_death(struct NetParty *p, int j); // Még a tábora törlése előtt
bool trait_fear(struct NetParty *p, int j);  // Épp fut-e. Képkockánként egyszer
void traits_tick(struct NetParty *p);

#endif
