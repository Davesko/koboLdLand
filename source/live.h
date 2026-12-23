// A világ élő része: ami a csarnokokban, a mezőn és a kocsmában éppen történik.
// A gazda számolja, külön csomagrészben utazik (wire.c), abból rajzol mindenki.

#ifndef LIVE_H
#define LIVE_H

#include "events.h"
#include "grades.h"
#include "powers.h"
#include "tame.h"
#include "tavern.h"
#include "tricks.h"

typedef struct
{
    Zone zones[ZONES];
    TrickView trick;
    GradeView grade;
    TameView tame;
    HappenView happen;
    TavernView tavern;
} LiveView;

#endif
