// Közös küldetés: ami az egyiknek sikerül, az a közeli társának is, ha ugyanott tart.
// Csak a gazda futtatja.

#ifndef PARTY_QUEST_H
#define PARTY_QUEST_H

#include "net_party.h"

#define QUEST_RANGE 400 // Ennyin belül közös a haladás, ahogy az ölés is

bool quest_near(const NetParty *p, int i, int k);      // A két játékos együtt van
void quest_visit(NetParty *p, int i, int mates);       // Hol áll: a helyhez kötött feladatok
void quest_solved(NetParty *p, int i, int line);       // Sikerült a kisjátéka
void quest_helpers(NetParty *p, int i, int stage);     // Leadta a főszál stage. feladatát: jár a segítőinek is
bool quest_behind(const NetParty *p, int i);           // Van nála nagyobb szintű társ

#endif
