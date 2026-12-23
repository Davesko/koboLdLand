// Kész parancslisták a rajzolónak. Ami nem mozog, azt elég egyszer kiszámolni:
// a list_begin és a list_end közt kiadott rajzparancsok a tárba kerülnek, és
// onnan a DMA viszi ki őket. A tár körkörös, a régen készült listák elvesznek
// belőle, ezért rajzolás előtt mindig kell a list_ready.
//
// Aki rögzíthetően akar rajzolni, a gfx.h előtt írja be: #define GFX_LISTS

#ifndef LIST_H
#define LIST_H

#include <nds.h>

typedef struct
{
    uint32_t at;     // Hányadik szónál kezdődik a tár indulása óta. 0: nincs
    uint16_t quads;  // Nagyjából ennyi látható lap
    rgb light;       // Ilyen fénynél készült
} GfxList;

void list_init(void);
bool list_works(void);             // Hamis, ha nem jutott rá memória
bool list_ready(const GfxList *list);
void list_begin(void);
bool list_end(GfxList *out);       // Hamis, ha nem fért el
void list_draw(const GfxList *list);

// A rögzítés maga. A parancsok számai a hardveréi.
enum
{
    LIST_STORE = 0x13, LIST_RESTORE = 0x14, LIST_TURN = 0x1A, LIST_SCALE = 0x1B, LIST_MOVE = 0x1C,
    LIST_COLOR = 0x20, LIST_UV = 0x22, LIST_VERTEX = 0x23, LIST_FORMAT = 0x29, LIST_BEGIN = 0x40,
};
extern bool list_on;
extern uint32_t *list_to, *list_head, *list_limit;
extern int list_slot;
extern int list_level; // A mátrixverem mélysége a listán belül

// Egy szóba négy parancs fér, utánuk jönnek az adataik.
static inline void list_command(int command)
{
    if (list_slot == 32)
    {
        list_head = list_to < list_limit ? list_to++ : list_head;
        *list_head = 0;
        list_slot = 0;
    }
    *list_head |= (uint32_t)command << list_slot;
    list_slot += 8;
}

static inline void list_word(uint32_t word)
{
    if (list_to < list_limit)
        *list_to++ = word;
}

static inline void list_one(int command, uint32_t word)
{
    list_command(command);
    list_word(word);
}

static inline void list_three(int command, int x, int y, int z)
{
    list_command(command);
    list_word(x);
    list_word(y);
    list_word(z);
}

static inline void list_vertex(int x, int y, int z)
{
    list_command(LIST_VERTEX);
    list_word((uint32_t)(uint16_t)y << 16 | (uint16_t)x);
    list_word((uint16_t)z);
}

void list_turn(int axis, int angle); // 0: x, 1: y, 2: z

#ifdef GFX_LISTS
// A mátrixverem felső fele a listáké: így nem kell adat nélküli parancs.
#define LIST_STACK 20
#define glPushMatrix() (list_on ? list_one(LIST_STORE, LIST_STACK + list_level++) : (glPushMatrix)())
#define glPopMatrix(n) (list_on ? list_one(LIST_RESTORE, LIST_STACK + (list_level -= (n))) : (glPopMatrix)(n))
#define glTranslatef32(x, y, z) (list_on ? list_three(LIST_MOVE, x, y, z) : (glTranslatef32)(x, y, z))
#define glScalef32(x, y, z) (list_on ? list_three(LIST_SCALE, x, y, z) : (glScalef32)(x, y, z))
#define glRotateXi(a) (list_on ? list_turn(0, a) : (glRotateXi)(a))
#define glRotateYi(a) (list_on ? list_turn(1, a) : (glRotateYi)(a))
#define glRotateZi(a) (list_on ? list_turn(2, a) : (glRotateZi)(a))
#define glPolyFmt(f) (list_on ? list_one(LIST_FORMAT, f) : (glPolyFmt)(f))
#define glBegin(m) (list_on ? list_one(LIST_BEGIN, m) : (glBegin)(m))
#define glEnd() (list_on ? (void)0 : (glEnd)())
#define glColor(c) (list_on ? list_one(LIST_COLOR, c) : (glColor)(c))
#define glTexCoord2t16(u, v) (list_on ? list_one(LIST_UV, (uint32_t)(uint16_t)(v) << 16 | (uint16_t)(u)) : (glTexCoord2t16)(u, v))
#define glVertex3v16(x, y, z) (list_on ? list_vertex(x, y, z) : (glVertex3v16)(x, y, z))
#endif

#endif
