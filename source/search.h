// Tetemek átkutatása és a küldetések kisjátékai, a gazda oldalán. A kisjáték a
// játékos saját gépén fut (quest_game.c), a gazda csak azt nézi, járt-e neki.

#ifndef SEARCH_H
#define SEARCH_H

#include "net_party.h"

#define SEARCH_BODY  255 // A SEARCH arg mezője: a saját tetem
#define SEARCH_PASS  40  // Ennyi ponttól sikerült
#define SEARCH_GREAT 80  // Elitnél ettől jár a ráadás
#define SEARCH_RANGE 56
#define BODY_FRAMES  (150 * 60)

int search_game(int kind); // Milyen kisjáték illik ehhez az ellenfélhez: TASK_
// A küldetésszál, amelyik ezt a tetemet várja, vagy -1.
int search_line(const Journal *journal, int kind);
void search_leave_body(NetParty *party, int i, const ArenaMob *mob);
bool search_act(NetParty *party, int i); // Igaz, ha az ő művelete volt
void search_tick(NetParty *party);

#endif
