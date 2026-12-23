// Az ellenfelek saját fogásai: ugrás, vonyítás, páncél, lopás, robbanás.
// A gazda számolja. A csomagban a warning és a span elég hozzá, ezért a
// kérdő függvényeket a kliens rajzolója is használja.

#ifndef FEATS_H
#define FEATS_H

#include <stdbool.h>
#include <stdint.h>

#include "net_party.h"

#define LEAP_SPAN  46
#define LEAP_RANGE 64 // Négy mezőről már elugrik
#define HOWL_SPAN  90 // Csak vonyításnál ennyi, ebből tudja a rajzoló
#define SHELL_SPAN 70 // Ennyi idő van a páncélos mögé kerülni
#define FUSE_SPAN  55
#define BLINK_REST 360

bool feat_leaps(int kind);   // Oda ugrik, ahol a célpont az előjelkor állt
bool feat_howls(int kind);   // Félholtan egyszer társat hív
bool feat_shelled(int kind); // Elölről kemény, és ütés közben nem fordul
bool feat_flees(int kind);   // Nem támad, menekül
bool feat_howling(const ArenaMob *mob);
int feat_radius(const ArenaMob *mob); // Ekkora körben talál a most jelzett ütése

// Az üldözés közben, mielőtt rendesen ütne. Igaz, ha most ő dönt.
bool feat_hunt(NetParty *party, int mob, int target, int distance2);
void feat_windup(NetParty *party, int mob, int target); // Elindul egy ütés
bool feat_finish(NetParty *party, int mob); // Lejárt az előjel. Igaz: nem ütés volt
void feat_hit(NetParty *party, int mob, int player); // Eltalálta a játékost
int feat_guard(NetParty *party, int player, int mob); // A kapott sebzés %-a
// A pöfeteg halála előtt még felrobban. Igaz, ha ég a kanóca: nem lehet megszakítani.
bool feat_cling(NetParty *party, int mob);
bool feat_lit(const NetParty *party, int mob);
void feat_refund(NetParty *party, int mob); // Halálakor visszaadja, amit lopott

#endif
