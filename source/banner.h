// Nagy felirat a felső képernyőn: melyik vidékre léptél.

#ifndef BANNER_H
#define BANNER_H

#include <stdint.h>

void banner_show(const char *title, const char *under); // under lehet NULL
void banner_place(int32_t x, int32_t z); // Hol jár a játékos: új résztájnál kiírja
void banner_bark(const char *who, const char *text); // Egy boss beszól: kisebb betűk, két sor
void banner_update(void);
void banner_hide(void);

#endif
