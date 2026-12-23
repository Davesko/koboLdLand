// A résztájak saját fajai, amelyek nem négylábúak: béka, ócskavas, madárijesztő,
// koromgombóc és a többi képtelenség. Csak az alakjuk; a fauna.c hívja.

#ifndef CRITTERS_H
#define CRITTERS_H

#include <stdbool.h>

int critter_height(int kind); // Az életcsíkja magassága, 0: nem ide tartozik
void critter_draw(int kind, bool warning, int frame);

#endif
