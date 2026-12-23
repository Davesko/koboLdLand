// Éneklés a Bányarémnek: a harmadik szakaszában az alsó képernyőn ütemre kell
// koppintani. Amíg jól megy, lassabb. Ha elrontod, elszégyelli magát és
// megvadul. Önként vállalt: ének nélkül is legyőzhető. A saját gép pontoz, a
// gazda csak a WORK_SING és a WORK_SING_BAD állapotot látja.

#ifndef SING_H
#define SING_H

#include <stdbool.h>

#include "boss.h"

#define SING_BEAT   36 // Képkocka két ütem között
#define SING_WINDOW 8  // Ennyit tévedhet a koppintás
#define SING_LEAD   72 // Ennyi idő van az első ütemig
#define SING_FAULTS 3  // Ennyi hibánál vége. Négy jó ütem egyet elfelejtet

void sing_update(const BossView *boss, bool near); // near: élek, és ott vagyok a harcban
bool sing_offered(void); // Most el lehet kezdeni
void sing_start(void);
bool sing_shown(void);
bool sing_close(void);   // Igaz, ha épp énekelt. Abbahagyni szabad
void sing_tap(void);
int sing_work(void);     // WORK_SING, WORK_SING_BAD vagy WORK_NONE
bool sing_note(int beat); // Van-e ezen az ütemen hang, vagy szünet
int sing_clock(void);
int sing_faults(void);
void sing_draw(void);    // sing_draw.c

#endif
