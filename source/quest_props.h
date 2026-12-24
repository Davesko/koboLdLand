// A küldetések helyein álló tárgyak: kád, dob, széf, oltár, gong. A modellek adatok
// (quest_props.twl.c), a DSi többletmemóriájában vannak, DS módban egy láda áll helyettük.
// A THING_ lista a journal.h-ban van, a küldetések a PROP(fajta, név) jellel választanak.

#ifndef QUEST_PROPS_H
#define QUEST_PROPS_H

#include <stdbool.h>
#include <stdint.h>

int32_t quest_prop_height(int prop);  // Eddig ér, e fölé kerül a jele
int32_t quest_prop_body(int prop);    // Ekkora körben tömör, 0: át lehet rajta sétálni
void quest_prop_draw(int prop, int32_t x, int32_t y, int32_t z, int16_t yaw, int frame);

// Csak DSi módban szabad hívni, lásd quest_props.c.
int prop_model_height(int prop);
int prop_model_quads(int prop);
void prop_model_draw(int prop, int32_t x, int32_t y, int32_t z, int frame); // A tárgy saját terében

#endif
