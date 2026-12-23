// Karakterkészítő: kaszt és fegyver, utána a kobold külseje hat lapon.

#ifndef ARENA_CREATOR_H
#define ARENA_CREATOR_H

#include "input.h"
#include "net_party.h"

void creator_open(void);                     // Új kobold, elölről
void creator_restyle(const KoboldLook *look); // Csak a külső, egy meglévőé
bool creator_restyling(void);
bool creator_first(void);                    // Innen a B már kilép
bool arena_creator_update(const Input *input); // Igaz, ha kész
void arena_preview(void);
PlayerPacket selection(void);                // Kaszt és fegyver
const KoboldLook *creator_look(void);
bool creator_close_up(void);                 // Az arcát alakítja: közelebb a kamera

#endif
