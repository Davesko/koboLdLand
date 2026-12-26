// A híred: ahogy a döntéseid jelleme (fates.h) a családoknál és a vidékeken visszajön.
// Egyetlen kör az egész: a Szív népe nem bírja a Zsebet, a Zsebé a Cselt, a Cselé a Szívet.
// Ezért aki valahol kedvenc, az máshol biztosan nem az. Tiszta szabály, a mentés része
// csak az eskü, a fates_mine két felső bitjében.

#ifndef REPUTE_H
#define REPUTE_H

#include <stdbool.h>

#include "loot.h"

#define REPUTE_MAX  3 // Ennyivel szerethetnek vagy utálhatnak
#define OATH_LIKES  2 // Ennyire kell bírnia a családnak, hogy befogadjon
#define REPUTE_LAND 5 // Fokonként ennyi hírnévpont egy vidéken

int repute_foe(int soul);      // Amelyik jellemet ez nem bírja
int repute_of(int soul);       // -3 és 3 közt: mennyire bír, aki ezt a jellemet tiszteli
int repute_family_soul(int family);
int repute_family(int family);
int repute_land_soul(int land);
int repute_land(int land);     // Hírnévpont, lehet negatív
int repute_price(int price, int opinion); // Fokonként 5%-kal kevesebb vagy több
const char *repute_word(int opinion);     // "imádnak" ... "utálnak"

int repute_sworn(void);        // FAMILY_, amelyiknek felesküdött, vagy -1
bool repute_may_swear(int family, int trust);
bool repute_swear(int family); // Örökre szól. Hamis, ha már van gazdája
void repute_seal(int family, int level, Item *out); // A család pecsétje

// Amit a lakók beszélnek rólad, két sor. NULL, ha nincs egyértelmű jellemed.
const char *const *repute_gossip(bool likes, int n);

#endif
