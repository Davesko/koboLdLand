// Betöltőképernyő induláskor. Mindig látszik, melyik lépésnél tart a játék, így
// egy elakadás helye is leolvasható róla.

#ifndef BOOT_H
#define BOOT_H

void boot_step(const char *what);  // Új lépés kezdődik
void boot_percent(int percent);    // Az aktuális lépés állása, 0-100

#endif
