// A városok nagy épületei, a sötét tájak és a szobák berendezése.
// A world_draw hívja, már a tárgy helyére tolt mátrixszal.

#ifndef LANDMARKS_H
#define LANDMARKS_H

#include "world.h"

// Hamis, ha a tárgyat nem ez a modul rajzolja.
bool landmark_draw(PropId prop, int x, int z, int seed, int frame, bool simple); // simple: messze van

// A Lánghajlék olyan nagy, hogy ennél messzebbről az égbolt modul rajzolja, a
// látóhatárhoz kicsinyítve.
#define CATHEDRAL_NEAR FX(20)

#endif
