// A világ élő része: ami a csarnokokban, a mezőn és a kocsmában éppen történik.
// A gazda számolja, külön csomagrészben utazik (wire.c), abból rajzol mindenki.

#ifndef LIVE_H
#define LIVE_H

#include "camps.h"
#include "delve.h"
#include "events.h"
#include "grades.h"
#include "grudge.h"
#include "mafia.h"
#include "net.h"
#include "powers.h"
#include "rovers.h"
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
    MafiaView mafia;
    uint8_t pals[NET_MAX_PLAYERS]; // A társak élete, lásd pals.h
    uint8_t pace; // A játék üteme százalékban, a gazda beállítása
    uint8_t air;  // Napszak és eső, lásd air.h
    uint8_t aura[(MOB_COUNT + 1) / 2]; // Melyik szörnyön milyen elem van, négy-négy biten
    Grudge grudges[NET_MAX_PLAYERS];
    DelveView delve;
    RoverView rovers[ROVER_SLOTS]; // Vándorló kalandorok, lásd rovers.h
} LiveView;

#endif
