// A három nép: a nevük, a leírásuk és a passzívjaik. A fajta a külsőből derül ki
// (look_breed), a gazda a Carry-ből ismeri. Csak adat és szabály.

#ifndef BREEDS_H
#define BREEDS_H

#include "look.h"
#include "stats.h"

typedef struct
{
    const char *name, *home;
    const char *story[2];
    struct { const char *name, *text; } gift[2]; // Harci, világjáró
} BreedDef;

const BreedDef *breed_def(int breed);
// A viselt holmi után: a Bozontos bundája élet, a Nagyfülű füle kritikus esély.
void breed_stats(int breed, Stats *stats);
int breed_ail(int breed, int frames);         // A rossz hatás hossza: a kemény koponya hamarabb kitisztul
int breed_frost(int breed, bool cold, int hurt); // Amit egy fagyos ellenfél (mob_cold) üt rajta
int breed_bag(int breed, int size);           // Ekkora táskája, legfeljebb SAVE_BAG
int breed_sack(int size);                     // Visszafelé: a vett táska a plusz zsebek nélkül

#define BREED_BUTT 28  // A Szarvas ekkora körben öklel a gurulása végén, 1/16 mező
#define BREED_HEAR 10  // A Nagyfülű ennyi képkockával előbb hallja meg az ütést
#define BREED_LUCK 4   // A Szarvas minden ennyiedik füvét duplán szedi

#endif
