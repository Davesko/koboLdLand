// Hol lehet megállni: fél mezős rács a kobold körül, a tárgyakból és a meredekből.
// Világdarabonként egyszer számolja ki, utána egy bit, így az útkeresés olcsó.

#ifndef FOOTING_H
#define FOOTING_H

#include <stdbool.h>
#include <stdint.h>

void footing_reset(void); // Megváltozott a világ
// Képkockánként legfeljebb egy darabot számol ki előre a hely körül.
void footing_update(int32_t x, int32_t z);
bool footing_steep(int hx, int hz); // Csak meredek, lefelé át lehet csúszni rajta
bool footing_open(int half_x, int half_z);          // Fél mezőben
bool footing_clear(int32_t ax, int32_t az, int32_t bx, int32_t bz); // Egyenesen végig lehet-e futni
bool footing_ready(int32_t x, int32_t z);           // A hely környéke már be van töltve
bool footing_gather(int hx, int hz, int side); // Hívásonként egy hiányzó darabot tölt ki. Igaz: a négyzet készen áll

#endif
