// Az ellenfelek saját fogásai: ugrás, vonyítás, páncél, lopás, robbanás.
// A gazda számolja. A csomagban a warning és a span elég hozzá, ezért a
// kérdő függvényeket a kliens rajzolója is használja.

#ifndef TRICKS_H
#define TRICKS_H

#include <stdbool.h>
#include <stdint.h>

#include "net_party.h"

#define LEAP_SPAN  46
#define LEAP_RANGE 64 // Négy mezőről már elugrik
#define HOWL_SPAN  90 // Csak vonyításnál ennyi, ebből tudja a rajzoló
#define SHELL_SPAN 70 // Ennyi idő van a páncélos mögé kerülni
#define FUSE_SPAN  55
#define BLINK_REST 360

bool trick_leaps(int kind);   // Oda ugrik, ahol a célpont az előjelkor állt
bool trick_howls(int kind);   // Félholtan egyszer társat hív
bool trick_shelled(int kind); // Elölről kemény, és ütés közben nem fordul
bool trick_flees(int kind);   // Nem támad, menekül
bool trick_howling(const ArenaMob *mob);
int trick_radius(const ArenaMob *mob); // Ekkora körben talál a most jelzett ütése

// Az üldözés közben, mielőtt rendesen ütne. Igaz, ha most ő dönt.
bool trick_hunt(NetParty *party, int mob, int target, int distance2);
void trick_windup(NetParty *party, int mob, int target); // Elindul egy ütés
bool trick_finish(NetParty *party, int mob); // Lejárt az előjel. Igaz: nem ütés volt
void trick_hit(NetParty *party, int mob, int player); // Eltalálta a játékost
int trick_guard(NetParty *party, int player, int mob); // A kapott sebzés %-a
// A pöfeteg halála előtt még felrobban. Igaz, ha ég a kanóca: nem lehet megszakítani.
bool trick_cling(NetParty *party, int mob);
bool trick_lit(const NetParty *party, int mob);
void trick_refund(NetParty *party, int mob); // Halálakor visszaadja, amit lopott

#endif
