// Melyik vidéken mi él: a fajok szokásai, a vidékek szintjei és a ritkák.
// Csak táblázat, nincs állapota. A táborok (camps), a zsákmány és a Guide használja.

#ifndef PACKS_H
#define PACKS_H

#include <stdbool.h>

#include "content.h"

#define PACK_MAX   5 // Egy tábor legfeljebb ekkora
#define PACK_KINDS 9 // Ennyiféle szörny él egy vidéken
#define RARE_FIRST MOB_OLD_WOLF
#define RARE_LAST  MOB_VIKTOR

typedef struct
{
    uint8_t kind, min, max; // Hányan járnak együtt
    uint8_t weight;         // Milyen gyakori a vidéken
} Pack;

const Pack *region_pack(int area, int slot); // NULL: nincs több
int region_rare(int area);                   // A vidék nevesített szörnye, vagy 0
const char *region_name(int area);           // NULL: ott nem él semmi
void region_levels(int area, int *low, int *high);
int region_level(int area, int x, int z);    // Beljebb erősebbek. Mezőben.

int mob_habits(int kind);  // Melyik régi faj módjára harcol és mozog
int mob_base(int kind);    // A ritkák alakja és faja, a többinél önmaga
bool giant_kind(int kind); // Nagy testű: lassú, körbe csap
bool mob_rare(int kind);
bool mob_cold(int kind);     // Fagyos: a Bozontos bundája véd ellene
bool mob_peaceful(int kind); // Vad: sosem támad, elfut
bool mob_social(int kind); // Segít a közelben lévő fajtársának
int mob_notice(int kind);  // Ennyiről veszi észre a játékost, 1/16 mező
int mob_roam(int kind);    // Ennyire kóborol el otthonról

#endif
