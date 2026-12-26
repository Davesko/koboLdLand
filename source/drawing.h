// A content/ kézzel rajzolt térképe a saját, eredeti rácsán: 8x8 mezős darabok és
// több darabos helyek. A plan rakja szét belőlük az új földrészeket. A 64. darabsortól
// a szobák jönnek. A dungeonök rajza a delve_plan.c-ben van.

#ifndef DRAWING_H
#define DRAWING_H

#include "regions.h"
#include "world.h"

enum { DRAWING_W = 80, DRAWING_D = 64 };
#define DRAWING_ROWS ((HALL_TOP - OUTDOOR_DEPTH + DRAWING_D * 8) / 8)

typedef struct
{
    char letter;
    const char *name;
    uint8_t ground;
    uint8_t hills;
    char rows[CHUNK_CELLS][CHUNK_CELLS + 1];
} Piece;

void drawing_init(void);
bool drawing_place(int cx, int cz); // Több darabos hely része
const Piece *drawing_piece(int cx, int cz);
const Piece *drawing_named(char letter, bool south);
char drawing_letter(int x, int z);
GroundId drawing_ground(char letter, GroundId base, bool road); // A road igaz, ha út fut el mellette
PropId drawing_prop(char letter);

#endif
