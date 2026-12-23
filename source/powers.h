// A legendás fegyverek képességei. Csak a gazda számol: a net_party szól, ha
// valaki gurul, tökéletesen üt, öl, iszik vagy elesik.

#ifndef POWERS_H
#define POWERS_H

#include <stdbool.h>
#include <stdint.h>

#include "loot.h"
#include "net.h"

typedef enum
{
    POWER_NONE, POWER_TRAIL, POWER_BURST, POWER_SPLIT, POWER_STAB, POWER_FIELD, POWER_TWICE,
    POWER_SHARE, POWER_BOLTS, POWER_PLAGUE, POWER_REFUSE, POWER_BLADE, POWER_SHAKE,
} PowerId;

// Ami a földön marad, vagy egy pillanatra felvillan.
typedef enum
{
    ZONE_NONE,
    ZONE_FIRE, ZONE_ICE,                                    // Ezek hatnak is
    ZONE_BOOM, ZONE_BOLT, ZONE_VENOM, ZONE_SHOCK, ZONE_SOUL, // Ezek csak látszanak
    ZONE_FUSE,                                               // Ha lejár, a játékosokat üti
} ZoneId;

#define ZONES      12
#define ZONE_TICKS 4 // A left ennyi képkockánként fogy
typedef struct
{
    uint16_t x, y;
    uint8_t kind, radius, left, owner;
} Zone;

typedef struct
{
    uint16_t stabbed[NET_MAX_PLAYERS]; // Ebben a gurulásban már megszúrt ellenfelek
    uint16_t refuse[NET_MAX_PLAYERS];  // Ennyi idő múlva tagadhatja meg újra a halált
    uint8_t trail[NET_MAX_PLAYERS], clock;
} PowerBrain;

struct NetParty;

PowerId item_power(const Item *item);        // Csak legendás példányé
const char *item_power_text(const Item *item); // Vagy NULL

void powers_evade(struct NetParty *p, int i);
void powers_perfect(struct NetParty *p, int i, int j); // Tökéletes ütés a j. ellenfélen
void powers_shot(struct NetParty *p, int i, int j);    // Alaptámadás talált
bool powers_twice(const struct NetParty *p, int i);
void powers_area(struct NetParty *p, int i, int x, int y); // Nagy képesség csapódott be
void powers_drink(struct NetParty *p, int i);
void powers_kill(struct NetParty *p, int j);           // A j. ellenfél meghalt
void powers_tick(struct NetParty *p);
void zone_add(struct NetParty *p, ZoneId kind, int x, int y, int radius, int frames, int owner);

#endif
