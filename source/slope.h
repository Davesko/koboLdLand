// A meredek hegyoldal: felfelé nem enged, és visszacsúszik róla a kobold. Az utak és
// az ösvények lankásak, azokon vezet fel az út. Ugrással sem lehet kijátszani.
// Csak abból a gödörből enged ki, amelyikből nincs más út (baked_pit).

#ifndef SLOPE_H
#define SLOPE_H

#include <stdbool.h>
#include <stdint.h>

// A lépés után hívandó, még a magasság beállítása előtt. from: ahonnan lépett, y: a
// talpa. Igaz, ha csúszik.
bool slope_steep(int32_t x, int32_t z); // Túl meredek, hogy felmenjen rajta
bool slope_hold(int32_t *x, int32_t *z, int32_t from_x, int32_t from_z, int32_t y);

#endif
