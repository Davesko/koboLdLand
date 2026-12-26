// A kerek térkép alapja: a játékos körüli föld, amerre a kamera néz, az van fent.
//
// Az alap északnak állva készül el, és csak akkor újra, ha a játékos eltávolodott
// a közepétől. Az alsó képernyő egy külön rétegére kerül, amit a videochip forgat és
// tol minden képkockában, a processzor nélkül. A felület rajza e fölött van, és ahol
// a színe 0 (a korongban), ott látszik át. A jelek: map_pins.h.

#ifndef MINIMAP_H
#define MINIMAP_H

#include "regions.h"
#include "world.h"

#define MAP_X       128 // A korong közepe
#define MAP_Y       74
#define MAP_RADIUS  51
#define CELL_PIXELS 4   // Egy mező a térképen

void minimap_init(void); // Az ui_init után
int minimap_prop_color(PropId prop); // Felülről. Negatív: nem látszik a térképen.
int minimap_ground_color(GroundId ground);

// Hol áll a játékos (20.12), és merre néz a kamera. Igaz, ha az alap új rajzra vár.
// built: épített hely, ott a tárgyak alaprajza látszik jelek helyett.
bool minimap_look(int32_t x, int32_t z, int16_t yaw, bool built);
bool minimap_step(void);    // Az alap következő része. Hamis, ha már kész volt.
void minimap_forget(void);  // Új rajz kell, mert más látszik rajta
void minimap_show(void);    // Ebben a képben látszik
void minimap_commit(void);  // Képváltáskor: beállítja a réteget, vagy elrejti, ha nem volt show
int16_t minimap_yaw(void);  // Amerre a térkép teteje mutat: a kamera iránya

void minimap_point(int32_t x, int32_t z, int *dx, int *dy); // Világból képpont a középtől
void minimap_world(int dx, int dy, int32_t *x, int32_t *z); // És vissza

static inline bool on_map(int dx, int dy)
{
    return dx * dx + dy * dy <= MAP_RADIUS * MAP_RADIUS;
}

#endif
