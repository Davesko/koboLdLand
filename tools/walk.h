// Hova lehet gyalog eljutni. Csak a saját gépen fut: a make bake és a walk_test használja.

#ifndef WALK_H
#define WALK_H

#include <stdbool.h>

#include "baked.h"

// A főváros teréről indulva bejárja az egész világot, a játék ütközésével és lejtőivel.
// A world_init után kell. Pár másodperc.
// Ha marad gödör, ahonnan nincs kiút, a pits végéhez írja, és újra bejárja a világot,
// amíg van ilyen. Visszaadja, hányat talált. pits: PIT_MAX elem, a végén üresek.
// real: a rács után az igazi mozgással is keres csapdát, lásd escape.h. Ez fél perc.
int walk_init(Pit *pits, bool real);
bool walk_reach(int x, int z); // Mezőben: oda is és onnan vissza is van út, repülés nélkül
// Mi érhető el x, z-ből a környéken (AROUND mezőig) oda-vissza, csúszás és ugrás nélkül.
// A walk_steps a legutóbbi walk_around óta méri az utat fél mezőben, -1: nem vezet oda.
void walk_around(int x, int z);
int walk_steps(int x, int z);
bool walk_ledge(int x, int z, int reach); // Van-e ennyi mezőn belül meredek, amin lecsúszhat
// A nagytérkép mezői közt hol lehet átmenni: ami nem kerül BLOCKED alá, annak minden szabad
// szomszédja oda-vissza elérhető, ugrás és meredek nélkül, kivéve a tears párjait. Az útkereső (route.c) erre épít.
void walk_globe(uint8_t globe[GLOBE_D][GLOBE_W], uint32_t tears[TEAR_MAX]);

// Egy cél (tábor, küldetéshely, fogadó) mellől kizárja azokat a mezőket, ahonnan nem lehet
// odasétálni: a szikla vagy a part alól ne induljon felé út. A walk_globe után hívandó.
// Hamis, ha a közelből sehonnan sem.
bool walk_goal(uint8_t globe[GLOBE_D][GLOBE_W], int x, int z);
// Hány mező érhető el x, z-ből úszva, gyalog és kapukon, vagy 0, ha a tx, tz cél nincs köztük.
// A zárt fennsíkokról a lecsúszós kijárat, a baked.h drops tömbjébe. x, z: a világ többi része.
void walk_drops(uint8_t globe[GLOBE_D][GLOBE_W], const uint32_t *tears, uint32_t drops[DROP_MAX][2], int x, int z);
int walk_shortcuts(uint8_t globe[GLOBE_D][GLOBE_W], uint32_t drops[DROP_MAX][2]); // Egyirányú rövidítések a drops végére
int walk_linked(uint8_t globe[GLOBE_D][GLOBE_W], const uint32_t *tears, int x, int z, int tx, int tz);

#endif
