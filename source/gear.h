// Hogyan néz ki egy tárgy. Minden példánynak saját magja van (item_seed), abból
// jön a formája, a mintája és a színei. A ritkább díszesebb. Nem változtat a
// tárgy értékein, és minden konzolon ugyanazt adja.

#ifndef GEAR_H
#define GEAR_H

#include "loot.h"

enum { HELM_GREAT, HELM_HORNED, HELM_SPIKED, HELM_WINGED, HELM_CROWN, HELM_VISOR, HELM_COUNT };  // Lemez
enum { COIF_HOOD, COIF_NASAL, COIF_KETTLE, COIF_RIDGE, COIF_COUNT };                               // Lánc
enum { HOOD_PLAIN, HOOD_FEATHER, HOOD_BANDIT, HOOD_GOGGLES, HOOD_EARED, HOOD_COUNT };              // Bőr
enum { HAT_WIZARD, HAT_TURBAN, HAT_MITRE, HAT_JESTER, HAT_BAND, HAT_COWL, HAT_COUNT };             // Szövet

enum { PADS_NONE, PADS_ROUND, PADS_LAYERED, PADS_SPIKED, PADS_WING, PADS_GEM, PADS_FINS, PADS_GLASS, PADS_LEAF, PADS_COUNT };

enum { EMBLEM_NONE, EMBLEM_GEM, EMBLEM_STRIPE, EMBLEM_CROSS, EMBLEM_BUTTONS, EMBLEM_COUNT };

typedef struct
{
    uint16_t main, trim, gem; // RGB15
    uint8_t tile;             // TILE_
    uint8_t shape;            // Fejfedőnél a fajtája szerinti lista
    uint8_t pads;             // PADS_, a felsőn
    uint8_t emblem;
    uint8_t spikes;           // 0-3: ennyi tüske
    uint8_t size;             // 0-3: penge, toll, taréj hossza
    bool rag;                 // Kezdő rongy
    bool lopsided;            // Csak az egyik vállán van vállvért
    bool skirt, cape, collar, cuff, crest;
    bool glow;                // Legendás: a dísze világít
} Gear;

Gear gear_of(const Item *item);
uint16_t gear_mix(uint16_t a, uint16_t b, int t); // t: 0-31

#endif
