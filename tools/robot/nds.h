// Az előnézet pótléka mellé az, ami csak a teljes játéknak kell. Lásd robot.c.

#ifndef ROBOT_NDS_H
#define ROBOT_NDS_H

#include "../preview/nds.h"
#undef isDSiMode
extern bool robot_dsi; // Hamis: a sima DS mód, a DSi többletmemóriája nélkül
#define isDSiMode() robot_dsi

typedef struct { uint16_t rawx, rawy, px, py; } touchPosition;
void scanKeys(void);
uint32_t keysHeld(void);
uint32_t keysDown(void);
void touchRead(touchPosition *out);

#define IRQ_VBLANK 1
void cothread_yield_irq(int irq);
void robot_line(void);

#define glFogShift(x) ((void)(x))
#define glFogOffset(x) ((void)(x))
#define glFogDensity(i, x) ((void)(i), (void)(x))
#define glFogColor(r, g, b, a) ((void)(r), (void)(g), (void)(b), (void)(a))
#define glClearColor(r, g, b, a) ((void)(r), (void)(g), (void)(b), (void)(a))

#endif
