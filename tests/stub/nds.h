// Pótlék a libnds helyett, hogy a town modul logikája a saját gépen is futhasson.
// Csak a dialog_test használja, rajzolni nem tud.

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

#endif
