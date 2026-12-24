// Utak, ösvények és folyók: kanyargó görbék a tervrajz síkján. A rajz betűi csak
// azt mondják meg, melyik darabok között van összeköttetés.

#ifndef WAYS_H
#define WAYS_H

#include <stdint.h>

typedef enum { WAY_ROAD, WAY_TRAIL, WAY_RIVER, WAY_KINDS } WayKind;

typedef struct
{
    int far[WAY_KINDS];   // Távolság a közepétől, 1/256 világmező. Messze: WAY_FAR
    int width[WAY_KINDS]; // A legközelebbi szakasz fél szélessége, ugyanígy
    int32_t rise;         // Az ösvény magassága a táj fölött, 20.12
} WayNear;
#define WAY_FAR (24 * 256)

// A place a kézi rajz egy pontjának (tervrajz, 1/256 mező) helyét adja a síkon.
void ways_init(void (*place)(int cx, int cz, int u, int v, int *su, int *sv));
void ways_near(int u, int v, WayNear *out);

// Az utak és ösvények kiegyenlített magassága a közelben, 20.12. Visszaadja, mennyire
// messze van az útpálya széle, 1/256 világmező; WAY_FAR: nincs ilyen út a közelben.
int ways_level(int u, int v, int32_t *level);

// A make bake számolja ki a magasságokat (tools/lay.c): addig a táj lejtőin futnak.
typedef struct { int u0, v0, u1, v1; int width; WayKind kind; } WayPiece; // A sík 1/256 mezőin, width: fél szélesség, 1/256 világmező
int ways_count(void);
WayPiece ways_piece(int i);
void ways_use(const uint8_t (*levels)[2], int count);

#endif
