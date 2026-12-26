// Amit a játékos magának állít be: a játékmenet beállításai és a gombok helye a
// térkép körül. A koboldjával együtt mentődik (save.h). Minden 0 az alapállás,
// mert a régi mentésben is az van.

#ifndef PREFS_H
#define PREFS_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    PREF_PACE,    // A gazda játékának üteme
    PREF_FOES,    // A gazda ellenfeleinek ereje
    PREF_GATHER,  // Gyűjtés: ügyességgel vagy magától
    PREF_LOCK,    // Ütéskor magától befogja-e a közelit
    PREF_HOME,    // Az első ütésnél a harci képernyőre ugorjon-e
    PREF_VIEW,    // Milyen messziről néz a kamera
    PREF_TURN,    // Az L és az R merre forgat
    PREF_MUSIC,
    PREF_RING,    // Az élet melyik oldali ív
    PREF_NUMBERS, // Mit írjon az ívek fölé
    PREF_ROVERS,  // Járnak-e kalandorok a világban. Az Ismerőseim ablakában állítható
    PREF_COUNT,
    PREF_ROOM = 16 // Ennyi fér a mentésbe
} PrefId;

// Mi van egy helyen. Az 1-4 a képességsáv gombja.
enum
{
    PUT_DEFAULT, PUT_SKILL, PUT_POTION = PUT_SKILL + 4, PUT_SADDLE, PUT_PAL, PUT_BOTH, PUT_EMPTY,
    PUT_GOOD = 128 // + G_ azonosító
};
#define PREF_PLACES 6 // Balra fent, jobbra fent, balra középen, jobbra középen, balra lent, jobbra lent

typedef struct
{
    uint8_t pick[PREF_ROOM]; // Hányadik választás él
    uint8_t place[PREF_PLACES];   // PUT_
    uint8_t tips;                 // Melyik tanácsot látta már, lásd tips.h
    uint8_t spare[9];
} Prefs;

extern Prefs prefs_mine;

int prefs_pick(PrefId id);           // Érvényes választás, 0 az alap
void prefs_next(PrefId id, int step); // A következő vagy az előző választás
void prefs_keep(PrefId id); // A címképernyőn állította: a betöltés ne írja felül
const char *prefs_name(PrefId id);
const char *prefs_value(PrefId id);
const char *prefs_hint(PrefId id);
void prefs_load(const Prefs *saved); // A címképernyőn átállított zene és kamera marad
void prefs_reset(void);

int prefs_pace(void);  // Százalék, 85-100
int prefs_foes(void);  // Az ellenfelek életének és ütésének százaléka
int prefs_rovers(void); // ROVERS_, lásd rovers.h
int prefs_music(void); // 0-3

int prefs_place(int place);          // PUT_, az alapállás feloldva
void prefs_put(int place, int what);

#endif
