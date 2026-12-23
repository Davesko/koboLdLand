// Karakternevek: legfeljebb nyolc betű, betűnként egy bájt, hogy a csomagban is
// elférjen. 128-tól az ékezetes betűk, a betűkészlet sorrendjében.

#ifndef NAMES_H
#define NAMES_H

#include <stdbool.h>

#include "rng.h"

#define NAME_LEN  8
#define NAME_TEXT (2 * NAME_LEN + 1) // UTF-8 szövegként

void name_text(const char name[NAME_LEN], char out[NAME_TEXT]);
void name_from(const char *text, char name[NAME_LEN]); // UTF-8-ból
char name_upper(char letter);
bool name_same(const char a[NAME_LEN], const char b[NAME_LEN]); // Kis- és nagybetű mindegy
void name_random(Rng *rng, char name[NAME_LEN]);

#endif
