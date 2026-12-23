// Útjelzők az útkereszteződésekben: a két legközelebbi település felé mutatnak.

#ifndef SIGNS_H
#define SIGNS_H

#include <stdbool.h>
#include <stdint.h>

void signs_draw(int x, int z, bool simple); // A tábla mezője, már oda tolt mátrixszal
const char *signs_read(int32_t x, int32_t z); // Aki előtte áll, annak a szövege, vagy NULL

#endif
