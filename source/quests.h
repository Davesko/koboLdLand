// A küldetésnapló élete a saját gépemen: ölések, utak, gyűjtögetés, kísérés,
// védekezés, időre szállítás, és a közeli társakkal közös haladás. A szabályok:
// journal.h. A gazda csak a jutalmat adja (prizes.h) és a támadókat (waves.h).

#ifndef QUESTS_H
#define QUESTS_H

#include "camera.h"
#include "hero.h"
#include "journal.h"

#define QUEST_REACH FX(2.4) // A küldetés helyének fényköre: ezen belül az övé az A gomb
#define CAST_RANGE 200 // Ennyin belül kell ellenfél, hogy a képesség számítson
void quests_reset(void);
void quests_fought(int event); // EVENT_ a net_party.h-ból
void quests_kill(int kind); // Az én vagy egy közeli társ ölése
void quests_note(int kind); // Q_EVENT, Q_CAST, Q_COMBO, Q_DODGE, Q_BREAK
void quests_update(Hero *hero); // Képkockánként, a gazda csomagja után
// Az A gomb: felveszi a holmit, elindítja a védekezést vagy az idézést. Igaz, ha az övé volt.
bool quests_input(const Hero *hero, const Input *input);
const char *quests_hint(const Hero *hero); // Az A gomb felirata, vagy NULL
void quests_draw(const Hero *hero, int frame);
// Aki rám támad vagy túl közel van. Ilyenkor az A üt, és semmi nem kezdődik el.
bool quests_threat(const Hero *hero);
// Ahol a feladat tárgya áll: munkahely, védeni való, hívóhely, a következő nyom, a kíséret célja.
bool quests_place(int slot, int32_t *x, int32_t *z);
bool quests_astray(int slot, int x, int z); // Védekezés közben elsodródott: a következő hullám megvárja, míg visszaér
int quests_item(int slot, int k, int32_t *x, int32_t *z); // A k. szétszórt holmi: 1 ott van, 0 felvették, -1 nincs több
int quests_hall(int x, int z); // Hányadik dungeon ez a mező, 1-től. 0: egyik sem
bool quests_inside(const Quest *q, int x, int z); // Abban a dungeonben vagyok, ahová a küldetés szól

int quests_take(int id);             // Az új helye a naplóban, vagy -1
void quests_reward(const Quest *q, char *out, int size); // A jutalom egy sorban
bool quests_claim(int slot, int pick); // Hamis: most nem lehet
void quests_solve(int slot);         // Sikerült a kisjátéka
bool quests_away(const char *name);  // Ezt a lakót épp kísérem: nincs a helyén

// A tetem, amin még dolga van. Hamis: nincs.
typedef struct { int slot, kind; int32_t x, z; } QuestBody;
bool quests_body(QuestBody *out);
// Hova vezet: a lakóhoz nem, azt a town_goal tudja. Hamis, ha nincs helye.
bool quests_goal(int slot, int *x, int *z);

int quests_shared(void);             // Egy közeli társ küldetése, amit én is elvállalhatok, vagy 0
const char *quests_share_hint(void); // A szalag szövege, vagy NULL

#endif
