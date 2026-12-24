// A vállalt munkák a játékos gépén: a fogadók megbízásai és a Munkáim lista. A családoknak
// végzett munkát is ez követi, de azokat a mafia_ui adja és zárja le.

#ifndef JOBS_UI_H
#define JOBS_UI_H

#include "hero.h"

void jobs_ui_update(const Hero *hero); // Képkockánként
void jobs_ui_kill(int kind);           // Legyőztünk egy szörnyet
void jobs_ui_beat(int family);         // Megvertünk egy bandát
void jobs_ui_open(void);               // A Munkáim lista
void jobs_ui_offer(const Hero *hero);  // Megbízás a fogadóban
void jobs_ui_board(void);              // Megbízás egy hirdetőtáblán
void jobs_ui_pay(int arg);             // Sorba áll a gazdához, lásd wage_arg
Rng *jobs_ui_rng(void);

#endif
