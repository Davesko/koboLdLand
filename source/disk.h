// Az SD-kártya megnyitása. Csak ez a modul ismeri a kártya helyét, a mentés
// (save.h) már sima fájlokkal dolgozik.

#ifndef DISK_H
#define DISK_H

#include <stdbool.h>

bool disk_open(void); // Induláskor egyszer. Hamis: nincs kártya, nincs mentés

#endif
