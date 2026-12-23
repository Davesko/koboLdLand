// A kisjátékok közös rajzeszközei és a felső képernyővel közös kis képek.

#ifndef QUEST_INK_H
#define QUEST_INK_H

#include <stdbool.h>
#include <stdint.h>

#include "ui.h"

#define TOP    24  // A játéktér a cím és a súgósor közt
#define BOTTOM 162

#define SHADE(ramp, shade) UI_RAMP(RAMP_##ramp, shade)
#define INKS(i) UI_RAMP(RAMP_FREE, i)

// 8x8-as képek, soronként egy bájt, a felső bit a bal szélső pont.
enum
{
    // Tárgyak: lámpás keresés és főzés
    PIC_KEY, PIC_PAPER, PIC_BOTTLE, PIC_BOOT, PIC_BONE, PIC_LEAF, PIC_SHROOM, PIC_CUP,
    PIC_THINGS,
    // Arcok: négy-négy szem, bajusz és fejfedő
    PIC_EYES = PIC_THINGS, PIC_LIPS = PIC_EYES + 4, PIC_HATS = PIC_LIPS + 4, PIC_COUNT = PIC_HATS + 4
};
extern const uint8_t quest_icons[PIC_COUNT][8];

static inline bool within(int x, int y, int a, int b, int r) { return (x - a) * (x - a) + (y - b) * (y - b) <= r * r; }

void disc(int cx, int cy, int r, int color);
void bar(int x0, int y0, int x1, int y1, int r, int color);
void icon(int kind, int cx, int cy, int scale, int color);

#define PICTURES 3
#define PICTURE_SIDE 12
// Az emlékek képe: 12x12 kocka, a story_colors sorszámaival.
int picture_at(int picture, int x, int y);

#endif
