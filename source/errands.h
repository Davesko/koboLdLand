// Véletlen megbízások a fogadókban: három-öt lépésből álló láncok, amelyeket a játék rak
// össze a megbízóból, a környék táboraiból, résztájaiból és településeiből. A játékos
// gépén fut, a mentés része. A bért a gazda fizeti (wages.h).

#ifndef ERRANDS_H
#define ERRANDS_H

#include "jobs.h"

typedef struct
{
    uint8_t theme;       // A megbízó sorszáma + 1, 0: nincs megbízás
    uint8_t step, steps; // Hányadik lépésnél tart, 0-tól
    uint8_t spare;
    Job job;             // A mostani lépés
    uint16_t finished;   // Eddig ennyi láncot fejezett be
    uint16_t spare2;
} Errand;
_Static_assert(sizeof(Errand) == 16, "Az Errand mérete a mentés része");

extern Errand errand_mine;
void errand_clean(Errand *e);
int errand_themes(void);
// Új lánc a hely körül. Hamis, ha semmit sem talált hozzá.
bool errand_roll(Rng *rng, int x, int z, int level, int story, Errand *out);
bool errand_next(Rng *rng, int x, int z, int level, int story, Errand *e); // Hamis: ez volt az utolsó lépés
const char *errand_who(const Errand *e);
const char *errand_title(const Errand *e);
const char *errand_plea(const Errand *e); // Mit akar
const char *errand_line(const Errand *e); // Mit mond a mostani lépésről
const char *errand_end(const Errand *e);  // Amit a végén mond

#endif
