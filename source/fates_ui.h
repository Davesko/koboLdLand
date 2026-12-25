// A döntések ablakai: a kérdés leadáskor, a következmény később, és a Döntéseim lap.

#ifndef FATES_UI_H
#define FATES_UI_H

#include "hero.h"

void fates_ui_claimed(int quest);         // Leadta: ha döntés jár hozzá, megkérdezi
void fates_ui_update(Hero *hero);         // Képkockánként: ha ráér, jön a következmény
void fates_ui_open(void);                 // A Döntéseim lap a Naplóból
void fates_ui_row(char *out, int size);   // A Napló sorának szövege

#endif
