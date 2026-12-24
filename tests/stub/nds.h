// Pótlék a libnds helyett, hogy a town modul logikája a saját gépen is futhasson.
// Rajzolni nem tud.

#ifndef STUB_NDS_H
#define STUB_NDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint16_t rgb;
typedef int16_t v16;

#define RGB15(r, g, b) ((r) | (g) << 5 | (b) << 10)
#define inttot16(n) ((n) << 4)
#define glTexCoord2t16(u, v) ((void)(u), (void)(v))
#define POLY_ALPHA(n) ((n) << 16)
#define POLY_ID(n) ((n) << 24)
#define POLY_CULL_BACK 128
#define POLY_FOG 32768
#define glPolyFmt(format) ((void)(format))
#define glPushMatrix() ((void)0)
#define glPopMatrix(count) ((void)(count))
#define glRotateYi(angle) ((void)(angle))
#define sinLerp(angle) ((void)(angle), 0)
#define cosLerp(angle) ((void)(angle), 0)

#define BIT(n) (1u << (n))
static inline int enterCriticalSection(void) { return 0; }
static inline void leaveCriticalSection(int old) { (void)old; }

enum
{
    KEY_A = 1, KEY_B = 2, KEY_SELECT = 4, KEY_START = 8, KEY_RIGHT = 16, KEY_LEFT = 32, KEY_UP = 64, KEY_DOWN = 128,
    KEY_R = 256, KEY_L = 512, KEY_X = 1024, KEY_Y = 2048, KEY_TOUCH = 4096
};

// A párbeszédek szövege csak DSi módban olvasható (talk.c).
#ifndef isDSiMode
#define isDSiMode() 1
#endif

#endif
