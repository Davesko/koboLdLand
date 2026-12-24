// Karakterkészítő: elöl a nép, a kaszt és a fegyver, utána a kobold külseje hat lapon.

#ifndef ARENA_CREATOR_H
#define ARENA_CREATOR_H

#include "input.h"
#include "kobold.h"
#include "net_party.h"

void creator_open(void);                     // Új kobold, elölről
void creator_restyle(const KoboldLook *look); // Egy meglévő népe és külseje
bool creator_restyling(void);
bool creator_left(const Input *input);       // Az első lapról visszalépett
bool arena_creator_update(const Input *input); // Igaz, ha kész
void arena_preview(void);
PlayerPacket selection(void);                // Kaszt és fegyver
const KoboldLook *creator_look(void);
void creator_mood(KoboldPose *pose);         // Akit most választottak ki, eltáncolja a népe táncát
bool creator_close_up(void);                 // Az arcát alakítja: közelebb a kamera

#endif
