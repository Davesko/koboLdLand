// Ami a levegőben van: a napszak és az eső. A gazda gépe dönti el, mindenki azt látja, és
// a szörnyek is ahhoz igazodnak: éjjel és esőben később vesznek észre, éjjel viszont
// keményebbek, és többet érnek.

#ifndef AIR_H
#define AIR_H

#include <stdbool.h>
#include <stdint.h>

#define AIR_FOUL 4 // A LiveView.air bitje a napszak (0-3) fölött: rossz idő van

#define NIGHT_SIGHT  65  // Éjjel ennyi % távolságból vesznek észre
#define RAIN_SIGHT   80
#define BEHIND_SIGHT 55  // Hátulról, amíg járőrözik
#define NIGHT_FIERCE 112 // Az ütésük %-a
#define NIGHT_XP     15  // Ennyi %-kal több tapasztalat

#define AMBUSH_PCT   175 // Az első ütés %-a, ha még nem vettek észre
#define AMBUSH_RANGE 60  // Ennyin belülről számít annak

struct NetParty;

// A gazda gépe képkockánként beírja, a net.c innen teszi a csomagba.
void air_set(int phase, bool foul);
uint8_t air_now(void);

bool air_night(const struct NetParty *p, int y);         // y: 1/16 mező
bool air_rain(uint8_t air, int x, int y);                // Itt most esik-e
int air_notice(const struct NetParty *p, int mob, int who, int range);
// A mit sem sejtő szörnyet közelről éri az ütés.
bool air_ambush(const struct NetParty *p, int player, int mob);

#endif
