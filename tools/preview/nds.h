// A libnds rajzoló része a saját gépen: szoftveres 3D és egy alsó képernyő.
// Csak a képernyőképekhez kell, lásd preview.py. A játék ezt nem használja.

#ifndef PREVIEW_NDS_H
#define PREVIEW_NDS_H
#define ITCM_CODE

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef uint16_t rgb;
typedef int16_t v16;
typedef int16_t t16;
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;

#define ALIGN(n) __attribute__((aligned(n)))
#define BIT(n) (1u << (n))
#define RGB15(r, g, b) ((r) | (g) << 5 | (b) << 10)
#define inttot16(n) ((n) << 4)
#define POLY_ALPHA(n) ((n) << 16)
#define POLY_ID(n) ((n) << 24)
#define POLY_CULL_BACK 128
#define POLY_CULL_NONE 192
#define POLY_FOG 32768
#define TEXGEN_TEXCOORD 0
#define GL_TEXTURE_COLOR0_TRANSPARENT 0
#define degreesToAngle(d) ((d) * 32768 / 360)

enum { GL_TEXTURE_2D, GL_BLEND = 0, GL_ANTIALIAS = 0, GL_FOG = 0, GL_QUADS = 1, GL_TRIANGLES = 5, GL_QUAD_STRIP = 6, GL_TEXTURE = 2, GL_PROJECTION = 3, GL_MODELVIEW = 4,
       GL_RGB16 = 3, GL_RGB256 = 4 };

extern int preview_polygons, preview_corners; // Ennyi lap és csúcs ment ki, a háttal állók nélkül
void preview_clear(int w, int h, uint32_t color);
void preview_save(const char *path);
const uint8_t *preview_pixels(void);
void preview_save_sub(const char *path);

#define isDSiMode() 1
#define glInit() ((void)0)
#define GL_WBUFFERING 0
#define GL_ZBUFFERING 2
#define glFlush(x) ((void)(x))
#define glEnable(x) ((void)(x))
#define glDisable(x) ((void)(x))
#define glClearPolyID(x) ((void)0)
#define glClearDepth(x) ((void)0)
#define glClearFogEnable(x) ((void)0)
#define glViewport(a, b, c, d) ((void)0)
#define vramSetBankA(x) ((void)0)
#define vramSetBankB(x) ((void)0)
#define vramSetBankC(x) ((void)0)
#define glLockVRAMBank(x) ((void)0)
#define glUnlockVRAMBank(x) ((void)0)
#define vramSetBankF(x) ((void)0)
void glPolyFmt(uint32_t format);
void glMatrixMode(int mode);
void glLoadIdentity(void);
void glPushMatrix(void);
void glPopMatrix(int count);
void glTranslatef32(int x, int y, int z);
void glScalef32(int x, int y, int z);
void glRotateXi(int angle);
void glRotateYi(int angle);
void glRotateZi(int angle);
void glOrthof32(int left, int right, int bottom, int top, int near, int far);
void gluPerspectivef32(int fovy, int aspect, int near, int far);
void gluLookAtf32(int ex, int ey, int ez, int x, int y, int z, int ux, int uy, int uz);
void glGenTextures(int n, int *names);
void glDeleteTextures(int n, int *names);
int glBindTexture(int target, int name);
int glTexImageNtr2D(int type, int w, int h, int param, const void *data, const void *ext);
int glColorTableNtr(size_t count, const void *table);
int glAssignColorTable(int target, int name);
void glBegin(int mode);
void glEnd(void);
void glColor(rgb color);
void glTexCoord2t16(t16 u, t16 v);
void glVertex3v16(v16 x, v16 y, v16 z);
void glCallList(const void *list); // A csomagolt parancsokat visszafejti
int sinLerp(int angle);
int cosLerp(int angle);

extern uint16_t BG_PALETTE_SUB[256];
extern uint16_t preview_sub[256 * 256 / 2];
#define videoSetModeSub(x) ((void)0)
#define bgInitSub(a, b, c, d, e) 0
// A kerek térkép forgatható rétege a felület alatt, és a jelek sprite-jai
extern uint16_t SPRITE_PALETTE_SUB[256];
extern uint16_t preview_sheet[256 * 256 / 2], SPRITE_GFX_SUB[16 * 1024 / 2];
#define bgInitHiddenSub(a, b, c, d, e) 2
#define bgWrapOn(x) ((void)0)
void bgSetAffineMatrixScroll(int id, int hdx, int vdx, int hdy, int vdy, int x, int y);
#define vramSetBankI(x) ((void)0)
extern int oamSub;
enum { SpriteSize_16x16 = 16, SpriteSize_32x32 = 32 };
#define oamInit(a, b, c) ((void)0)
#define oamUpdate(a) ((void)(a))
void oamSet(int *oam, int id, int x, int y, int priority, int alpha, int size, int format, const void *gfx, int affine,
            bool twice, bool hide, bool hflip, bool vflip, bool mosaic);
void oamClear(int *oam, int start, int count);
#define SpriteColorFormat_256Color 1
extern uint16_t BG_PALETTE[256];
extern uint16_t preview_main[64 * 1024 / 2]; // A 2 KB-os helyek: térkép, a 16 KB-tól a csempék
#define bgInit(a, b, c, d, e) 1
#define bgGetGfxPtr(x) ((x) == 1 ? preview_main + 8192 : (x) == 2 ? preview_sheet : preview_sub)
#define bgGetMapPtr(x) (preview_main)
#define bgSetPriority(a, b) ((void)0)
extern int preview_banner, preview_disc;
#define bgShow(x) (*((x) == 2 ? &preview_disc : &preview_banner) = 1)
#define bgHide(x) (*((x) == 2 ? &preview_disc : &preview_banner) = 0)
#define vramSetBankE(x) ((void)0)
#define DC_FlushRange(a, b) ((void)0)
#define dmaCopy(from, to, size) memcpy(to, from, size)
static inline int enterCriticalSection(void) { return 0; }
static inline void leaveCriticalSection(int old) { (void)old; }

enum
{
    KEY_A = 1, KEY_B = 2, KEY_SELECT = 4, KEY_START = 8, KEY_RIGHT = 16, KEY_LEFT = 32, KEY_UP = 64, KEY_DOWN = 128,
    KEY_R = 256, KEY_L = 512, KEY_X = 1024, KEY_Y = 2048, KEY_TOUCH = 4096
};

#endif
